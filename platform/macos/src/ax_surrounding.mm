#include "ax_surrounding.hpp"

#import <ApplicationServices/ApplicationServices.h>
#import <Foundation/Foundation.h>

#include <algorithm>

namespace vietinput::macos {

namespace {

template <typename T>
struct ScopedCF {
    T ref = nullptr;
    ScopedCF() = default;
    explicit ScopedCF(T r) : ref(r) {}
    ~ScopedCF() {
        if (ref != nullptr) {
            CFRelease(ref);
        }
    }
    ScopedCF(const ScopedCF&) = delete;
    ScopedCF& operator=(const ScopedCF&) = delete;
    ScopedCF(ScopedCF&& other) noexcept : ref(other.ref) { other.ref = nullptr; }
    ScopedCF& operator=(ScopedCF&& other) noexcept {
        if (this != &other) {
            if (ref != nullptr) {
                CFRelease(ref);
            }
            ref = other.ref;
            other.ref = nullptr;
        }
        return *this;
    }
    T get() const { return ref; }
};

struct FocusedSelection {
    ScopedCF<CFTypeRef> focusedOwner;
    AXUIElementRef focused = nullptr;
    CFRange range{};
};

std::optional<FocusedSelection> copyFocusedSelection(float timeoutSeconds) {
    if (!AXIsProcessTrusted()) {
        return std::nullopt;
    }

    ScopedCF<AXUIElementRef> systemWide(AXUIElementCreateSystemWide());
    if (systemWide.get() == nullptr) {
        return std::nullopt;
    }

    CFTypeRef focusedRaw = nullptr;
    if (AXUIElementCopyAttributeValue(systemWide.get(),
                                      kAXFocusedUIElementAttribute,
                                      &focusedRaw) != kAXErrorSuccess ||
        focusedRaw == nullptr) {
        return std::nullopt;
    }
    ScopedCF<CFTypeRef> focusedGuard(focusedRaw);
    if (CFGetTypeID(focusedRaw) != AXUIElementGetTypeID()) {
        return std::nullopt;
    }
    auto focused = static_cast<AXUIElementRef>(focusedRaw);
    AXUIElementSetMessagingTimeout(focused, timeoutSeconds);

    CFTypeRef rangeRaw = nullptr;
    if (AXUIElementCopyAttributeValue(focused,
                                      kAXSelectedTextRangeAttribute,
                                      &rangeRaw) != kAXErrorSuccess ||
        rangeRaw == nullptr) {
        return std::nullopt;
    }
    ScopedCF<CFTypeRef> rangeGuard(rangeRaw);
    if (CFGetTypeID(rangeRaw) != AXValueGetTypeID()) {
        return std::nullopt;
    }

    auto axRangeVal = static_cast<AXValueRef>(rangeRaw);
    if (AXValueGetType(axRangeVal) != kAXValueTypeCFRange) {
        return std::nullopt;
    }

    CFRange selRange{};
    if (!AXValueGetValue(axRangeVal, kAXValueTypeCFRange, &selRange)) {
        return std::nullopt;
    }

    FocusedSelection out;
    out.focusedOwner = std::move(focusedGuard);
    out.focused = focused;
    out.range = selRange;
    return out;
}

std::u32string nsStringToUtf32Nfc(NSString* str) {
    NSString* nfc = [str precomposedStringWithCanonicalMapping];
    const NSUInteger len = [nfc length];
    std::u32string out;
    out.reserve(len);

    for (NSUInteger i = 0; i < len; ++i) {
        const unichar c1 = [nfc characterAtIndex:i];
        if (c1 >= 0xD800 && c1 <= 0xDBFF && (i + 1) < len) {
            const unichar c2 = [nfc characterAtIndex:i + 1];
            if (c2 >= 0xDC00 && c2 <= 0xDFFF) {
                const char32_t high = static_cast<char32_t>(c1 - 0xD800);
                const char32_t low = static_cast<char32_t>(c2 - 0xDC00);
                out.push_back(0x10000u + ((high << 10u) | low));
                ++i;
                continue;
            }
        }
        out.push_back(static_cast<char32_t>(c1));
    }
    return out;
}

} // namespace

std::optional<std::u32string> readTextBeforeCursorMacOS(std::size_t maxChars) {
    if (maxChars == 0) {
        return std::nullopt;
    }

    auto sel = copyFocusedSelection(0.03f);
    if (!sel.has_value()) {
        return std::nullopt;
    }
    const CFRange selRange = sel->range;
    if (selRange.length != 0 || selRange.location <= 0) {
        return std::nullopt;
    }

    const CFIndex queryLen = std::min<CFIndex>(selRange.location, static_cast<CFIndex>(maxChars));
    const CFRange queryRange = CFRangeMake(selRange.location - queryLen, queryLen);

    // Primary O(1) path: kAXStringForRangeParameterizedAttribute
    ScopedCF<AXValueRef> queryAxRange(AXValueCreate(kAXValueTypeCFRange, &queryRange));
    if (queryAxRange.get() != nullptr) {
        CFTypeRef strRaw = nullptr;
        if (AXUIElementCopyParameterizedAttributeValue(
                sel->focused,
                kAXStringForRangeParameterizedAttribute,
                queryAxRange.get(),
                &strRaw) == kAXErrorSuccess &&
            strRaw != nullptr) {
            ScopedCF<CFTypeRef> strGuard(strRaw);
            if (CFGetTypeID(strRaw) == CFStringGetTypeID()) {
                @autoreleasepool {
                    NSString* nsStr = (__bridge NSString*)static_cast<CFStringRef>(strRaw);
                    return nsStringToUtf32Nfc(nsStr);
                }
            }
        }
    }

    // Fallback path for single-line fields (NSTextField, Spotlight) that lack parameterized ranges:
    CFTypeRef charCountRaw = nullptr;
    if (AXUIElementCopyAttributeValue(sel->focused,
                                      kAXNumberOfCharactersAttribute,
                                      &charCountRaw) == kAXErrorSuccess &&
        charCountRaw != nullptr) {
        ScopedCF<CFTypeRef> countGuard(charCountRaw);
        if (CFGetTypeID(charCountRaw) == CFNumberGetTypeID()) {
            CFIndex totalChars = 0;
            if (CFNumberGetValue(static_cast<CFNumberRef>(charCountRaw),
                                 kCFNumberCFIndexType,
                                 &totalChars) &&
                totalChars > 4096) {
                return std::nullopt;
            }
        }
    }

    CFTypeRef valueRaw = nullptr;
    if (AXUIElementCopyAttributeValue(sel->focused,
                                      kAXValueAttribute,
                                      &valueRaw) != kAXErrorSuccess ||
        valueRaw == nullptr) {
        return std::nullopt;
    }
    ScopedCF<CFTypeRef> valueGuard(valueRaw);
    if (CFGetTypeID(valueRaw) != CFStringGetTypeID()) {
        return std::nullopt;
    }

    auto fullStr = static_cast<CFStringRef>(valueRaw);
    const CFIndex fullLen = CFStringGetLength(fullStr);
    if (selRange.location > fullLen || fullLen > 4096) {
        return std::nullopt;
    }

    ScopedCF<CFStringRef> subStr(CFStringCreateWithSubstring(kCFAllocatorDefault, fullStr, queryRange));
    if (subStr.get() == nullptr) {
        return std::nullopt;
    }

    @autoreleasepool {
        NSString* nsStr = (__bridge NSString*)subStr.get();
        return nsStringToUtf32Nfc(nsStr);
    }
}

} // namespace vietinput::macos
