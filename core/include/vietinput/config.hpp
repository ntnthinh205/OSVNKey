#pragma once

#include <string>

namespace vietinput {

enum class InputMethod {
    Telex,
    Vni,
};

struct EngineConfig {
    InputMethod inputMethod = InputMethod::Telex;
    bool autoRestoreEnglish = true;
    bool enablePostSpaceEdit = true;
};

struct Hotkey {
    bool ctrl = true;
    bool alt = true;   // Option on macOS, Alt on Linux
    bool meta = false; // Command on macOS, Super/Meta on Linux
    bool shift = false;
    // Normalized lowercase: "space", "tab", "return", "escape", "backspace",
    // "a"-"z", "0"-"9", "f1"-"f12", or "" if disabled.
    std::string key = "space";

    bool isDisabled() const { return key.empty(); }
    bool operator==(const Hotkey&) const = default;
};

} // namespace vietinput
