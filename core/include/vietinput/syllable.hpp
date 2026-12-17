#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "vietinput/config.hpp"

namespace vietinput {

enum class Tone {
    None = 0,
    Acute,  // Sắc  (á)
    Grave,  // Huyền (à)
    Hook,   // Hỏi  (ả)
    Tilde,  // Ngã  (ã)
    Dot,    // Nặng (ạ)
};

enum class VowelMod {
    None = 0,
    Circumflex, // â, ê, ô
    Breve,      // ă
    Horn,       // ơ, ư
};

struct DecomposedChar {
    char32_t baseLower = 0; // ASCII lowercase base ('a'-'z') or original char if non-letter
    VowelMod mod = VowelMod::None;
    Tone tone = Tone::None;
    bool isUpper = false;
    bool isDStroke = false; // đ / Đ
    bool isVowel = false;
};

struct SyllableChar {
    char32_t baseLower = 0;
    VowelMod mod = VowelMod::None;
    bool isUpper = false;
    bool isDStroke = false;

    bool isVowel() const;
};

// Unicode NFC helpers for Vietnamese characters.
bool isVowelBase(char32_t baseLower);
bool isAsciiLetter(char32_t ch);
char32_t toLowerAscii(char32_t ch);
char32_t toUpperAscii(char32_t ch);

// Compose a Vietnamese vowel (baseLower in {a, e, i, o, u, y}) into NFC code point.
// Returns base letter (with case) if the combination is unsupported (e.g., 'i' + Circumflex).
char32_t composeVowel(char32_t baseLower, VowelMod mod, Tone tone, bool isUpper);

// Compose any SyllableChar with an optional Tone into NFC code point.
char32_t composeChar(const SyllableChar& ch, Tone tone = Tone::None);

// Decompose a Unicode NFC character into base letter, vowel modifier, tone, and case.
DecomposedChar decomposeChar(char32_t ch);

class Syllable {
public:
    std::vector<SyllableChar> chars;
    Tone tone = Tone::None;

    bool empty() const { return chars.empty(); }
    std::size_t size() const { return chars.size(); }
    void clear();

    // Parse a Unicode NFC string into a Syllable (used for surrounding text / re-editing).
    static Syllable fromUnicode(std::u32string_view text);

    // Find the character index in `chars` where the tone mark should be placed.
    std::optional<std::size_t> findToneTargetIndex() const;

    // Render this syllable back to a canonical Unicode NFC string.
    std::u32string render() const;
};

} // namespace vietinput
