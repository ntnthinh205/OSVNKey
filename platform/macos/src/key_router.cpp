#include "key_router.hpp"

#include <array>
#include <utility>

#include "vietinput/processor.hpp"
#include "vietinput/syllable.hpp"

namespace vietinput::macos {

namespace {

std::optional<std::uint16_t> keyNameToMacKeyCode(std::string_view key) {
    if (key.empty()) {
        return std::nullopt;
    }
    if (key == "space") {
        return keycode::kSpace;
    }
    if (key == "return") {
        return keycode::kReturn;
    }
    if (key == "tab") {
        return keycode::kTab;
    }
    if (key == "escape") {
        return keycode::kEscape;
    }
    if (key == "backspace") {
        return keycode::kDelete;
    }
    struct KeyEntry {
        std::string_view name;
        std::uint16_t code;
    };
    constexpr std::array<KeyEntry, 48> kKeyTable = {{
        {"a", 0x00}, {"s", 0x01}, {"d", 0x02}, {"f", 0x03}, {"h", 0x04}, {"g", 0x05},
        {"z", 0x06}, {"x", 0x07}, {"c", 0x08}, {"v", 0x09}, {"b", 0x0B}, {"q", 0x0C},
        {"w", 0x0D}, {"e", 0x0E}, {"r", 0x0F}, {"y", 0x10}, {"t", 0x11}, {"1", 0x12},
        {"2", 0x13}, {"3", 0x14}, {"4", 0x15}, {"6", 0x16}, {"5", 0x17}, {"9", 0x19},
        {"7", 0x1A}, {"8", 0x1C}, {"0", 0x1D}, {"o", 0x1F}, {"u", 0x20}, {"i", 0x22},
        {"p", 0x23}, {"l", 0x25}, {"j", 0x26}, {"k", 0x28}, {"n", 0x2D}, {"m", 0x2E},
        {"f1", keycode::kF1},   {"f2", keycode::kF2},   {"f3", keycode::kF3},
        {"f4", keycode::kF4},   {"f5", keycode::kF5},   {"f6", keycode::kF6},
        {"f7", keycode::kF7},   {"f8", keycode::kF8},   {"f9", keycode::kF9},
        {"f10", keycode::kF10}, {"f11", keycode::kF11}, {"f12", keycode::kF12},
    }};
    for (const auto& entry : kKeyTable) {
        if (entry.name == key) {
            return entry.code;
        }
    }
    return std::nullopt;
}

bool isDigit(char32_t cp) {
    return cp >= U'0' && cp <= U'9';
}

} // namespace

MacKeyRouter::MacKeyRouter(EngineConfig config, Hotkey toggleHotkey)
    : engine_(config),
      toggleHotkey_(std::move(toggleHotkey)),
      toggleKeyCode_(keyNameToMacKeyCode(toggleHotkey_.key)) {}

bool MacKeyRouter::isEnabled() const {
    return enabled_;
}

void MacKeyRouter::setEnabled(bool enabled) {
    enabled_ = enabled;
    engine_.reset();
    needsSurroundingSync_ = enabled;
}

void MacKeyRouter::toggleEnabled() {
    setEnabled(!enabled_);
}

const EngineConfig& MacKeyRouter::config() const {
    return engine_.config();
}

void MacKeyRouter::setConfig(const EngineConfig& config) {
    engine_.setConfig(config);
}

const Hotkey& MacKeyRouter::toggleHotkey() const {
    return toggleHotkey_;
}

void MacKeyRouter::setToggleHotkey(const Hotkey& hotkey) {
    toggleHotkey_ = hotkey;
    toggleKeyCode_ = keyNameToMacKeyCode(toggleHotkey_.key);
}

void MacKeyRouter::setSurroundingTextProvider(SurroundingTextProvider provider) {
    surroundingTextProvider_ = std::move(provider);
}

bool MacKeyRouter::matchesToggleHotkey(const MacKeyEvent& ev) const {
    if (toggleHotkey_.isDisabled() || !toggleKeyCode_.has_value()) {
        return false;
    }
    return ev.keyCode == *toggleKeyCode_ &&
           ev.hasControl == toggleHotkey_.ctrl &&
           ev.hasOption == toggleHotkey_.alt &&
           ev.hasCommand == toggleHotkey_.meta &&
           ev.hasShift == toggleHotkey_.shift;
}

bool MacKeyRouter::isNavigationOrControlKey(std::uint16_t keyCode) {
    switch (keyCode) {
        case keycode::kReturn:
        case keycode::kTab:
        case keycode::kEscape:
        case keycode::kKeypadEnter:
        case keycode::kHome:
        case keycode::kPageUp:
        case keycode::kForwardDelete:
        case keycode::kEnd:
        case keycode::kPageDown:
        case keycode::kLeftArrow:
        case keycode::kRightArrow:
        case keycode::kDownArrow:
        case keycode::kUpArrow:
        case keycode::kF1:
        case keycode::kF2:
        case keycode::kF3:
        case keycode::kF4:
        case keycode::kF5:
        case keycode::kF6:
        case keycode::kF7:
        case keycode::kF8:
        case keycode::kF9:
        case keycode::kF10:
        case keycode::kF11:
        case keycode::kF12:
            return true;
        default:
            return false;
    }
}

bool MacKeyRouter::canEditWord(char32_t ch, const EngineConfig& config) {
    if (isAsciiLetter(ch)) {
        return true;
    }
    return config.inputMethod == InputMethod::Vni && isDigit(ch);
}

MacKeyDecision MacKeyRouter::handleKeyDown(const MacKeyEvent& ev) {
    // 1. Configurable toggle hotkey works even when disabled.
    if (matchesToggleHotkey(ev)) {
        if (ev.isAutorepeat) {
            return MacKeyDecision{.kind = DecisionKind::Inject, .deleteBack = 0, .insertText = {}};
        }
        toggleEnabled();
        return MacKeyDecision{.kind = DecisionKind::ToggleEnabled};
    }

    // 2. Disabled: passthrough everything.
    if (!enabled_) {
        return MacKeyDecision{.kind = DecisionKind::Passthrough};
    }

    // 3. System / shortcut modifiers invalidate history and passthrough.
    if (ev.hasCommand || ev.hasControl || ev.hasOption) {
        engine_.reset();
        needsSurroundingSync_ = true;
        return MacKeyDecision{.kind = DecisionKind::Passthrough};
    }

    // 4. Backspace: keep HistoryStack intact even during key-repeat (autorepeat).
    if (ev.keyCode == keycode::kDelete) {
        EngineUpdate upd = engine_.backspace();
        if (upd.action.passthrough ||
            (upd.action.deleteBack == 1 && upd.action.insertText.empty())) {
            return MacKeyDecision{
                .kind = DecisionKind::Passthrough,
                .restoredFromHistory = upd.restoredFromHistory,
            };
        }
        if (ev.isAutorepeat) {
            // Avoid mid-repeat synthetic tone-shift injections while keeping screen & engine in sync.
            engine_.clearActiveTone();
            return MacKeyDecision{
                .kind = DecisionKind::Passthrough,
                .restoredFromHistory = upd.restoredFromHistory,
            };
        }
        return MacKeyDecision{
            .kind = DecisionKind::Inject,
            .deleteBack = upd.action.deleteBack,
            .insertText = std::move(upd.action.insertText),
            .restoredFromHistory = upd.restoredFromHistory,
        };
    }

    // 5. Navigation / control keys.
    if (isNavigationOrControlKey(ev.keyCode)) {
        engine_.reset();
        needsSurroundingSync_ = true;
        return MacKeyDecision{.kind = DecisionKind::Passthrough};
    }

    // 6. Non-printable / dead key / empty Unicode.
    if (ev.unicodeChar == 0) {
        engine_.reset();
        needsSurroundingSync_ = true;
        return MacKeyDecision{.kind = DecisionKind::Passthrough};
    }

    // 7. Lazy surrounding-text sync after click / arrow / app switch.
    if (needsSurroundingSync_ &&
        !engine_.hasComposition() &&
        engine_.historySize() == 0 &&
        engine_.config().enablePostSpaceEdit &&
        surroundingTextProvider_) {
        needsSurroundingSync_ = false;
        if (canEditWord(ev.unicodeChar, engine_.config())) {
            if (auto textBefore = surroundingTextProvider_()) {
                if (auto word = extractTrailingVietnameseWord(*textBefore)) {
                    engine_.restoreFromSurroundingText(*word);
                }
            }
        }
    } else if (!canEditWord(ev.unicodeChar, engine_.config())) {
        needsSurroundingSync_ = false;
    }

    // 8. Regular printable character.
    EngineUpdate upd = engine_.insert(ev.unicodeChar);
    if (upd.action.passthrough) {
        return MacKeyDecision{.kind = DecisionKind::Passthrough};
    }
    if (upd.action.isNoop()) {
        return MacKeyDecision{
            .kind = DecisionKind::Inject,
            .deleteBack = 0,
            .insertText = {},
        };
    }
    if (upd.action.deleteBack == 0 &&
        upd.action.insertText.size() == 1 &&
        upd.action.insertText[0] == ev.unicodeChar) {
        return MacKeyDecision{.kind = DecisionKind::Passthrough};
    }

    return MacKeyDecision{
        .kind = DecisionKind::Inject,
        .deleteBack = upd.action.deleteBack,
        .insertText = std::move(upd.action.insertText),
    };
}

void MacKeyRouter::onMouseClick() {
    engine_.reset();
    needsSurroundingSync_ = true;
}

void MacKeyRouter::onAppSwitched() {
    engine_.reset();
    needsSurroundingSync_ = true;
}

void MacKeyRouter::reset() {
    engine_.reset();
    needsSurroundingSync_ = true;
}

const Engine& MacKeyRouter::engine() const {
    return engine_;
}

} // namespace vietinput::macos
