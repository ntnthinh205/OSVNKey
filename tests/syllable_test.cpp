#include <array>
#include <cassert>
#include <string>

#include "vietinput/syllable.hpp"

namespace {

using vietinput::Syllable;
using vietinput::Tone;
using vietinput::VowelMod;

std::u32string withTone(std::u32string_view base, Tone tone) {
    Syllable s = Syllable::fromUnicode(base);
    s.tone = tone;
    return s.render();
}

void testRoundTripAllVowelsAndDStroke() {
    struct VowelSpec {
        char32_t base;
        VowelMod mod;
    };

    constexpr std::array<VowelSpec, 12> kSpecs = {{
        {U'a', VowelMod::None},
        {U'a', VowelMod::Breve},
        {U'a', VowelMod::Circumflex},
        {U'e', VowelMod::None},
        {U'e', VowelMod::Circumflex},
        {U'i', VowelMod::None},
        {U'o', VowelMod::None},
        {U'o', VowelMod::Circumflex},
        {U'o', VowelMod::Horn},
        {U'u', VowelMod::None},
        {U'u', VowelMod::Horn},
        {U'y', VowelMod::None},
    }};

    constexpr std::array<Tone, 6> kTones = {
        Tone::None, Tone::Acute, Tone::Grave, Tone::Hook, Tone::Tilde, Tone::Dot,
    };

    for (const auto& spec : kSpecs) {
        for (Tone tone : kTones) {
            for (bool isUpper : {false, true}) {
                const char32_t composed = vietinput::composeVowel(spec.base, spec.mod, tone, isUpper);
                const auto dec = vietinput::decomposeChar(composed);
                assert(dec.baseLower == spec.base);
                assert(dec.mod == spec.mod);
                assert(dec.tone == tone);
                assert(dec.isUpper == isUpper);
                assert(dec.isVowel);
                assert(!dec.isDStroke);
            }
        }
    }

    // đ / Đ
    auto decLowerD = vietinput::decomposeChar(U'đ');
    assert(decLowerD.baseLower == U'd' && decLowerD.isDStroke && !decLowerD.isUpper && !decLowerD.isVowel);
    auto decUpperD = vietinput::decomposeChar(U'Đ');
    assert(decUpperD.baseLower == U'd' && decUpperD.isDStroke && decUpperD.isUpper && !decUpperD.isVowel);
}

void testClassicTonePlacement() {
    // Open oa, oe, uy: classic placement puts tone on the first vowel
    assert(withTone(U"hoa", Tone::Grave) == U"hòa");
    assert(withTone(U"hoe", Tone::Grave) == U"hòe");
    assert(withTone(U"thuy", Tone::Hook) == U"thủy");
    assert(withTone(U"tuy", Tone::Acute) == U"túy");

    // oa, uy WITH coda: tone on second vowel
    assert(withTone(U"toan", Tone::Acute) == U"toán");
    assert(withTone(U"hoan", Tone::Grave) == U"hoàn");
    assert(withTone(U"huynh", Tone::Grave) == U"huỳnh");
    assert(withTone(U"tuyêt", Tone::Dot) == U"tuyệt");
}

void testOnsetEdgeCasesQuAndGi() {
    // "qu" + vowel: 'u' is onset
    assert(withTone(U"qua", Tone::Hook) == U"quả");
    assert(withTone(U"quy", Tone::Acute) == U"quý");
    assert(withTone(U"quôc", Tone::Acute) == U"quốc");

    // "gi" + vowel: 'i' is onset
    assert(withTone(U"gia", Tone::Acute) == U"giá");
    assert(withTone(U"gioi", Tone::Hook) == U"giỏi");
    assert(withTone(U"giương", Tone::Grave) == U"giường");

    // "gi" without following vowel: 'i' IS the vowel nucleus
    assert(withTone(U"gi", Tone::Grave) == U"gì");
    assert(withTone(U"gin", Tone::Grave) == U"gìn");
}

void testPriorityAndMultiVowelClusters() {
    // Priority 1: ê / ơ
    assert(withTone(U"tiêng", Tone::Acute) == U"tiếng");
    assert(withTone(U"thuyên", Tone::Grave) == U"thuyền");
    assert(withTone(U"ngươi", Tone::Grave) == U"người");
    assert(withTone(U"nươc", Tone::Acute) == U"nước");
    assert(withTone(U"tươi", Tone::Acute) == U"tưới");

    // Priority 2: â / ă / ô
    assert(withTone(U"tôi", Tone::Acute) == U"tối");
    assert(withTone(U"tuân", Tone::Grave) == U"tuần");
    assert(withTone(U"hoăc", Tone::Dot) == U"hoặc");

    // 3-vowel clusters
    assert(withTone(U"oai", Tone::Acute) == U"oái");
    assert(withTone(U"oay", Tone::Acute) == U"oáy");
    assert(withTone(U"khuya", Tone::Hook) == U"khuỷa");
    assert(withTone(U"khuyu", Tone::Hook) == U"khuỷu");

    // Open 2-vowel clusters (non oa/oe/uy): tone on first vowel
    assert(withTone(U"mai", Tone::Acute) == U"mái");
    assert(withTone(U"bao", Tone::Acute) == U"báo");
    assert(withTone(U"mua", Tone::Acute) == U"múa");
    assert(withTone(U"mia", Tone::Acute) == U"mía");
    assert(withTone(U"nui", Tone::Acute) == U"núi");
    assert(withTone(U"lưu", Tone::Acute) == U"lứu");
}

void testDecomposeReEditAndCasePreservation() {
    // Re-editing an already accented word (foundation for Post-Space / Surrounding Text)
    Syllable s = Syllable::fromUnicode(U"Tôi");
    assert(s.tone == Tone::None);
    s.tone = Tone::Acute;
    assert(s.render() == U"Tối");

    Syllable s2 = Syllable::fromUnicode(U"Tối");
    assert(s2.tone == Tone::Acute);
    s2.tone = Tone::Grave;
    assert(s2.render() == U"Tồi");
    s2.tone = Tone::None;
    assert(s2.render() == U"Tôi");

    // Mixed case & Đ preservation
    Syllable s3 = Syllable::fromUnicode(U"ĐƯỜNG");
    assert(s3.tone == Tone::Grave);
    s3.tone = Tone::Acute;
    assert(s3.render() == U"ĐƯỚNG");

    Syllable s4 = Syllable::fromUnicode(U"ToOi");
    s4.chars[1].mod = VowelMod::Circumflex;
    s4.chars.erase(s4.chars.begin() + 2);
    s4.tone = Tone::Acute;
    assert(s4.render() == U"Tối");
}

} // namespace

int main() {
    testRoundTripAllVowelsAndDStroke();
    testClassicTonePlacement();
    testOnsetEdgeCasesQuAndGi();
    testPriorityAndMultiVowelClusters();
    testDecomposeReEditAndCasePreservation();
    return 0;
}
