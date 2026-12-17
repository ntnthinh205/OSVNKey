#pragma once

#include <cstddef>
#include <optional>
#include <string>

namespace vietinput::macos {

// Reads up to `maxChars` UTF-16 code units immediately before the text caret
// in the currently focused UI element using macOS Accessibility APIs.
// Returns std::nullopt if unsupported, text is selected (range.length > 0),
// caret is at index 0, or the query times out.
std::optional<std::u32string> readTextBeforeCursorMacOS(std::size_t maxChars = 16);

} // namespace vietinput::macos
