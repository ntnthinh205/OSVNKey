#include "vietinput/syllable.hpp"

#include <array>

namespace vietinput {

namespace {

struct VowelRow {
    char32_t baseLower;
    VowelMod mod;
    // Order matches Tone enum: None, Acute, Grave, Hook, Tilde, Dot
    std::array<char32_t, 6> lower;
    std::array<char32_t, 6> upper;
};

constexpr std::array<VowelRow, 12> kVowelTable = {{
    {U'a', VowelMod::None,
     {0x0061, 0x00E1, 0x00E0, 0x1EA3, 0x00E3, 0x1EA1},
     {0x0041, 0x00C1, 0x00C0, 0x1EA2, 0x00C3, 0x1EA0}},
    {U'a', VowelMod::Breve,
     {0x0103, 0x1EAF, 0x1EB1, 0x1EB3, 0x1EB5, 0x1EB7},
     {0x0102, 0x1EAE, 0x1EB0, 0x1EB2, 0x1EB4, 0x1EB6}},
    {U'a', VowelMod::Circumflex,
     {0x00E2, 0x1EA5, 0x1EA7, 0x1EA9, 0x1EAB, 0x1EAD},
     {0x00C2, 0x1EA4, 0x1EA6, 0x1EA8, 0x1EAA, 0x1EAC}},
    {U'e', VowelMod::None,
     {0x0065, 0x00E9, 0x00E8, 0x1EBB, 0x1EBD, 0x1EB9},
     {0x0045, 0x00C9, 0x00C8, 0x1EBA, 0x1EBC, 0x1EB8}},
    {U'e', VowelMod::Circumflex,
     {0x00EA, 0x1EBF, 0x1EC1, 0x1EC3, 0x1EC5, 0x1EC7},
     {0x00CA, 0x1EBE, 0x1EC0, 0x1EC2, 0x1EC4, 0x1EC6}},
    {U'i', VowelMod::None,
     {0x0069, 0x00ED, 0x00EC, 0x1EC9, 0x0129, 0x1ECB},
     {0x0049, 0x00CD, 0x00CC, 0x1EC8, 0x0128, 0x1ECA}},
    {U'o', VowelMod::None,
     {0x006F, 0x00F3, 0x00F2, 0x1ECF, 0x00F5, 0x1ECD},
     {0x004F, 0x00D3, 0x00D2, 0x1ECE, 0x00D5, 0x1ECC}},
    {U'o', VowelMod::Circumflex,
     {0x00F4, 0x1ED1, 0x1ED3, 0x1ED5, 0x1ED7, 0x1ED9},
     {0x00D4, 0x1ED0, 0x1ED2, 0x1ED4, 0x1ED6, 0x1ED8}},
    {U'o', VowelMod::Horn,
     {0x01A1, 0x1EDB, 0x1EDD, 0x1EDF, 0x1EE1, 0x1EE3},
     {0x01A0, 0x1EDA, 0x1EDC, 0x1EDE, 0x1EE0, 0x1EE2}},
    {U'u', VowelMod::None,
     {0x0075, 0x00FA, 0x00F9, 0x1EE7, 0x0169, 0x1EE5},
     {0x0055, 0x00DA, 0x00D9, 0x1EE6, 0x0168, 0x1EE4}},
    {U'u', VowelMod::Horn,
     {0x01B0, 0x1EE9, 0x1EEB, 0x1EED, 0x1EEF, 0x1EF1},
     {0x01AF, 0x1EE8, 0x1EEA, 0x1EEC, 0x1EEE, 0x1EF0}},
    {U'y', VowelMod::None,
     {0x0079, 0x00FD, 0x1EF3, 0x1EF7, 0x1EF9, 0x1EF5},
     {0x0059, 0x00DD, 0x1EF2, 0x1EF6, 0x1EF8, 0x1EF4}},
}};

constexpr char32_t kLowerDStroke = 0x0111; // đ
constexpr char32_t kUpperDStroke = 0x0110; // Đ

std::size_t toneToIndex(Tone tone) {
    return static_cast<std::size_t>(tone);
}

} // namespace

bool isVowelBase(char32_t baseLower) {
    switch (baseLower) {
        case U'a':
        case U'e':
        case U'i':
        case U'o':
        case U'u':
        case U'y':
            return true;
        default:
            return false;
    }
}

bool isAsciiLetter(char32_t ch) {
    return (ch >= U'a' && ch <= U'z') || (ch >= U'A' && ch <= U'Z');
}

char32_t toLowerAscii(char32_t ch) {
    if (ch >= U'A' && ch <= U'Z') {
        return ch - U'A' + U'a';
    }
    return ch;
}

char32_t toUpperAscii(char32_t ch) {
    if (ch >= U'a' && ch <= U'z') {
        return ch - U'a' + U'A';
    }
    return ch;
}

bool SyllableChar::isVowel() const {
    return isVowelBase(baseLower);
}

char32_t composeVowel(char32_t baseLower, VowelMod mod, Tone tone, bool isUpper) {
    const std::size_t tIdx = toneToIndex(tone);
    for (const auto& row : kVowelTable) {
        if (row.baseLower == baseLower && row.mod == mod) {
            return isUpper ? row.upper[tIdx] : row.lower[tIdx];
        }
    }
    // Fallback if unsupported (base, mod) pair: try without modifier.
    for (const auto& row : kVowelTable) {
        if (row.baseLower == baseLower && row.mod == VowelMod::None) {
            return isUpper ? row.upper[tIdx] : row.lower[tIdx];
        }
    }
    return isUpper ? toUpperAscii(baseLower) : baseLower;
}

char32_t composeChar(const SyllableChar& ch, Tone tone) {
    if (ch.isDStroke && ch.baseLower == U'd') {
        return ch.isUpper ? kUpperDStroke : kLowerDStroke;
    }
    if (ch.isVowel()) {
        return composeVowel(ch.baseLower, ch.mod, tone, ch.isUpper);
    }
    return ch.isUpper ? toUpperAscii(ch.baseLower) : ch.baseLower;
}

DecomposedChar decomposeChar(char32_t ch) {
    if (ch == kLowerDStroke) {
        return {.baseLower = U'd', .mod = VowelMod::None, .tone = Tone::None, .isUpper = false, .isDStroke = true, .isVowel = false};
    }
    if (ch == kUpperDStroke) {
        return {.baseLower = U'd', .mod = VowelMod::None, .tone = Tone::None, .isUpper = true, .isDStroke = true, .isVowel = false};
    }

    for (const auto& row : kVowelTable) {
        for (std::size_t t = 0; t < row.lower.size(); ++t) {
            if (ch == row.lower[t]) {
                return {
                    .baseLower = row.baseLower,
                    .mod = row.mod,
                    .tone = static_cast<Tone>(t),
                    .isUpper = false,
                    .isDStroke = false,
                    .isVowel = true,
                };
            }
            if (ch == row.upper[t]) {
                return {
                    .baseLower = row.baseLower,
                    .mod = row.mod,
                    .tone = static_cast<Tone>(t),
                    .isUpper = true,
                    .isDStroke = false,
                    .isVowel = true,
                };
            }
        }
    }

    if (isAsciiLetter(ch)) {
        const bool upper = (ch >= U'A' && ch <= U'Z');
        const char32_t lower = toLowerAscii(ch);
        return {
            .baseLower = lower,
            .mod = VowelMod::None,
            .tone = Tone::None,
            .isUpper = upper,
            .isDStroke = false,
            .isVowel = isVowelBase(lower),
        };
    }

    return {
        .baseLower = ch,
        .mod = VowelMod::None,
        .tone = Tone::None,
        .isUpper = false,
        .isDStroke = false,
        .isVowel = false,
    };
}

void Syllable::clear() {
    chars.clear();
    tone = Tone::None;
}

Syllable Syllable::fromUnicode(std::u32string_view text) {
    Syllable result;
    result.chars.reserve(text.size());
    for (char32_t ch : text) {
        const DecomposedChar dec = decomposeChar(ch);
        result.chars.push_back(SyllableChar{
            .baseLower = dec.baseLower,
            .mod = dec.mod,
            .isUpper = dec.isUpper,
            .isDStroke = dec.isDStroke,
        });
        if (dec.tone != Tone::None) {
            result.tone = dec.tone;
        }
    }
    return result;
}

std::optional<std::size_t> Syllable::findToneTargetIndex() const {
    if (chars.empty()) {
        return std::nullopt;
    }

    // Locate the last contiguous vowel cluster [vStart, vEnd) so abbreviations or
    // multi-cluster strings (e.g. "cbij" -> "cbị", "cabij" -> "cabị") place the tone
    // on the most recent vowel cluster.
    std::size_t vEnd = chars.size();
    while (vEnd > 0 && !chars[vEnd - 1].isVowel()) {
        --vEnd;
    }
    if (vEnd == 0) {
        return std::nullopt;
    }

    std::size_t vStart = vEnd;
    while (vStart > 0 && chars[vStart - 1].isVowel()) {
        --vStart;
    }

    // Handle Vietnamese digraph onsets "qu" and "gi":
    // - In "qu" + vowel (e.g. qua, quý, quốc), 'u' belongs to the onset.
    // - In "gi" + vowel (e.g. giá, giường, giỏi), 'i' belongs to the onset.
    //   If no vowel follows (e.g. gì, gìn), 'i' remains the vowel nucleus.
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

    const std::size_t vowelCount = vEnd - vStart;
    if (vowelCount == 1) {
        return vStart;
    }

    // Priority 1: 'ê' or 'ơ' always takes the tone mark (e.g. tiếng, thuyền, người, nước, tươi).
    for (std::size_t i = vStart; i < vEnd; ++i) {
        if ((chars[i].baseLower == U'e' && chars[i].mod == VowelMod::Circumflex) ||
            (chars[i].baseLower == U'o' && chars[i].mod == VowelMod::Horn)) {
            return i;
        }
    }

    // Priority 2: Other modified vowels ('â', 'ă', 'ô') take the tone mark (e.g. tôi, tuần, hoặc, quốc).
    for (std::size_t i = vStart; i < vEnd; ++i) {
        if (chars[i].mod == VowelMod::Circumflex || chars[i].mod == VowelMod::Breve) {
            return i;
        }
    }

    // 3+ vowel cluster (e.g. oai, oay, uya, uyu, oao, oeo): place on middle vowel.
    if (vowelCount >= 3) {
        return vStart + 1;
    }

    // 2-vowel cluster without special modified vowel above.
    const bool hasCoda = (vEnd < chars.size());
    if (hasCoda) {
        // Closed syllable (e.g. toán, hoàn, luật, quýt): tone on second vowel.
        return vStart + 1;
    }

    // Open 2-vowel clusters (hòa, hòe, thủy, túy, mái, báo, múa, ...):
    // classic tone placement places the tone on the first vowel.
    return vStart;
}

std::u32string Syllable::render() const {
    std::u32string out;
    out.reserve(chars.size());

    const auto toneIdx = (tone != Tone::None) ? findToneTargetIndex() : std::nullopt;
    for (std::size_t i = 0; i < chars.size(); ++i) {
        const Tone charTone = (toneIdx.has_value() && *toneIdx == i) ? tone : Tone::None;
        out.push_back(composeChar(chars[i], charTone));
    }
    return out;
}

} // namespace vietinput
