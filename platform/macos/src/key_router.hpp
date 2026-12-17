#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "vietinput/config.hpp"
#include "vietinput/engine.hpp"
#include "vietinput/processor.hpp"

namespace vietinput::macos {

namespace keycode {

inline constexpr std::uint16_t kReturn = 0x24;
inline constexpr std::uint16_t kTab = 0x30;
inline constexpr std::uint16_t kSpace = 0x31;
inline constexpr std::uint16_t kDelete = 0x33; // Backspace
inline constexpr std::uint16_t kEscape = 0x35;
inline constexpr std::uint16_t kKeypadEnter = 0x4C;
inline constexpr std::uint16_t kHome = 0x73;
inline constexpr std::uint16_t kPageUp = 0x74;
inline constexpr std::uint16_t kForwardDelete = 0x75;
inline constexpr std::uint16_t kEnd = 0x77;
inline constexpr std::uint16_t kPageDown = 0x79;
inline constexpr std::uint16_t kLeftArrow = 0x7B;
inline constexpr std::uint16_t kRightArrow = 0x7C;
inline constexpr std::uint16_t kDownArrow = 0x7D;
inline constexpr std::uint16_t kUpArrow = 0x7E;

inline constexpr std::uint16_t kF1 = 0x7A;
inline constexpr std::uint16_t kF2 = 0x78;
inline constexpr std::uint16_t kF3 = 0x63;
inline constexpr std::uint16_t kF4 = 0x76;
inline constexpr std::uint16_t kF5 = 0x60;
inline constexpr std::uint16_t kF6 = 0x61;
inline constexpr std::uint16_t kF7 = 0x62;
inline constexpr std::uint16_t kF8 = 0x64;
inline constexpr std::uint16_t kF9 = 0x65;
inline constexpr std::uint16_t kF10 = 0x6D;
inline constexpr std::uint16_t kF11 = 0x67;
inline constexpr std::uint16_t kF12 = 0x6F;
inline constexpr std::uint16_t kSyntheticUnicode = 0x5F; // kVK_JIS_KeypadComma: avoids colliding with 'a' (0x00)

} // namespace keycode

struct MacKeyEvent {
    std::uint16_t keyCode = 0;
    char32_t unicodeChar = 0; // 0 if non-printable / dead key / multi-char
    bool hasCommand = false;
    bool hasControl = false;
    bool hasOption = false;
    bool hasShift = false;
    bool isAutorepeat = false;
};

enum class DecisionKind {
    Passthrough,
    Inject,
    ToggleEnabled,
};

struct MacKeyDecision {
    DecisionKind kind = DecisionKind::Passthrough;
    std::size_t deleteBack = 0;
    std::u32string insertText;
    bool restoredFromHistory = false;
};

using vietinput::extractTrailingVietnameseWord;

class MacKeyRouter {
public:
    using SurroundingTextProvider = std::function<std::optional<std::u32string>()>;

    explicit MacKeyRouter(EngineConfig config = {}, Hotkey toggleHotkey = {});

    bool isEnabled() const;
    void setEnabled(bool enabled);
    void toggleEnabled();

    const EngineConfig& config() const;
    void setConfig(const EngineConfig& config);

    const Hotkey& toggleHotkey() const;
    void setToggleHotkey(const Hotkey& hotkey);

    void setSurroundingTextProvider(SurroundingTextProvider provider);

    MacKeyDecision handleKeyDown(const MacKeyEvent& ev);
    void onMouseClick();
    void onAppSwitched();
    void reset();

    const Engine& engine() const;

private:
    Engine engine_;
    Hotkey toggleHotkey_;
    std::optional<std::uint16_t> toggleKeyCode_;
    bool enabled_ = true;
    bool needsSurroundingSync_ = false;
    SurroundingTextProvider surroundingTextProvider_;

    static bool isNavigationOrControlKey(std::uint16_t keyCode);
    bool matchesToggleHotkey(const MacKeyEvent& ev) const;
    static bool canEditWord(char32_t ch, const EngineConfig& config);
};

} // namespace vietinput::macos
