#include <cassert>
#include "vietinput/engine.hpp"

namespace {

void testComputeDiff() {
    // Pure insertion
    auto d1 = vietinput::computeDiff(U"a", U"ab");
    assert(d1.deleteBack == 0);
    assert(d1.insertText == U"b");
    assert(!d1.passthrough);

    // Pure deletion
    auto d2 = vietinput::computeDiff(U"ab", U"a");
    assert(d2.deleteBack == 1);
    assert(d2.insertText.empty());
    assert(!d2.passthrough);

    // Tone change with shared prefix: "tôi" -> "tối"
    auto d3 = vietinput::computeDiff(U"tôi", U"tối");
    assert(d3.deleteBack == 2);
    assert(d3.insertText == U"ối");
    assert(!d3.passthrough);

    // Identical strings -> noop
    auto d4 = vietinput::computeDiff(U"người", U"người");
    assert(d4.isNoop());
}

void testEngineLifecycle() {
    vietinput::Engine engine;

    // Default config
    assert(engine.config().inputMethod == vietinput::InputMethod::Telex);

    // Backspace when empty -> passthrough
    auto emptyBs = engine.backspace();
    assert(emptyBs.preedit.empty());
    assert(!emptyBs.committed.has_value());
    assert(emptyBs.action.passthrough);

    // Insert
    auto result = engine.insert(U'a');
    assert(result.preedit == U"a");
    assert(result.action.deleteBack == 0);
    assert(result.action.insertText == U"a");
    assert(!result.action.passthrough);
    assert(engine.hasComposition());

    // Backspace on active composition
    result = engine.backspace();
    assert(result.preedit.empty());
    assert(result.action.deleteBack == 1);
    assert(result.action.insertText.empty());
    assert(!result.action.passthrough);
    assert(!engine.hasComposition());

    // Commit must clear both active_ and preedit_, and push onto history
    engine.insert(U'a');
    engine.insert(U'n');
    result = engine.commit();
    assert(result.committed.has_value());
    assert(*result.committed == U"an");
    assert(result.preedit.empty());
    assert(engine.preedit().empty());
    assert(!engine.hasComposition());
    assert(engine.historySize() == 1);

    // Second commit on empty buffer yields nullopt
    auto secondCommit = engine.commit();
    assert(!secondCommit.committed.has_value());
    assert(engine.preedit().empty());

    // invalidateHistory clears history
    engine.invalidateHistory();
    assert(engine.historySize() == 0);

    // Reset clears both active composition and history
    engine.insert(U'a');
    engine.insert(U' ');
    assert(engine.historySize() == 1);
    engine.insert(U'x');
    result = engine.reset();
    assert(result.preedit.empty());
    assert(engine.preedit().empty());
    assert(!result.committed.has_value());
    assert(!engine.hasComposition());
    assert(engine.historySize() == 0);
}

} // namespace

int main() {
    testComputeDiff();
    testEngineLifecycle();
    return 0;
}
