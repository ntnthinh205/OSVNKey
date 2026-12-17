#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "vietinput/config.hpp"
#include "vietinput/syllable.hpp"

namespace vietinput {

struct WordState {
    Syllable syllable;
    std::u32string rawKeys;
    bool restoredRaw = false;       // True after English auto-restore fallback
    bool lastActionWasUndo = false; // True immediately after a double-key undo
    bool standaloneW = false;       // True when trailing 'ư' was inserted by standalone 'w'
    bool autoHornedO = false;       // True when 'o' was auto-horned after 'ư' in Telex

    bool empty() const;
    void clear();
    std::u32string render() const;
    void backspace();
};

// Returns true if `ch` should be consumed as part of a word in the given state/config.
// ASCII letters are always word characters; digits '0'-'9' are word characters only in VNI
// when a word is already in progress so standalone leading numbers stay untouched.
bool isWordKey(char32_t ch, const WordState& state, const EngineConfig& config);

// Validate whether a Syllable can be a valid Vietnamese syllable (including valid mid-word prefixes).
bool isValidVietnameseSyllable(const Syllable& syllable);

// Apply one word keystroke to `state` according to `config` (Telex or VNI).
void applyKey(WordState& state, char32_t ch, const EngineConfig& config);

// Extract the trailing Vietnamese syllable immediately before the cursor from `textBeforeCursor`.
// Returns std::nullopt if the cursor is not immediately after a valid Vietnamese word.
std::optional<std::u32string> extractTrailingVietnameseWord(std::u32string_view textBeforeCursor);

} // namespace vietinput
