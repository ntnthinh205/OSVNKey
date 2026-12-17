#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace vietinput {

inline std::u32string utf8ToUtf32(std::string_view input) {
    std::u32string out;
    out.reserve(input.size());
    std::size_t i = 0;
    while (i < input.size()) {
        const auto c = static_cast<unsigned char>(input[i]);
        char32_t cp = 0;
        std::size_t extra = 0;
        if ((c & 0x80u) == 0) {
            cp = c;
            extra = 0;
        } else if ((c & 0xE0u) == 0xC0u) {
            cp = c & 0x1Fu;
            extra = 1;
        } else if ((c & 0xF0u) == 0xE0u) {
            cp = c & 0x0Fu;
            extra = 2;
        } else if ((c & 0xF8u) == 0xF0u) {
            cp = c & 0x07u;
            extra = 3;
        } else {
            ++i;
            continue;
        }

        if (i + extra >= input.size()) {
            break;
        }
        bool valid = true;
        for (std::size_t j = 1; j <= extra; ++j) {
            const auto cont = static_cast<unsigned char>(input[i + j]);
            if ((cont & 0xC0u) != 0x80u) {
                valid = false;
                break;
            }
            cp = (cp << 6u) | (cont & 0x3Fu);
        }
        if (valid) {
            out.push_back(cp);
        }
        i += extra + 1;
    }
    return out;
}

inline std::string utf32ToUtf8(std::u32string_view input) {
    std::string out;
    out.reserve(input.size());
    for (char32_t cp : input) {
        const auto code = static_cast<std::uint32_t>(cp);
        if (code <= 0x7Fu) {
            out.push_back(static_cast<char>(code));
        } else if (code <= 0x7FFu) {
            out.push_back(static_cast<char>(0xC0u | (code >> 6u)));
            out.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
        } else if (code <= 0xFFFFu) {
            out.push_back(static_cast<char>(0xE0u | (code >> 12u)));
            out.push_back(static_cast<char>(0x80u | ((code >> 6u) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
        } else if (code <= 0x10FFFFu) {
            out.push_back(static_cast<char>(0xF0u | (code >> 18u)));
            out.push_back(static_cast<char>(0x80u | ((code >> 12u) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | ((code >> 6u) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (code & 0x3Fu)));
        }
    }
    return out;
}

} // namespace vietinput
