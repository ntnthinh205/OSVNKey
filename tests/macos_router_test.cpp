#include <cassert>
#include <string>
#include <string_view>

#include "key_router.hpp"

namespace {

using vietinput::macos::DecisionKind;
using vietinput::macos::MacKeyDecision;
using vietinput::macos::MacKeyEvent;
using vietinput::macos::MacKeyRouter;
namespace keycode = vietinput::macos::keycode;

struct MacScreenSimulator {
    MacKeyRouter router;
    std::u32string screen;

    MacKeyDecision pressChar(char32_t ch, std::uint16_t kc = 0) {
        MacKeyEvent ev{
            .keyCode = kc,
            .unicodeChar = ch,
            .hasShift = (ch >= U'A' && ch <= U'Z'),
        };
        auto dec = router.handleKeyDown(ev);
        apply(dec, ch, false);
        return dec;
    }

    MacKeyDecision pressSpace() {
        return pressChar(U' ', keycode::kSpace);
    }

    MacKeyDecision pressBackspace(bool isAutorepeat = false) {
        MacKeyEvent ev{.keyCode = keycode::kDelete, .isAutorepeat = isAutorepeat};
        auto dec = router.handleKeyDown(ev);
        apply(dec, 0, true);
        return dec;
    }

    void type(std::u32string_view keys) {
        for (char32_t ch : keys) {
            pressChar(ch);
        }
    }

    void apply(const MacKeyDecision& dec, char32_t rawChar, bool isBackspace) {
        if (dec.kind == DecisionKind::ToggleEnabled) {
            return;
        }
        if (dec.kind == DecisionKind::Passthrough) {
            if (isBackspace) {
                if (!screen.empty()) {
                    screen.pop_back();
                }
            } else if (rawChar != 0) {
                screen.push_back(rawChar);
            }
            return;
        }
        for (std::size_t i = 0; i < dec.deleteBack && !screen.empty(); ++i) {
            screen.pop_back();
        }
        screen += dec.insertText;
    }
};

void testPlainTypingAndTelexMinimalInject() {
    MacScreenSimulator sim;

    // Plain typing "toi" -> zero synthetic injections (all Passthrough)
    assert(sim.pressChar(U't').kind == DecisionKind::Passthrough);
    assert(sim.pressChar(U'o').kind == DecisionKind::Passthrough);
    assert(sim.pressChar(U'i').kind == DecisionKind::Passthrough);
    assert(sim.screen == U"toi");

    // Telex "tooi" -> 2nd 'o' injects {deleteBack=1, "ô"}, 'i' is Passthrough
    MacScreenSimulator sim2;
    assert(sim2.pressChar(U't').kind == DecisionKind::Passthrough);
    assert(sim2.pressChar(U'o').kind == DecisionKind::Passthrough);
    auto d2 = sim2.pressChar(U'o');
    assert(d2.kind == DecisionKind::Inject);
    assert(d2.deleteBack == 1);
    assert(d2.insertText == U"ô");
    assert(sim2.pressChar(U'i').kind == DecisionKind::Passthrough);
    assert(sim2.screen == U"tôi");
}

void testPostSpaceReEditingDecisions() {
    MacScreenSimulator sim;
    sim.type(U"tooi");
    assert(sim.screen == U"tôi");

    auto sp = sim.pressSpace();
    assert(sp.kind == DecisionKind::Passthrough);
    assert(sim.screen == U"tôi ");

    auto bs = sim.pressBackspace();
    assert(bs.kind == DecisionKind::Passthrough);
    assert(bs.restoredFromHistory);
    assert(sim.screen == U"tôi");

    auto s = sim.pressChar(U's');
    assert(s.kind == DecisionKind::Inject);
    assert(s.deleteBack == 2);
    assert(s.insertText == U"ối");
    assert(sim.screen == U"tối");
}

void testBackspaceOptimization() {
    // Deleting trailing char 'i' from "tối" -> Passthrough (native delete)
    {
        MacScreenSimulator sim;
        sim.type(U"toois");
        assert(sim.screen == U"tối");
        auto bs = sim.pressBackspace();
        assert(bs.kind == DecisionKind::Passthrough);
        assert(sim.screen == U"tố");
    }

    // Tone shift on Backspace ("toán" -> "tóa") -> Inject {deleteBack=3, "óa"}
    {
        MacScreenSimulator sim;
        sim.type(U"toans");
        assert(sim.screen == U"toán");
        auto bs = sim.pressBackspace();
        assert(bs.kind == DecisionKind::Inject);
        assert(bs.deleteBack == 3);
        assert(bs.insertText == U"óa");
        assert(sim.screen == U"tóa");
    }
}

void testStrictInvalidation() {
    // Mouse click invalidates history
    {
        MacScreenSimulator sim;
        sim.type(U"tooi");
        sim.pressSpace();
        sim.router.onMouseClick();
        sim.pressBackspace();
        sim.pressChar(U's');
        assert(sim.screen == U"tôis");
    }

    // App switch invalidates history
    {
        MacScreenSimulator sim;
        sim.type(U"tooi");
        sim.pressSpace();
        sim.router.onAppSwitched();
        sim.pressBackspace();
        sim.pressChar(U's');
        assert(sim.screen == U"tôis");
    }

    // Navigation & control keys invalidate history and pass through
    for (std::uint16_t navKey : {keycode::kLeftArrow,
                                 keycode::kRightArrow,
                                 keycode::kReturn,
                                 keycode::kTab,
                                 keycode::kEscape}) {
        MacScreenSimulator sim;
        sim.type(U"tooi");
        sim.pressSpace();
        auto navDec = sim.router.handleKeyDown(MacKeyEvent{.keyCode = navKey});
        assert(navDec.kind == DecisionKind::Passthrough);
        sim.pressBackspace();
        sim.pressChar(U's');
        assert(sim.screen == U"tôis");
    }

    // Shortcut modifiers (Cmd+Z, Ctrl+W, Opt+Backspace) invalidate history and pass through
    {
        MacScreenSimulator sim;
        sim.type(U"tooi");
        sim.pressSpace();
        auto cmdZ = sim.router.handleKeyDown(MacKeyEvent{
            .unicodeChar = U'z',
            .hasCommand = true,
        });
        assert(cmdZ.kind == DecisionKind::Passthrough);
        assert(sim.router.engine().historySize() == 0);
    }
    {
        MacScreenSimulator sim;
        sim.type(U"tooi");
        sim.pressSpace();
        auto ctrlW = sim.router.handleKeyDown(MacKeyEvent{
            .unicodeChar = U'w',
            .hasControl = true,
        });
        assert(ctrlW.kind == DecisionKind::Passthrough);
        assert(sim.router.engine().historySize() == 0);
    }
    {
        MacScreenSimulator sim;
        sim.type(U"tooi");
        sim.pressSpace();
        auto optBs = sim.router.handleKeyDown(MacKeyEvent{
            .keyCode = keycode::kDelete,
            .hasOption = true,
        });
        assert(optBs.kind == DecisionKind::Passthrough);
        assert(sim.router.engine().historySize() == 0);
    }
}

void testToggleHotkey() {
    MacScreenSimulator sim;
    assert(sim.router.isEnabled());

    // Ctrl + Option + Space toggles off
    auto t1 = sim.router.handleKeyDown(MacKeyEvent{
        .keyCode = keycode::kSpace,
        .unicodeChar = U' ',
        .hasControl = true,
        .hasOption = true,
    });
    assert(t1.kind == DecisionKind::ToggleEnabled);
    assert(!sim.router.isEnabled());

    // Typing while disabled passes everything through unchanged
    sim.type(U"tooi");
    assert(sim.screen == U"tooi");

    // Ctrl + Option + Space toggles back on
    auto t2 = sim.router.handleKeyDown(MacKeyEvent{
        .keyCode = keycode::kSpace,
        .unicodeChar = U' ',
        .hasControl = true,
        .hasOption = true,
    });
    assert(t2.kind == DecisionKind::ToggleEnabled);
    assert(sim.router.isEnabled());

    sim.screen.clear();
    sim.type(U"tooi");
    assert(sim.screen == U"tôi");
}

void testAutorepeatBackspaceAndRedundantConfirm() {
    // Autorepeat Backspace passes through without synthetic edits and keeps active word synced
    {
        MacScreenSimulator sim;
        sim.type(U"toans");
        assert(sim.screen == U"toán");
        auto dec = sim.pressBackspace(true);
        assert(dec.kind == DecisionKind::Passthrough);
        assert(sim.screen == U"toá");
        assert(sim.router.engine().hasComposition());
        assert(sim.router.engine().preedit() == U"toa");
    }

    // Confirming redundant 'w' in "nguwow" swallows key cleanly (Inject with deleteBack=0, insert="")
    {
        MacScreenSimulator sim;
        sim.type(U"nguwo");
        assert(sim.screen == U"ngươ");
        auto w2 = sim.pressChar(U'w');
        assert(w2.kind == DecisionKind::Inject);
        assert(w2.deleteBack == 0);
        assert(w2.insertText.empty());
        assert(sim.screen == U"ngươ");
        sim.type(U"if");
        assert(sim.screen == U"người");
    }
}

void testAutorepeatBackspacePreservesHistory() {
    MacScreenSimulator sim;
    sim.type(U"toi");
    sim.pressSpace();
    sim.type(U"la");
    sim.pressSpace();
    assert(sim.screen == U"toi la ");

    // Hold Backspace across space + "la" + space -> restores "toi"
    assert(sim.pressBackspace(true).kind == DecisionKind::Passthrough); // ' '
    assert(sim.pressBackspace(true).kind == DecisionKind::Passthrough); // 'a'
    assert(sim.pressBackspace(true).kind == DecisionKind::Passthrough); // 'l'
    auto restored = sim.pressBackspace(true);                         // ' '
    assert(restored.kind == DecisionKind::Passthrough);
    assert(restored.restoredFromHistory);
    assert(sim.screen == U"toi");

    sim.type(U"os");
    assert(sim.screen == U"tối");
}

void testAutorepeatBackspaceOnToneShiftKeepsSyncAndHistory() {
    MacScreenSimulator sim;
    sim.type(U"toi");
    sim.pressSpace();
    sim.type(U"toans");
    assert(sim.screen == U"toi toán");
    assert(sim.router.engine().historySize() == 1);

    // Autorepeat BS on "toán" deletes 'n' natively -> "toi toá", clears tone on active_, keeps history
    auto bs1 = sim.pressBackspace(true);
    assert(bs1.kind == DecisionKind::Passthrough);
    assert(sim.screen == U"toi toá");
    assert(sim.router.engine().preedit() == U"toa");
    assert(sim.router.engine().historySize() == 1);

    // Continue holding BS through "toa" and space -> restores "toi"
    assert(sim.pressBackspace(true).kind == DecisionKind::Passthrough); // 'a' -> "to"
    assert(sim.pressBackspace(true).kind == DecisionKind::Passthrough); // 'o' -> "t"
    assert(sim.pressBackspace(true).kind == DecisionKind::Passthrough); // 't' -> ""
    auto restored = sim.pressBackspace(true);                         // ' ' -> restores "toi"
    assert(restored.kind == DecisionKind::Passthrough);
    assert(restored.restoredFromHistory);
    assert(sim.screen == U"toi");

    sim.type(U"os");
    assert(sim.screen == U"tối");
}

void testClickAndEditExistingWordViaSurroundingText() {
    using vietinput::macos::extractTrailingVietnameseWord;

    // Direct helper edge-case checks
    assert(!extractTrailingVietnameseWord(U"").has_value());
    assert(!extractTrailingVietnameseWord(U"hello ").has_value());
    assert(!extractTrailingVietnameseWord(U"window").has_value());
    assert(!extractTrailingVietnameseWord(U"123tôi").has_value());
    assert(extractTrailingVietnameseWord(U"tôi") == U"tôi");
    assert(extractTrailingVietnameseWord(U"xin chào người") == U"người");
    assert(extractTrailingVietnameseWord(U"đường") == U"đường");
    assert(extractTrailingVietnameseWord(U"123 tôi") == U"tôi");

    // 1. Click right after "xin chao toi" and press 'o' -> "tôi", then 's' -> "tối"
    {
        MacScreenSimulator sim;
        sim.screen = U"xin chao toi";
        sim.router.setSurroundingTextProvider([&]() -> std::optional<std::u32string> {
            return sim.screen;
        });
        sim.router.onMouseClick();

        auto dO = sim.pressChar(U'o');
        assert(dO.kind == DecisionKind::Inject);
        assert(dO.deleteBack == 2);
        assert(dO.insertText == U"ôi");
        assert(sim.screen == U"xin chao tôi");

        auto dS = sim.pressChar(U's');
        assert(dS.kind == DecisionKind::Inject);
        assert(dS.deleteBack == 2);
        assert(dS.insertText == U"ối");
        assert(sim.screen == U"xin chao tối");
    }

    // 2. Click after "tôi " -> Backspace deletes space -> 's' -> "tối"
    {
        MacScreenSimulator sim;
        sim.screen = U"tôi ";
        sim.router.setSurroundingTextProvider([&]() -> std::optional<std::u32string> {
            return sim.screen;
        });
        sim.router.onMouseClick();

        assert(sim.pressBackspace().kind == DecisionKind::Passthrough);
        assert(sim.screen == U"tôi");

        auto dS = sim.pressChar(U's');
        assert(dS.kind == DecisionKind::Inject);
        assert(dS.deleteBack == 2);
        assert(dS.insertText == U"ối");
        assert(sim.screen == U"tối");
    }

    // 3. Click after "to" -> type "ans" -> "toán"
    {
        MacScreenSimulator sim;
        sim.screen = U"to";
        sim.router.setSurroundingTextProvider([&]() -> std::optional<std::u32string> {
            return sim.screen;
        });
        sim.router.onMouseClick();

        sim.type(U"ans");
        assert(sim.screen == U"toán");
    }

    // 4. Click after English word "hello" -> press 's' -> Passthrough ("hellos")
    {
        MacScreenSimulator sim;
        sim.screen = U"hello";
        sim.router.setSurroundingTextProvider([&]() -> std::optional<std::u32string> {
            return sim.screen;
        });
        sim.router.onMouseClick();

        auto dS = sim.pressChar(U's');
        assert(dS.kind == DecisionKind::Passthrough);
        assert(sim.screen == U"hellos");
    }

    // 5. enablePostSpaceEdit = false disables surrounding-text restore
    {
        MacScreenSimulator sim;
        auto cfg = sim.router.config();
        cfg.enablePostSpaceEdit = false;
        sim.router.setConfig(cfg);
        sim.screen = U"tôi";
        bool providerCalled = false;
        sim.router.setSurroundingTextProvider([&]() -> std::optional<std::u32string> {
            providerCalled = true;
            return sim.screen;
        });
        sim.router.onMouseClick();

        auto dS = sim.pressChar(U's');
        assert(!providerCalled);
        assert(dS.kind == DecisionKind::Passthrough);
        assert(sim.screen == U"tôis");
    }
}

void testCustomToggleHotkeys() {
    // 1. Custom toggle_hotkey = option+space (macOS sends U+00A0 non-breaking space!)
    {
        vietinput::Hotkey optSpace{
            .ctrl = false,
            .alt = true,
            .meta = false,
            .shift = false,
            .key = "space",
        };
        MacScreenSimulator sim;
        sim.router.setToggleHotkey(optSpace);
        assert(sim.router.isEnabled());

        // Old Ctrl+Opt+Space no longer toggles
        auto oldHk = sim.router.handleKeyDown(MacKeyEvent{
            .keyCode = keycode::kSpace,
            .unicodeChar = U' ',
            .hasControl = true,
            .hasOption = true,
        });
        assert(oldHk.kind == DecisionKind::Passthrough);
        assert(sim.router.isEnabled());

        // Autorepeat Option+Space swallows without toggling
        auto rep = sim.router.handleKeyDown(MacKeyEvent{
            .keyCode = keycode::kSpace,
            .unicodeChar = 0x00A0,
            .hasOption = true,
            .isAutorepeat = true,
        });
        assert(rep.kind == DecisionKind::Inject);
        assert(rep.deleteBack == 0 && rep.insertText.empty());
        assert(sim.router.isEnabled());

        // Single Option+Space toggles off
        auto t1 = sim.router.handleKeyDown(MacKeyEvent{
            .keyCode = keycode::kSpace,
            .unicodeChar = 0x00A0,
            .hasOption = true,
        });
        assert(t1.kind == DecisionKind::ToggleEnabled);
        assert(!sim.router.isEnabled());

        // Typing while disabled stays English
        sim.type(U"tooi");
        assert(sim.screen == U"tooi");

        // Option+Space toggles back on
        auto t2 = sim.router.handleKeyDown(MacKeyEvent{
            .keyCode = keycode::kSpace,
            .unicodeChar = 0x00A0,
            .hasOption = true,
        });
        assert(t2.kind == DecisionKind::ToggleEnabled);
        assert(sim.router.isEnabled());
    }

    // 2. Option+V (macOS sends '√' U+221A, matched via virtual keycode 0x09)
    {
        MacKeyRouter router(vietinput::EngineConfig{}, vietinput::Hotkey{
            .ctrl = false, .alt = true, .meta = false, .shift = false, .key = "v",
        });
        auto t = router.handleKeyDown(MacKeyEvent{
            .keyCode = 0x09,
            .unicodeChar = 0x221A,
            .hasOption = true,
        });
        assert(t.kind == DecisionKind::ToggleEnabled);
        assert(!router.isEnabled());
    }

    // 3. Disabled hotkey ("none") never toggles
    {
        MacKeyRouter router(vietinput::EngineConfig{}, vietinput::Hotkey{
            .ctrl = false, .alt = false, .meta = false, .shift = false, .key = "",
        });
        auto d = router.handleKeyDown(MacKeyEvent{
            .keyCode = keycode::kSpace,
            .unicodeChar = U' ',
            .hasControl = true,
            .hasOption = true,
        });
        assert(d.kind == DecisionKind::Passthrough);
        assert(router.isEnabled());
    }
}

} // namespace

int main() {
    testPlainTypingAndTelexMinimalInject();
    testPostSpaceReEditingDecisions();
    testBackspaceOptimization();
    testStrictInvalidation();
    testToggleHotkey();
    testAutorepeatBackspaceAndRedundantConfirm();
    testAutorepeatBackspacePreservesHistory();
    testAutorepeatBackspaceOnToneShiftKeepsSyncAndHistory();
    testClickAndEditExistingWordViaSurroundingText();
    testCustomToggleHotkeys();
    return 0;
}
