#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "vietinput/config.hpp"

namespace vietinput {

struct AppSettings {
    EngineConfig engine;
    bool enabled = true;
    Hotkey toggleHotkey;
    bool launchAtLogin = false;
};

struct ConfigLoadResult {
  AppSettings settings;
  bool fileFound = false;
  std::vector<std::string> warnings;
};

// Parse hotkey string such as "option+space", "ctrl+option+space", "cmd+shift+v", "alt+z", "f8", or "none".
// Returns std::nullopt if the syntax or key is invalid.
std::optional<Hotkey> parseHotkey(std::string_view text);

// Format hotkey back to canonical config string (e.g. "option+space", "ctrl+option+space", "none").
std::string formatHotkey(const Hotkey& hotkey);

// Parse settings from INI text (supports '#' and ';' comments, trims
// whitespace, case-insensitive values).
ConfigLoadResult parseConfigString(std::string_view content,
                                   AppSettings defaults = {});

// Serialize settings into a human-readable, well-commented config.ini string.
std::string serializeConfig(const AppSettings &settings);

// Resolve default config path:
// 1. $XDG_CONFIG_HOME/osvnkey/config.ini (if XDG_CONFIG_HOME is non-empty)
// 2. $HOME/.config/osvnkey/config.ini (if HOME is non-empty)
// 3. "./osvnkey.ini" (fallback)
std::filesystem::path defaultConfigPath();

// Load config from disk; if createIfMissing && file does not exist, create
// parent dirs and write defaults.
ConfigLoadResult loadConfigFile(const std::filesystem::path &path,
                                bool createIfMissing = false);

// Write config to disk (creates parent directories if needed).
bool saveConfigFile(const std::filesystem::path &path,
                    const AppSettings &settings);

} // namespace vietinput
