#include <cassert>
#include <string>
#include <string_view>

#include "vietinput/engine.hpp"

namespace {

using vietinput::Engine;
using vietinput::EngineConfig;
using vietinput::EngineUpdate;
using vietinput::InputMethod;

struct ScreenSimulator {
    Engine engine;
    std::u32string screen;

    explicit ScreenSimulator(EngineConfig cfg = {}) : engine(cfg) {}

    EngineUpdate type(std::u32string_view keys) {
        EngineUpdate last;
        for (char32_t ch : keys) {
            last = key(ch);
        }
        return last;
    }

    EngineUpdate key(char32_t ch) {
        auto upd = engine.insert(ch);
        if (upd.action.passthrough) {
            screen.push_back(ch);
        } else {
            applyDiff(upd.action);
        }
        return upd;
    }

    EngineUpdate bs() {
        auto upd = engine.backspace();
        if (upd.action.passthrough) {
            if (!screen.empty()) {
                screen.pop_back();
            }
        } else {
            applyDiff(upd.action);
        }
        return upd;
    }

    void applyDiff(const vietinput::EditAction& action) {
        for (std::size_t i = 0; i < action.deleteBack && !screen.empty(); ++i) {
            screen.pop_back();
        }
        screen += action.insertText;
    }
};

void testAddToneAfterSpace() {
    ScreenSimulator sim;
    sim.type(U"tooi");
    assert(sim.screen == U"tôi");
    sim.key(U' ');
    assert(sim.screen == U"tôi ");
    auto upd = sim.bs();
    assert(upd.restoredFromHistory);
    assert(sim.screen == U"tôi");
    sim.key(U's');
    assert(sim.screen == U"tối");
}

void testChangeAndClearToneAfterSpace() {
    {
        ScreenSimulator sim;
        sim.type(U"toois");
        assert(sim.screen == U"tối");
        sim.key(U' ');
        sim.bs();
        sim.key(U'f');
        assert(sim.screen == U"tồi");
    }
    {
        ScreenSimulator sim;
        sim.type(U"toois");
        sim.key(U' ');
        sim.bs();
        sim.key(U'z');
        assert(sim.screen == U"tôi");
    }
}

void testAddVowelModifierAfterSpace() {
    ScreenSimulator sim;
    sim.type(U"toi");
    assert(sim.screen == U"toi");
    sim.key(U' ');
    sim.bs();
    sim.key(U'o');
    assert(sim.screen == U"tôi");
}

void testDeleteCharAndRetypeRhyme() {
    ScreenSimulator sim;
    sim.type(U"toi");
    sim.key(U' ');
    sim.bs(); // restores "toi"
    sim.bs(); // deletes 'i' -> "to"
    assert(sim.screen == U"to");
    sim.type(U"ans");
    assert(sim.screen == U"toán");
}

void testToneShiftOnBackspaceInsideRestoredWord() {
    ScreenSimulator sim;
    sim.type(U"toans");
    assert(sim.screen == U"toán");
    sim.key(U' ');
    sim.bs(); // restores "toán"
    sim.bs(); // deletes 'n', tone shifts from 'a' to 'o' -> "tóa"
    assert(sim.screen == U"tóa");
}

void testMultiWordWalkBackAcrossHistory() {
    ScreenSimulator sim;
    sim.type(U"toi");
    sim.key(U' ');
    sim.type(U"la");
    sim.key(U' ');
    assert(sim.screen == U"toi la ");

    sim.bs(); // restores "la"
    assert(sim.screen == U"toi la");
    sim.bs(); // "l"
    assert(sim.screen == U"toi l");
    sim.bs(); // "" (active becomes empty)
    assert(sim.screen == U"toi ");
    sim.bs(); // deletes space and restores "toi"
    assert(sim.screen == U"toi");
    sim.type(U"os");
    assert(sim.screen == U"tối");
}

void testMultipleSpacesBeforeBackspace() {
    ScreenSimulator sim;
    sim.type(U"tooi");
    sim.key(U' ');
    sim.key(U' ');
    assert(sim.screen == U"tôi  ");
    auto u1 = sim.bs();
    assert(!u1.restoredFromHistory);
    assert(sim.screen == U"tôi ");
    auto u2 = sim.bs();
    assert(u2.restoredFromHistory);
    assert(sim.screen == U"tôi");
    sim.key(U's');
    assert(sim.screen == U"tối");
}

void testPunctuationDelimiters() {
    {
        ScreenSimulator sim;
        sim.type(U"tooi");
        sim.key(U'.');
        sim.bs();
        sim.key(U's');
        assert(sim.screen == U"tối");
    }
    {
        ScreenSimulator sim;
        sim.type(U"tooi");
        sim.key(U',');
        sim.key(U' ');
        assert(sim.screen == U"tôi, ");
        sim.bs();
        sim.bs();
        sim.key(U's');
        assert(sim.screen == U"tối");
    }
}

void testHistoryInvalidationAndEnterAndToggle() {
    // Explicit invalidateHistory (e.g., arrow keys, mouse click, focus change)
    {
        ScreenSimulator sim;
        sim.type(U"tooi");
        sim.key(U' ');
        sim.engine.invalidateHistory();
        sim.bs();
        sim.key(U's');
        assert(sim.screen == U"tôis");
    }

    // Enter clears history
    {
        ScreenSimulator sim;
        sim.type(U"tooi");
        sim.key(U'\n');
        sim.bs();
        sim.key(U's');
        assert(sim.screen == U"tôis");
    }

    // Feature toggle enablePostSpaceEdit = false
    {
        ScreenSimulator sim(EngineConfig{.enablePostSpaceEdit = false});
        sim.type(U"tooi");
        sim.key(U' ');
        sim.bs();
        sim.key(U's');
        assert(sim.screen == U"tôis");
    }
}

void testRestoreFromSurroundingText() {
    Engine engine;
    assert(!engine.restoreFromSurroundingText(U""));
    assert(engine.restoreFromSurroundingText(U"tôi"));
    assert(engine.hasComposition());
    assert(engine.preedit() == U"tôi");

    auto upd = engine.insert(U's');
    assert(upd.preedit == U"tối");
    assert(upd.action.deleteBack == 2);
    assert(upd.action.insertText == U"ối");
    assert(!upd.action.passthrough);
}

void testCasePreservationAndVniPostSpace() {
    {
        ScreenSimulator sim;
        sim.type(U"Tooi");
        sim.key(U' ');
        sim.bs();
        sim.key(U's');
        assert(sim.screen == U"Tối");
    }
    {
        ScreenSimulator sim;
        sim.type(U"TOOI");
        sim.key(U' ');
        sim.bs();
        sim.key(U's');
        assert(sim.screen == U"TỐI");
    }
    {
        ScreenSimulator sim(EngineConfig{.inputMethod = InputMethod::Vni});
        sim.type(U"to6i");
        assert(sim.screen == U"tôi");
        sim.key(U' ');
        sim.bs();
        sim.key(U'1');
        assert(sim.screen == U"tối");
    }
}

void testHistoryRingBufferBound() {
    ScreenSimulator sim;
    for (int i = 0; i < 25; ++i) {
        sim.type(U"an");
        sim.key(U' ');
    }
    assert(sim.engine.historySize() == 16);

    // Popping all 16 stored tokens works cleanly without crashing.
    for (int i = 0; i < 16; ++i) {
        auto u1 = sim.bs(); // restore "an"
        assert(u1.restoredFromHistory);
        sim.bs(); // "a"
        sim.bs(); // ""
    }
    assert(sim.engine.historySize() == 0);
    auto uPast = sim.bs();
    assert(uPast.action.passthrough);
    assert(!uPast.restoredFromHistory);
}

} // namespace

int main() {
    testAddToneAfterSpace();
    testChangeAndClearToneAfterSpace();
    testAddVowelModifierAfterSpace();
    testDeleteCharAndRetypeRhyme();
    testToneShiftOnBackspaceInsideRestoredWord();
    testMultiWordWalkBackAcrossHistory();
    testMultipleSpacesBeforeBackspace();
    testPunctuationDelimiters();
    testHistoryInvalidationAndEnterAndToggle();
    testRestoreFromSurroundingText();
    testCasePreservationAndVniPostSpace();
    testHistoryRingBufferBound();
    return 0;
}
