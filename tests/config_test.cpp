#include <cassert>
#include <filesystem>
#include <string>
#include <system_error>

#include "vietinput/config_file.hpp"

namespace {

using vietinput::AppSettings;
using vietinput::InputMethod;

void testParseCommentsWhitespaceAndKeys() {
    const std::string ini = R"(
# Top comment
; Semicolon comment

[general]
  enabled = off # inline comment
  INPUT_METHOD = VNI ; case-insensitive
  post_space_edit = 0
  auto_restore_english = yes
  launch_at_login = true
)";
    auto res = vietinput::parseConfigString(ini);
    assert(res.warnings.empty());
    assert(!res.settings.enabled);
    assert(res.settings.engine.inputMethod == InputMethod::Vni);
    assert(!res.settings.engine.enablePostSpaceEdit);
    assert(res.settings.engine.autoRestoreEnglish);
    assert(res.settings.launchAtLogin);
}

void testInvalidValuesProduceWarningsWithoutCrashing() {
    const std::string ini = R"(
bad_line_without_equals
unknown_key = 123
input_method = qwerty
post_space_edit = maybe
auto_restore_english = nope
enabled = invalid
launch_at_login = sometimes
)";
    auto res = vietinput::parseConfigString(ini);
    assert(res.warnings.size() == 7);
    // Defaults stay intact when values are invalid.
    assert(res.settings.enabled);
    assert(res.settings.engine.inputMethod == InputMethod::Telex);
    assert(res.settings.engine.enablePostSpaceEdit);
    assert(res.settings.engine.autoRestoreEnglish);
    assert(!res.settings.launchAtLogin);
}

void testSerializeAndRoundTrip() {
    AppSettings original;
    original.enabled = false;
    original.engine.inputMethod = InputMethod::Vni;
    original.engine.enablePostSpaceEdit = false;
    original.engine.autoRestoreEnglish = true;
    original.launchAtLogin = true;

    const std::string text = vietinput::serializeConfig(original);
    auto parsed = vietinput::parseConfigString(text);
    assert(parsed.warnings.empty());
    assert(parsed.settings.enabled == original.enabled);
    assert(parsed.settings.engine.inputMethod == original.engine.inputMethod);
    assert(parsed.settings.engine.enablePostSpaceEdit == original.engine.enablePostSpaceEdit);
    assert(parsed.settings.engine.autoRestoreEnglish == original.engine.autoRestoreEnglish);
    assert(parsed.settings.launchAtLogin == original.launchAtLogin);
}

void testLoadCreateAndSaveTempFile() {
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / "osvnkey_config_test";
    const std::filesystem::path cfgPath = dir / "sub" / "config.ini";

    std::error_code ec;
    std::filesystem::remove_all(dir, ec);

    // 1. Missing file without createIfMissing
    auto missing = vietinput::loadConfigFile(cfgPath, false);
    assert(!missing.fileFound);
    assert(!std::filesystem::exists(cfgPath, ec));

    // 2. Create default file when createIfMissing = true
    auto created = vietinput::loadConfigFile(cfgPath, true);
    assert(!created.fileFound);
    assert(std::filesystem::exists(cfgPath, ec));
    assert(created.settings.enabled);
    assert(created.settings.engine.inputMethod == InputMethod::Telex);
    assert(!created.settings.launchAtLogin);

    // 3. Save custom settings and reload
    AppSettings custom;
    custom.enabled = true;
    custom.engine.inputMethod = InputMethod::Vni;
    custom.engine.enablePostSpaceEdit = true;
    custom.engine.autoRestoreEnglish = false;
    custom.launchAtLogin = true;
    assert(vietinput::saveConfigFile(cfgPath, custom));

    auto reloaded = vietinput::loadConfigFile(cfgPath, false);
    assert(reloaded.fileFound);
    assert(reloaded.warnings.empty());
    assert(reloaded.settings.engine.inputMethod == InputMethod::Vni);
    assert(!reloaded.settings.engine.autoRestoreEnglish);
    assert(reloaded.settings.launchAtLogin);

    std::filesystem::remove_all(dir, ec);
}

void testHotkeyParsingAndFormatting() {
    auto hk1 = vietinput::parseHotkey("option+space");
    assert(hk1.has_value());
    assert(!hk1->ctrl && hk1->alt && !hk1->meta && !hk1->shift && hk1->key == "space");
    assert(vietinput::formatHotkey(*hk1) == "option+space");

    auto hk2 = vietinput::parseHotkey("  Option + Space  ");
    assert(hk2.has_value() && *hk2 == *hk1);

    auto hk3 = vietinput::parseHotkey("alt+space");
    assert(hk3.has_value() && *hk3 == *hk1);

    auto hk4 = vietinput::parseHotkey("ctrl+option+space");
    assert(hk4.has_value());
    assert(hk4->ctrl && hk4->alt && !hk4->meta && !hk4->shift && hk4->key == "space");
    assert(vietinput::formatHotkey(*hk4) == "ctrl+option+space");

    auto hk5 = vietinput::parseHotkey("cmd+shift+v");
    assert(hk5.has_value());
    assert(!hk5->ctrl && !hk5->alt && hk5->meta && hk5->shift && hk5->key == "v");
    assert(vietinput::formatHotkey(*hk5) == "cmd+shift+v");

    auto hk6 = vietinput::parseHotkey("super+shift+z");
    assert(hk6.has_value());
    assert(!hk6->ctrl && !hk6->alt && hk6->meta && hk6->shift && hk6->key == "z");

    auto hk7 = vietinput::parseHotkey("f8");
    assert(hk7.has_value());
    assert(!hk7->ctrl && !hk7->alt && !hk7->meta && !hk7->shift && hk7->key == "f8");

    auto hk8 = vietinput::parseHotkey("shift+space");
    assert(hk8.has_value() && hk8->shift && hk8->key == "space");

    auto hkNone = vietinput::parseHotkey("none");
    assert(hkNone.has_value() && hkNone->isDisabled());
    assert(vietinput::formatHotkey(*hkNone) == "none");

    auto hkOff = vietinput::parseHotkey("off");
    assert(hkOff.has_value() && hkOff->isDisabled());

    // Invalid hotkeys
    assert(!vietinput::parseHotkey("a").has_value());
    assert(!vietinput::parseHotkey("shift+a").has_value());
    assert(!vietinput::parseHotkey("space").has_value());
    assert(!vietinput::parseHotkey("ctrl+unknown").has_value());
    assert(!vietinput::parseHotkey("ctrl+a+b").has_value());
    assert(!vietinput::parseHotkey("ctrl+").has_value());

    // Config INI round-trip with toggle_hotkey = option+space
    const std::string ini = "toggle_hotkey = option+space\n";
    auto parsed = vietinput::parseConfigString(ini);
    assert(parsed.warnings.empty());
    assert(parsed.settings.toggleHotkey == *hk1);
    const std::string serialized = vietinput::serializeConfig(parsed.settings);
    auto reparsed = vietinput::parseConfigString(serialized);
    assert(reparsed.warnings.empty());
    assert(reparsed.settings.toggleHotkey == *hk1);

    // Invalid toggle_hotkey in INI produces a warning and preserves default
    auto badIni = vietinput::parseConfigString("toggle_hotkey = badkey\n");
    assert(badIni.warnings.size() == 1);
    assert(badIni.settings.toggleHotkey == vietinput::Hotkey{});
}

} // namespace

int main() {
    testParseCommentsWhitespaceAndKeys();
    testInvalidValuesProduceWarningsWithoutCrashing();
    testSerializeAndRoundTrip();
    testLoadCreateAndSaveTempFile();
    testHotkeyParsingAndFormatting();
    return 0;
}
