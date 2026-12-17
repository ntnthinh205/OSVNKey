#include "vietinput/processor.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace vietinput {

namespace {

bool isDigit(char32_t ch) {
    return ch >= U'0' && ch <= U'9';
}

char32_t toCasedAscii(char32_t baseLower, bool isUpper) {
    return isUpper ? toUpperAscii(baseLower) : baseLower;
}

std::u32string charsToPlainAscii(const std::vector<SyllableChar>& chars) {
    std::u32string out;
    out.reserve(chars.size());
    for (const auto& sc : chars) {
        out.push_back(toCasedAscii(sc.baseLower, sc.isUpper));
    }
    return out;
}

// Find the last contiguous vowel cluster [vStart, vEnd) in `syllable.chars`,
// treating leading "qu" and "gi" (when followed by another vowel) as part of the onset.
std::pair<std::size_t, std::size_t> findVowelClusterRange(const Syllable& syllable) {
    const auto& chars = syllable.chars;
    std::size_t vEnd = chars.size();
    while (vEnd > 0 && !chars[vEnd - 1].isVowel()) {
        --vEnd;
    }
    if (vEnd == 0) {
        return {chars.size(), chars.size()};
    }

    std::size_t vStart = vEnd;
    while (vStart > 0 && chars[vStart - 1].isVowel()) {
        --vStart;
    }

    if (vStart == 1) {
        const char32_t onset = chars[0].baseLower;
        const char32_t firstVowel = chars[1].baseLower;
        const bool hasFollowingVowel = (vStart + 1 < vEnd);
        if (hasFollowingVowel &&
            ((onset == U'q' && firstVowel == U'u' && chars[1].mod == VowelMod::None) ||
             (onset == U'g' && firstVowel == U'i' && chars[1].mod == VowelMod::None))) {
            ++vStart;
        }
    }

    return {vStart, vEnd};
}

void appendLiteralChar(WordState& state, char32_t ch, bool autoHornAfterU = false) {
    const char32_t lower = toLowerAscii(ch);
    const bool upper = (ch >= U'A' && ch <= U'Z');
    VowelMod mod = VowelMod::None;
    bool didAutoHorn = false;

    // In Telex, auto-horn 'o' immediately after 'ư' (e.g. "nguwoi" -> "ngươi").
    if (autoHornAfterU && lower == U'o' && !state.syllable.chars.empty()) {
        const auto& prev = state.syllable.chars.back();
        if (prev.baseLower == U'u' && prev.mod == VowelMod::Horn) {
            mod = VowelMod::Horn;
            didAutoHorn = true;
        }
    }

    state.syllable.chars.push_back(SyllableChar{
        .baseLower = lower,
        .mod = mod,
        .isUpper = upper,
        .isDStroke = false,
    });
    state.standaloneW = false;
    state.autoHornedO = didAutoHorn;
}

void applyTone(WordState& state, Tone targetTone, char32_t rawChar) {
    if (!state.syllable.findToneTargetIndex().has_value()) {
        appendLiteralChar(state, rawChar);
        return;
    }

    if (state.syllable.tone == targetTone) {
        state.syllable.tone = Tone::None;
        appendLiteralChar(state, rawChar);
        state.lastActionWasUndo = true;
        return;
    }

    state.syllable.tone = targetTone;
    state.standaloneW = false;
    state.autoHornedO = false;
}

void applyClearTone(WordState& state, char32_t rawChar) {
    if (state.syllable.tone != Tone::None) {
        state.syllable.tone = Tone::None;
        state.standaloneW = false;
        state.autoHornedO = false;
        return;
    }
    appendLiteralChar(state, rawChar);
}

void applyDStroke(WordState& state, char32_t rawChar) {
    if (!state.syllable.chars.empty() && state.syllable.chars[0].baseLower == U'd') {
        if (state.syllable.chars[0].isDStroke) {
            state.syllable.chars[0].isDStroke = false;
            appendLiteralChar(state, rawChar);
            state.lastActionWasUndo = true;
            return;
        }
        state.syllable.chars[0].isDStroke = true;
        state.standaloneW = false;
        state.autoHornedO = false;
        return;
    }
    appendLiteralChar(state, rawChar);
}

void applyCircumflex(WordState& state,
                     std::optional<char32_t> targetBase,
                     char32_t rawChar,
                     bool autoHornAfterU = false) {
    auto& chars = state.syllable.chars;
    for (std::size_t i = chars.size(); i-- > 0;) {
        if (!chars[i].isVowel()) {
            continue;
        }
        const char32_t b = chars[i].baseLower;
        const bool matches = targetBase.has_value()
                                 ? (b == *targetBase)
                                 : (b == U'a' || b == U'e' || b == U'o');
        if (!matches) {
            continue;
        }
        if (chars[i].mod == VowelMod::Circumflex) {
            chars[i].mod = VowelMod::None;
            appendLiteralChar(state, rawChar, autoHornAfterU);
            state.lastActionWasUndo = true;
            return;
        }
        chars[i].mod = VowelMod::Circumflex;
        state.standaloneW = false;
        state.autoHornedO = false;
        return;
    }

    appendLiteralChar(state, rawChar, autoHornAfterU);
}

bool applyHornToCluster(WordState& state,
                        std::size_t vStart,
                        std::size_t vEnd,
                        bool allowBreveOnA,
                        char32_t rawChar) {
    auto& chars = state.syllable.chars;

    // 1. Adjacent "uo" inside vowel cluster -> "ươ" (when neither is circumflex)
    for (std::size_t i = vStart; i + 1 < vEnd; ++i) {
        if (chars[i].baseLower == U'u' && chars[i + 1].baseLower == U'o' &&
            chars[i].mod != VowelMod::Circumflex && chars[i + 1].mod != VowelMod::Circumflex) {
            if (chars[i].mod == VowelMod::Horn && chars[i + 1].mod == VowelMod::Horn) {
                if (state.autoHornedO) {
                    // Confirming 'w'/'7' after auto-horned 'o' in "uwo" -> keep "ươ" cleanly.
                    state.autoHornedO = false;
                    state.standaloneW = false;
                    return true;
                }
                chars[i].mod = VowelMod::None;
                chars[i + 1].mod = VowelMod::None;
                appendLiteralChar(state, rawChar);
                state.lastActionWasUndo = true;
            } else {
                chars[i].mod = VowelMod::Horn;
                chars[i + 1].mod = VowelMod::Horn;
                state.standaloneW = false;
                state.autoHornedO = false;
            }
            return true;
        }
    }

    // 2. Adjacent "oa" -> "oă" (Telex 'w' only)
    if (allowBreveOnA) {
        for (std::size_t i = vStart; i + 1 < vEnd; ++i) {
            if (chars[i].baseLower == U'o' && chars[i + 1].baseLower == U'a' &&
                chars[i].mod == VowelMod::None) {
                if (chars[i + 1].mod == VowelMod::Breve) {
                    chars[i + 1].mod = VowelMod::None;
                    appendLiteralChar(state, rawChar);
                    state.lastActionWasUndo = true;
                } else {
                    chars[i + 1].mod = VowelMod::Breve;
                    state.standaloneW = false;
                }
                return true;
            }
        }
    }

    // 3. Adjacent "ua" -> "ưa"
    for (std::size_t i = vStart; i + 1 < vEnd; ++i) {
        if (chars[i].baseLower == U'u' && chars[i + 1].baseLower == U'a' &&
            chars[i + 1].mod == VowelMod::None) {
            if (chars[i].mod == VowelMod::Horn) {
                chars[i].mod = VowelMod::None;
                appendLiteralChar(state, rawChar);
                state.lastActionWasUndo = true;
            } else {
                chars[i].mod = VowelMod::Horn;
                state.standaloneW = false;
            }
            return true;
        }
    }

    // 4. Adjacent "uu" -> "ưu" (horn on first 'u')
    for (std::size_t i = vStart; i + 1 < vEnd; ++i) {
        if (chars[i].baseLower == U'u' && chars[i + 1].baseLower == U'u') {
            if (chars[i].mod == VowelMod::Horn) {
                chars[i].mod = VowelMod::None;
                appendLiteralChar(state, rawChar);
                state.lastActionWasUndo = true;
            } else {
                chars[i].mod = VowelMod::Horn;
                state.standaloneW = false;
            }
            return true;
        }
    }

    // 5. Rightmost 'o', 'u', or (when allowBreveOnA) 'a'
    for (std::size_t i = vEnd; i-- > vStart;) {
        const char32_t b = chars[i].baseLower;
        if (b == U'o' || b == U'u') {
            if (chars[i].mod == VowelMod::Horn) {
                chars[i].mod = VowelMod::None;
                appendLiteralChar(state, rawChar);
                state.lastActionWasUndo = true;
            } else {
                chars[i].mod = VowelMod::Horn;
                state.standaloneW = false;
            }
            return true;
        }
        if (allowBreveOnA && b == U'a') {
            if (chars[i].mod == VowelMod::Breve) {
                chars[i].mod = VowelMod::None;
                appendLiteralChar(state, rawChar);
                state.lastActionWasUndo = true;
            } else {
                chars[i].mod = VowelMod::Breve;
                state.standaloneW = false;
            }
            return true;
        }
    }

    return false;
}

void applyTelexW(WordState& state, char32_t rawChar) {
    const bool upper = (rawChar >= U'A' && rawChar <= U'Z');
    auto [vStart, vEnd] = findVowelClusterRange(state.syllable);

    // Undo standalone 'ư' created by a preceding 'w' (ww -> w, www -> ww, tww -> tw)
    if (state.standaloneW && !state.syllable.chars.empty() &&
        state.syllable.chars.back().baseLower == U'u' &&
        state.syllable.chars.back().mod == VowelMod::Horn) {
        state.syllable.chars.pop_back();
        appendLiteralChar(state, rawChar);
        state.standaloneW = false;
        state.lastActionWasUndo = true;
        state.restoredRaw = true;
        if (!state.rawKeys.empty()) {
            state.rawKeys.pop_back();
        }
        return;
    }

    if (vStart < vEnd && applyHornToCluster(state, vStart, vEnd, true, rawChar)) {
        return;
    }

    // No applicable a/o/u vowel: insert standalone 'ư' / 'Ư'
    state.syllable.chars.push_back(SyllableChar{
        .baseLower = U'u',
        .mod = VowelMod::Horn,
        .isUpper = upper,
        .isDStroke = false,
    });
    state.standaloneW = true;
}

void applyVniHorn(WordState& state, char32_t rawChar) {
    auto [vStart, vEnd] = findVowelClusterRange(state.syllable);
    if (vStart < vEnd && applyHornToCluster(state, vStart, vEnd, false, rawChar)) {
        return;
    }
    appendLiteralChar(state, rawChar);
}

void applyVniBreve(WordState& state, char32_t rawChar) {
    auto [vStart, vEnd] = findVowelClusterRange(state.syllable);
    for (std::size_t i = vEnd; i-- > vStart;) {
        if (state.syllable.chars[i].baseLower == U'a') {
            if (state.syllable.chars[i].mod == VowelMod::Breve) {
                state.syllable.chars[i].mod = VowelMod::None;
                appendLiteralChar(state, rawChar);
                state.lastActionWasUndo = true;
            } else {
                state.syllable.chars[i].mod = VowelMod::Breve;
                state.standaloneW = false;
                state.autoHornedO = false;
            }
            return;
        }
    }
    appendLiteralChar(state, rawChar);
}

} // namespace

bool WordState::empty() const {
    return rawKeys.empty() && syllable.empty();
}

void WordState::clear() {
    syllable.clear();
    rawKeys.clear();
    restoredRaw = false;
    lastActionWasUndo = false;
    standaloneW = false;
    autoHornedO = false;
}

std::u32string WordState::render() const {
    if (restoredRaw) {
        return rawKeys;
    }
    return syllable.render();
}

void WordState::backspace() {
    if (empty()) {
        return;
    }
    lastActionWasUndo = false;
    standaloneW = false;
    autoHornedO = false;

    if (restoredRaw) {
        if (!rawKeys.empty()) {
            rawKeys.pop_back();
        }
        if (rawKeys.empty()) {
            clear();
        }
        return;
    }

    if (!syllable.chars.empty()) {
        syllable.chars.pop_back();
    }
    if (syllable.chars.empty()) {
        clear();
        return;
    }
    if (!syllable.findToneTargetIndex().has_value()) {
        syllable.tone = Tone::None;
    }
    rawKeys = charsToPlainAscii(syllable.chars);
}

bool isWordKey(char32_t ch, const WordState& state, const EngineConfig& config) {
    if (isAsciiLetter(ch)) {
        return true;
    }
    if (config.inputMethod == InputMethod::Vni && isDigit(ch) && !state.empty()) {
        return true;
    }
    return false;
}

void applyKey(WordState& state, char32_t ch, const EngineConfig& config) {
    state.rawKeys.push_back(ch);
    if (state.restoredRaw) {
        return;
    }

    state.lastActionWasUndo = false;
    const char32_t lower = toLowerAscii(ch);

    if (config.inputMethod == InputMethod::Telex) {
        switch (lower) {
            case U's':
                applyTone(state, Tone::Acute, ch);
                break;
            case U'f':
                applyTone(state, Tone::Grave, ch);
                break;
            case U'r':
                applyTone(state, Tone::Hook, ch);
                break;
            case U'x':
                applyTone(state, Tone::Tilde, ch);
                break;
            case U'j':
                applyTone(state, Tone::Dot, ch);
                break;
            case U'z':
                applyClearTone(state, ch);
                break;
            case U'a':
            case U'e':
            case U'o':
                applyCircumflex(state, lower, ch, true);
                break;
            case U'd':
                applyDStroke(state, ch);
                break;
            case U'w':
                applyTelexW(state, ch);
                break;
            default:
                appendLiteralChar(state, ch, true);
                break;
        }
    } else {
        switch (ch) {
            case U'1':
                applyTone(state, Tone::Acute, ch);
                break;
            case U'2':
                applyTone(state, Tone::Grave, ch);
                break;
            case U'3':
                applyTone(state, Tone::Hook, ch);
                break;
            case U'4':
                applyTone(state, Tone::Tilde, ch);
                break;
            case U'5':
                applyTone(state, Tone::Dot, ch);
                break;
            case U'0':
                applyClearTone(state, ch);
                break;
            case U'6':
                applyCircumflex(state, std::nullopt, ch);
                break;
            case U'7':
                applyVniHorn(state, ch);
                break;
            case U'8':
                applyVniBreve(state, ch);
                break;
            case U'9':
                applyDStroke(state, ch);
                break;
            default:
                appendLiteralChar(state, ch, false);
                break;
        }
    }

<<<<<<< Updated upstream
    if (config.autoRestoreEnglish && !state.lastActionWasUndo && !state.restoredRaw) {
        if (!isValidVietnameseSyllable(state.syllable)) {
            state.restoredRaw = true;
            state.standaloneW = false;
        }
=======
    if (state.lastActionWasUndo && !state.restoredRaw) {
        // The repeat key undid a tone/diacritic and appended the literal character.
        // Sync rawKeys to the undone text and stay in raw mode so subsequent letters
        // (e.g. "puss"+"h" -> "push", "misss" -> "miss", "awwesome" -> "awesome")
        // neither duplicate the undo key nor re-apply Vietnamese marks.
        state.rawKeys = state.syllable.render();
        state.restoredRaw = true;
        state.standaloneW = false;
        state.autoHornedO = false;
        return;
>>>>>>> Stashed changes
    }
}

std::optional<std::u32string> extractTrailingVietnameseWord(std::u32string_view textBeforeCursor) {
    if (textBeforeCursor.empty()) {
        return std::nullopt;
    }

    auto isVietnameseWordChar = [](char32_t cp) {
        if (isAsciiLetter(cp)) {
            return true;
        }
        const DecomposedChar dec = decomposeChar(cp);
        return dec.isVowel || dec.isDStroke;
    };

    std::size_t start = textBeforeCursor.size();
    while (start > 0 && isVietnameseWordChar(textBeforeCursor[start - 1])) {
        --start;
    }

    const std::size_t len = textBeforeCursor.size() - start;
    if (len == 0 || len > 16) {
        return std::nullopt;
    }

    if (start > 0 && isDigit(textBeforeCursor[start - 1])) {
        return std::nullopt;
    }

    return std::u32string(textBeforeCursor.substr(start, len));
}

} // namespace vietinput
