#include <cassert>
#include <string>
#include <string_view>

#include "vietinput/engine.hpp"

namespace {

using vietinput::Engine;
using vietinput::EngineConfig;
using vietinput::InputMethod;

std::u32string typeWord(Engine& engine, std::u32string_view keys) {
    engine.reset();
    for (char32_t ch : keys) {
        engine.insert(ch);
    }
    return engine.preedit();
}

void testTelexBasicVowelsAndConsonants() {
    Engine e;
    assert(typeWord(e, U"aa") == U"â");
    assert(typeWord(e, U"aw") == U"ă");
    assert(typeWord(e, U"ee") == U"ê");
    assert(typeWord(e, U"oo") == U"ô");
    assert(typeWord(e, U"ow") == U"ơ");
    assert(typeWord(e, U"uw") == U"ư");
    assert(typeWord(e, U"w") == U"ư");
    assert(typeWord(e, U"dd") == U"đ");

    assert(typeWord(e, U"uow") == U"ươ");
    assert(typeWord(e, U"nguwoif") == U"người");
    assert(typeWord(e, U"nguowif") == U"người");
    assert(typeWord(e, U"nguoifw") == U"người");
    assert(typeWord(e, U"quow") == U"quơ");
    assert(typeWord(e, U"hoawcj") == U"hoặc");
    assert(typeWord(e, U"muaw") == U"mưa");
    assert(typeWord(e, U"luuw") == U"lưu");
}

void testFreeOrderAndToneEdit() {
    Engine e;
    assert(typeWord(e, U"toois") == U"tối");
    assert(typeWord(e, U"toios") == U"tối");
    assert(typeWord(e, U"toiso") == U"tối");

    assert(typeWord(e, U"tieengs") == U"tiếng");
    assert(typeWord(e, U"tienges") == U"tiếng");
    assert(typeWord(e, U"tiengse") == U"tiếng");

    assert(typeWord(e, U"vieetj") == U"việt");
    assert(typeWord(e, U"vietej") == U"việt");
    assert(typeWord(e, U"viejet") == U"việt");

    assert(typeWord(e, U"dduongwf") == U"đường");

    // Tone replacement and clearing
    assert(typeWord(e, U"tooisf") == U"tồi");
    assert(typeWord(e, U"tooisz") == U"tôi");
}

void testDoubleKeyUndo() {
    Engine e;
    assert(typeWord(e, U"ass") == U"as");
    assert(typeWord(e, U"aaa") == U"aa");
    assert(typeWord(e, U"ddd") == U"dd");
    assert(typeWord(e, U"eee") == U"ee");
    assert(typeWord(e, U"ooo") == U"oo");
    assert(typeWord(e, U"aww") == U"aw");
    assert(typeWord(e, U"oww") == U"ow");
    assert(typeWord(e, U"uww") == U"uw");
    assert(typeWord(e, U"ww") == U"w");
    assert(typeWord(e, U"www") == U"ww");

    // Continuing to type after double-key undo must not duplicate the undo key
    // or re-apply Vietnamese tones/diacritics.
    assert(typeWord(e, U"pussh") == U"push");
    assert(typeWord(e, U"misss") == U"miss");
    assert(typeWord(e, U"passsword") == U"password");
    assert(typeWord(e, U"awwesome") == U"awesome");
    assert(typeWord(e, U"boook") == U"book");
    assert(typeWord(e, U"seeed") == U"seed");
    assert(typeWord(e, U"dddos") == U"ddos");
    assert(typeWord(e, U"xooong") == U"xoong");
}

void testClassicTonePlacement() {
    Engine e;
    assert(typeWord(e, U"hoaf") == U"hòa");
    assert(typeWord(e, U"hoef") == U"hòe");
    assert(typeWord(e, U"thuyr") == U"thủy");
    assert(typeWord(e, U"tuys") == U"túy");
    assert(typeWord(e, U"toans") == U"toán");
}

void testCasePreservation() {
    Engine e;
    assert(typeWord(e, U"Tooi") == U"Tôi");
    assert(typeWord(e, U"TOOI") == U"TÔI");
    assert(typeWord(e, U"Dduongwf") == U"Đường");
    assert(typeWord(e, U"DDUONGWF") == U"ĐƯỜNG");
}

void testEnglishAutoRestore() {
    Engine e;
    assert(typeWord(e, U"window") == U"window");
    assert(typeWord(e, U"bufffer") == U"buffer");
    assert(typeWord(e, U"errror") == U"error");
    assert(typeWord(e, U"push") == U"push");
    assert(typeWord(e, U"status") == U"status");
    assert(typeWord(e, U"text") == U"text");
    assert(typeWord(e, U"git") == U"git");
    assert(typeWord(e, U"world") == U"world");
    assert(typeWord(e, U"linux") == U"linux");
    assert(typeWord(e, U"macos") == U"macos");
    assert(typeWord(e, U"class") == U"class");
    assert(typeWord(e, U"return") == U"return");
}

void testVniMode() {
    Engine e(EngineConfig{.inputMethod = InputMethod::Vni});
    assert(typeWord(e, U"to6i1") == U"tối");
    assert(typeWord(e, U"ngu7o7i2") == U"người");
    assert(typeWord(e, U"d9u7o7ng2") == U"đường");
    assert(typeWord(e, U"a8n") == U"ăn");
    assert(typeWord(e, U"a11") == U"a1");
    assert(typeWord(e, U"to6i10") == U"tôi");

    // Leading numbers should NOT be consumed as composition in VNI.
    e.reset();
    auto r1 = e.insert(U'1');
    assert(r1.action.passthrough);
    assert(r1.committed == U"1");
    assert(!e.hasComposition());
    auto r2 = e.insert(U'2');
    assert(r2.action.passthrough);
    assert(r2.committed == U"2");
    auto r3 = e.insert(U'3');
    assert(r3.action.passthrough);
    assert(r3.committed == U"3");
}

void testDroppedCharacterRegressions() {
    Engine e;
    // Standalone-'w' undo must preserve preceding consonants
    assert(typeWord(e, U"tww") == U"tw");
    assert(typeWord(e, U"chww") == U"chw");

    // Telex "u w o w" should confirm ươ without undoing, while "u o w w" still undoes
    assert(typeWord(e, U"nguwowif") == U"người");
    assert(typeWord(e, U"dduwowcj") == U"được");
    assert(typeWord(e, U"cuwowif") == U"cười");
    assert(typeWord(e, U"nguoww") == U"nguow");

    // English vowel clusters (ea, ou, ei...) should auto-restore before swallowing trailing letters
    assert(typeWord(e, U"dead") == U"dead");
    assert(typeWord(e, U"read") == U"read");
    assert(typeWord(e, U"head") == U"head");
    assert(typeWord(e, U"about") == U"about");
    assert(typeWord(e, U"would") == U"would");
    assert(typeWord(e, U"your") == U"your");
    assert(typeWord(e, U"their") == U"their");

    // Valid Vietnamese words with 2- and 3-vowel clusters must remain intact
    assert(typeWord(e, U"khuya") == U"khuya");
    assert(typeWord(e, U"khuyur") == U"khuỷu");
    assert(typeWord(e, U"chuyeenr") == U"chuyển");
    assert(typeWord(e, U"nguyeetj") == U"nguyệt");
    assert(typeWord(e, U"quyeenf") == U"quyền");
    assert(typeWord(e, U"giuwowngf") == U"giường");
    assert(typeWord(e, U"giuwax") == U"giữa");
    assert(typeWord(e, U"quoocs") == U"quốc");
    assert(typeWord(e, U"quawngj") == U"quặng");
    assert(typeWord(e, U"hoawcj") == U"hoặc");
    assert(typeWord(e, U"nhieeuf") == U"nhiều");
    assert(typeWord(e, U"ruwowuj") == U"rượu");
}

} // namespace

int main() {
    testTelexBasicVowelsAndConsonants();
    testFreeOrderAndToneEdit();
    testDoubleKeyUndo();
    testClassicTonePlacement();
    testCasePreservation();
    testEnglishAutoRestore();
    testVniMode();
    testDroppedCharacterRegressions();
    return 0;
}
