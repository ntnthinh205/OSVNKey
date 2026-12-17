#include "vietinput/config_file.hpp"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>

namespace vietinput {

namespace {

std::string trim(std::string_view sv) {
    std::size_t start = 0;
    while (start < sv.size() && std::isspace(static_cast<unsigned char>(sv[start]))) {
        ++start;
    }
    std::size_t end = sv.size();
    while (end > start && std::isspace(static_cast<unsigned char>(sv[end - 1]))) {
        --end;
    }
    return std::string(sv.substr(start, end - start));
}

std::string toLower(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (char ch : sv) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    return out;
}

std::string stripComment(std::string_view line) {
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '#' || line[i] == ';') {
            return std::string(line.substr(0, i));
        }
    }
    return std::string(line);
}

std::optional<bool> parseBool(std::string_view value) {
    const std::string lower = toLower(value);
    if (lower == "true" || lower == "1" || lower == "yes" || lower == "on") {
        return true;
    }
    if (lower == "false" || lower == "0" || lower == "no" || lower == "off") {
        return false;
    }
    return std::nullopt;
}

bool isFunctionKeyName(std::string_view key) {
    if (key.size() < 2 || key[0] != 'f') {
        return false;
    }
    if (key.size() == 2) {
        return key[1] >= '1' && key[1] <= '9';
    }
    if (key.size() == 3) {
        return key[1] == '1' && (key[2] >= '0' && key[2] <= '2');
    }
    return false;
}

std::optional<std::string> normalizeMainKey(std::string_view token) {
    if (token == "space" || token == "spacebar") {
        return std::string("space");
    }
    if (token == "tab") {
        return std::string("tab");
    }
    if (token == "enter" || token == "return") {
        return std::string("return");
    }
    if (token == "esc" || token == "escape") {
        return std::string("escape");
    }
    if (token == "backspace" || token == "delete") {
        return std::string("backspace");
    }
    if (token.size() == 1) {
        const char ch = token[0];
        if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) {
            return std::string(token);
        }
    }
    if (isFunctionKeyName(token)) {
        return std::string(token);
    }
    return std::nullopt;
}

} // namespace

std::optional<Hotkey> parseHotkey(std::string_view text) {
    const std::string cleaned = toLower(trim(text));
    if (cleaned.empty() || cleaned == "none" || cleaned == "off" || cleaned == "disabled") {
        return Hotkey{
            .ctrl = false,
            .alt = false,
            .meta = false,
            .shift = false,
            .key = "",
        };
    }

    Hotkey hk{
        .ctrl = false,
        .alt = false,
        .meta = false,
        .shift = false,
        .key = "",
    };

    std::size_t pos = 0;
    while (pos <= cleaned.size()) {
        const std::size_t plus = cleaned.find('+', pos);
        const std::string_view rawTok = (plus == std::string::npos)
                                            ? std::string_view(cleaned).substr(pos)
                                            : std::string_view(cleaned).substr(pos, plus - pos);
        const std::string token = trim(rawTok);
        if (token.empty()) {
            return std::nullopt;
        }

        if (token == "ctrl" || token == "control") {
            hk.ctrl = true;
        } else if (token == "alt" || token == "opt" || token == "option") {
            hk.alt = true;
        } else if (token == "cmd" || token == "command" || token == "super" ||
                   token == "meta" || token == "win") {
            hk.meta = true;
        } else if (token == "shift") {
            hk.shift = true;
        } else {
            if (!hk.key.empty()) {
                return std::nullopt; // Multiple main keys
            }
            auto norm = normalizeMainKey(token);
            if (!norm.has_value()) {
                return std::nullopt;
            }
            hk.key = *norm;
        }

        if (plus == std::string::npos) {
            break;
        }
        pos = plus + 1;
    }

    if (hk.key.empty()) {
        return std::nullopt;
    }

    const bool isFn = isFunctionKeyName(hk.key);
    const bool isSingleAlphaNum = (hk.key.size() == 1);
    const bool anyMod = hk.ctrl || hk.alt || hk.meta || hk.shift;
    const bool nonShiftMod = hk.ctrl || hk.alt || hk.meta;

    if (!isFn) {
        if (isSingleAlphaNum && !nonShiftMod) {
            return std::nullopt;
        }
        if (!isSingleAlphaNum && !anyMod) {
            return std::nullopt;
        }
    }

    return hk;
}

std::string formatHotkey(const Hotkey& hotkey) {
    if (hotkey.isDisabled()) {
        return "none";
    }
    std::string out;
    auto append = [&out](std::string_view part) {
        if (!out.empty()) {
            out.push_back('+');
        }
        out.append(part);
    };
    if (hotkey.ctrl) {
        append("ctrl");
    }
    if (hotkey.alt) {
        append("option");
    }
    if (hotkey.meta) {
        append("cmd");
    }
    if (hotkey.shift) {
        append("shift");
    }
    append(hotkey.key);
    return out;
}

ConfigLoadResult parseConfigString(std::string_view content, AppSettings defaults) {
    ConfigLoadResult result;
    result.settings = defaults;

    std::size_t pos = 0;
    std::size_t lineNo = 0;
    while (pos <= content.size()) {
        const std::size_t nl = content.find('\n', pos);
        const std::string_view rawLine = (nl == std::string_view::npos)
                                             ? content.substr(pos)
                                             : content.substr(pos, nl - pos);
        ++lineNo;

        std::string line = trim(stripComment(rawLine));
        if (!line.empty()) {
            if (line.front() == '[' && line.back() == ']') {
                // Supported section header; ignore.
            } else {
                const std::size_t eq = line.find('=');
                if (eq == std::string::npos) {
                    result.warnings.push_back("Line " + std::to_string(lineNo) +
                                              ": expected 'key = value'");
                } else {
                    const std::string key = toLower(trim(std::string_view(line).substr(0, eq)));
                    const std::string val = trim(std::string_view(line).substr(eq + 1));
                    const std::string valLower = toLower(val);

                    if (key == "input_method") {
                        if (valLower == "telex") {
                            result.settings.engine.inputMethod = InputMethod::Telex;
                        } else if (valLower == "vni") {
                            result.settings.engine.inputMethod = InputMethod::Vni;
                        } else {
                            result.warnings.push_back("Line " + std::to_string(lineNo) +
                                                      ": invalid input_method '" + val + "'");
                        }
                    } else if (key == "post_space_edit") {
                        if (auto b = parseBool(val)) {
                            result.settings.engine.enablePostSpaceEdit = *b;
                        } else {
                            result.warnings.push_back("Line " + std::to_string(lineNo) +
                                                      ": invalid boolean for post_space_edit '" + val + "'");
                        }
                    } else if (key == "auto_restore_english") {
                        if (auto b = parseBool(val)) {
                            result.settings.engine.autoRestoreEnglish = *b;
                        } else {
                            result.warnings.push_back("Line " + std::to_string(lineNo) +
                                                      ": invalid boolean for auto_restore_english '" + val + "'");
                        }
                    } else if (key == "enabled") {
                        if (auto b = parseBool(val)) {
                            result.settings.enabled = *b;
                        } else {
                            result.warnings.push_back("Line " + std::to_string(lineNo) +
                                                      ": invalid boolean for enabled '" + val + "'");
                        }
                    } else if (key == "toggle_hotkey") {
                        if (auto hk = parseHotkey(val)) {
                            result.settings.toggleHotkey = *hk;
                        } else {
                            result.warnings.push_back("Line " + std::to_string(lineNo) +
                                                      ": invalid toggle_hotkey '" + val + "'");
                        }
                    } else if (key == "launch_at_login") {
                        if (auto b = parseBool(val)) {
                            result.settings.launchAtLogin = *b;
                        } else {
                            result.warnings.push_back("Line " + std::to_string(lineNo) +
                                                      ": invalid boolean for launch_at_login '" + val + "'");
                        }
                    } else {
                        result.warnings.push_back("Line " + std::to_string(lineNo) +
                                                  ": unknown key '" + key + "'");
                    }
                }
            }
        }

        if (nl == std::string_view::npos) {
            break;
        }
        pos = nl + 1;
    }

    return result;
}

std::string serializeConfig(const AppSettings& settings) {
    std::ostringstream oss;
    oss << "# OSVNKey Configuration File\n"
        << "# Default path: ~/.config/osvnkey/config.ini (or $XDG_CONFIG_HOME/osvnkey/config.ini)\n"
        << "# Changes are reloaded automatically without restarting.\n\n"
        << "[general]\n"
        << "# Enable Vietnamese typing (true / false)\n"
        << "enabled = " << (settings.enabled ? "true" : "false") << "\n\n"
        << "# Shortcut to toggle Vietnamese <-> English\n"
        << "# Examples: option+space, ctrl+option+space, cmd+shift+v, alt+z, f8, none\n"
        << "toggle_hotkey = " << formatHotkey(settings.toggleHotkey) << "\n\n"
        << "# Typing method: telex | vni\n"
        << "input_method = "
        << (settings.engine.inputMethod == InputMethod::Vni ? "vni" : "telex") << "\n\n"
        << "# Allow fixing tones/rhymes after pressing Space/punctuation then Backspace (or clicking)\n"
        << "post_space_edit = " << (settings.engine.enablePostSpaceEdit ? "true" : "false") << "\n\n"
        << "# Automatically restore English words to raw keys\n"
        << "auto_restore_english = " << (settings.engine.autoRestoreEnglish ? "true" : "false") << "\n\n"
        << "# Start OSVNKey automatically at login (macOS; true / false)\n"
        << "launch_at_login = " << (settings.launchAtLogin ? "true" : "false") << "\n";
    return oss.str();
}

std::filesystem::path defaultConfigPath() {
    if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg != nullptr && xdg[0] != '\0') {
        return std::filesystem::path(xdg) / "osvnkey" / "config.ini";
    }
    if (const char* home = std::getenv("HOME"); home != nullptr && home[0] != '\0') {
        return std::filesystem::path(home) / ".config" / "osvnkey" / "config.ini";
    }
    return std::filesystem::path("osvnkey.ini");
}

ConfigLoadResult loadConfigFile(const std::filesystem::path& path, bool createIfMissing) {
    std::error_code ec;
    const bool exists = std::filesystem::exists(path, ec);
    if (!exists) {
        ConfigLoadResult result;
        result.fileFound = false;
        if (createIfMissing) {
            saveConfigFile(path, result.settings);
        }
        return result;
    }

    std::ifstream ifs(path);
    if (!ifs.is_open()) {
        ConfigLoadResult result;
        result.fileFound = false;
        result.warnings.push_back("Failed to open config file: " + path.string());
        return result;
    }

    std::ostringstream buffer;
    buffer << ifs.rdbuf();
    ConfigLoadResult result = parseConfigString(buffer.str());
    result.fileFound = true;
    return result;
}

bool saveConfigFile(const std::filesystem::path& path, const AppSettings& settings) {
    std::error_code ec;
    const auto parent = path.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, ec);
        if (ec) {
            return false;
        }
    }

    std::ofstream ofs(path);
    if (!ofs.is_open()) {
        return false;
    }
    ofs << serializeConfig(settings);
    return ofs.good();
}

} // namespace vietinput
