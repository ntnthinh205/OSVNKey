#include "event_tap.hpp"

#include <dispatch/dispatch.h>
#include <unistd.h>

#include <utility>

#include "ax_surrounding.hpp"

namespace vietinput::macos {

namespace {

char32_t decodeUnicodeChar(CGEventRef event) {
    UniChar utf16[4] = {};
    UniCharCount len = 0;
    CGEventKeyboardGetUnicodeString(event, 4, &len, utf16);
    if (len == 1) {
        return static_cast<char32_t>(utf16[0]);
    }
    if (len == 2 && utf16[0] >= 0xD800 && utf16[0] <= 0xDBFF &&
        utf16[1] >= 0xDC00 && utf16[1] <= 0xDFFF) {
        const char32_t high = static_cast<char32_t>(utf16[0] - 0xD800);
        const char32_t low = static_cast<char32_t>(utf16[1] - 0xDC00);
        return 0x10000u + ((high << 10u) | low);
    }
    return 0;
}

void encodeUtf16(char32_t cp, UniChar out[2], UniCharCount& outLen) {
    if (cp <= 0xFFFFu) {
        out[0] = static_cast<UniChar>(cp);
        outLen = 1;
        return;
    }
    const char32_t v = cp - 0x10000u;
    out[0] = static_cast<UniChar>(0xD800u + (v >> 10u));
    out[1] = static_cast<UniChar>(0xDC00u + (v & 0x3FFu));
    outLen = 2;
}

void postSyntheticKey(CGEventTapProxy proxy,
                      CGEventSourceRef source,
                      CGKeyCode keyCode,
                      bool keyDown,
                      const UniChar* utf16,
                      UniCharCount utf16Len) {
    CGEventRef ev = CGEventCreateKeyboardEvent(source, keyCode, keyDown);
    if (!ev) {
        return;
    }
    CGEventSetFlags(ev, 0);
    CGEventSetIntegerValueField(ev, kCGEventSourceUserData, kSyntheticEventMagic);
    if (utf16 != nullptr && utf16Len > 0) {
        CGEventKeyboardSetUnicodeString(ev, utf16Len, utf16);
    }
    CGEventTapPostEvent(proxy, ev);
    CFRelease(ev);
}

} // namespace

EventTapManager::EventTapManager(EngineConfig config, Hotkey toggleHotkey)
    : router_(config, std::move(toggleHotkey)) {
    router_.setSurroundingTextProvider([]() { return readTextBeforeCursorMacOS(16); });
}

EventTapManager::~EventTapManager() {
    stop();
}

bool EventTapManager::start() {
    std::unique_lock<std::mutex> lock(mutex_);
    if (running_.load()) {
        return true;
    }

    const CGEventMask mask = CGEventMaskBit(kCGEventKeyDown) |
                             CGEventMaskBit(kCGEventLeftMouseDown) |
                             CGEventMaskBit(kCGEventRightMouseDown) |
                             CGEventMaskBit(kCGEventOtherMouseDown);

    tap_ = CGEventTapCreate(kCGHIDEventTap,
                            kCGHeadInsertEventTap,
                            kCGEventTapOptionDefault,
                            mask,
                            &EventTapManager::tapCallback,
                            this);
    if (tap_ == nullptr) {
        return false;
    }

    runLoopSource_ = CFMachPortCreateRunLoopSource(kCFAllocatorDefault, tap_, 0);
    if (runLoopSource_ == nullptr) {
        CFRelease(tap_);
        tap_ = nullptr;
        return false;
    }

    eventSource_ = CGEventSourceCreate(kCGEventSourceStatePrivate);
    if (eventSource_ != nullptr) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        CGEventSourceSetLocalEventsSuppressionInterval(eventSource_, 0.0);
#pragma clang diagnostic pop
    }

    tapRunLoop_ = nullptr;
    threadExited_ = false;
    running_.store(true);

    tapThread_ = std::thread([this]() {
        CFRunLoopRef rl = CFRunLoopGetCurrent();
        CFRunLoopAddSource(rl, runLoopSource_, kCFRunLoopCommonModes);
        CGEventTapEnable(tap_, true);
        {
            std::lock_guard<std::mutex> lk(mutex_);
            tapRunLoop_ = rl;
        }
        cv_.notify_all();

        CFRunLoopRun();

        {
            std::lock_guard<std::mutex> lk(mutex_);
            CFRunLoopRemoveSource(rl, runLoopSource_, kCFRunLoopCommonModes);
            tapRunLoop_ = nullptr;
            threadExited_ = true;
        }
        cv_.notify_all();
    });

    cv_.wait(lock, [this]() { return tapRunLoop_ != nullptr || threadExited_; });
    return true;
}

void EventTapManager::stop() {
    CFRunLoopRef rlToStop = nullptr;
    std::thread threadToJoin;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!running_.load() && tap_ == nullptr && !tapThread_.joinable()) {
            return;
        }
        running_.store(false);
        if (tap_ != nullptr) {
            CGEventTapEnable(tap_, false);
        }
        rlToStop = tapRunLoop_;
        threadToJoin = std::move(tapThread_);
    }

    if (rlToStop != nullptr) {
        CFRunLoopStop(rlToStop);
    }
    if (threadToJoin.joinable()) {
        threadToJoin.join();
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (runLoopSource_ != nullptr) {
        CFRelease(runLoopSource_);
        runLoopSource_ = nullptr;
    }
    if (tap_ != nullptr) {
        CFRelease(tap_);
        tap_ = nullptr;
    }
    if (eventSource_ != nullptr) {
        CFRelease(eventSource_);
        eventSource_ = nullptr;
    }
    router_.reset();
}

bool EventTapManager::isRunning() const {
    return running_.load();
}

bool EventTapManager::isEnabled() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return router_.isEnabled();
}

void EventTapManager::setEnabled(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    router_.setEnabled(enabled);
}

EngineConfig EventTapManager::config() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return router_.config();
}

void EventTapManager::setConfig(const EngineConfig& config) {
    std::lock_guard<std::mutex> lock(mutex_);
    router_.setConfig(config);
}

Hotkey EventTapManager::toggleHotkey() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return router_.toggleHotkey();
}

void EventTapManager::setToggleHotkey(const Hotkey& hotkey) {
    std::lock_guard<std::mutex> lock(mutex_);
    router_.setToggleHotkey(hotkey);
}

void EventTapManager::onAppSwitched() {
    std::lock_guard<std::mutex> lock(mutex_);
    router_.onAppSwitched();
}

void EventTapManager::reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    router_.reset();
}

void EventTapManager::setSlowAppHint(bool isSlowApp) {
    slowAppHint_.store(isSlowApp);
}

void EventTapManager::setBrowserAutocompleteHint(bool isBrowserOrSpotlight) {
    browserAutocompleteHint_.store(isBrowserOrSpotlight);
}

CGEventRef EventTapManager::tapCallback(CGEventTapProxy proxy,
                                        CGEventType type,
                                        CGEventRef event,
                                        void* userInfo) {
    auto* self = static_cast<EventTapManager*>(userInfo);
    if (self == nullptr) {
        return event;
    }
    return self->handleEvent(proxy, type, event);
}

CGEventRef EventTapManager::handleEvent(CGEventTapProxy proxy,
                                        CGEventType type,
                                        CGEventRef event) {
    if (type == kCGEventTapDisabledByTimeout || type == kCGEventTapDisabledByUserInput) {
        std::lock_guard<std::mutex> lock(mutex_);
        router_.reset();
        if (tap_ != nullptr && running_.load()) {
            CGEventTapEnable(tap_, true);
        }
        return event;
    }

    if (event == nullptr) {
        return event;
    }

    if (CGEventGetIntegerValueField(event, kCGEventSourceUserData) == kSyntheticEventMagic) {
        return event;
    }

    if (type == kCGEventLeftMouseDown ||
        type == kCGEventRightMouseDown ||
        type == kCGEventOtherMouseDown) {
        std::lock_guard<std::mutex> lock(mutex_);
        router_.onMouseClick();
        return event;
    }

    if (type != kCGEventKeyDown) {
        return event;
    }

    const CGEventFlags flags = CGEventGetFlags(event);
    const MacKeyEvent macEv{
        .keyCode = static_cast<std::uint16_t>(
            CGEventGetIntegerValueField(event, kCGKeyboardEventKeycode)),
        .unicodeChar = decodeUnicodeChar(event),
        .hasCommand = (flags & kCGEventFlagMaskCommand) != 0,
        .hasControl = (flags & kCGEventFlagMaskControl) != 0,
        .hasOption = (flags & kCGEventFlagMaskAlternate) != 0,
        .hasShift = (flags & kCGEventFlagMaskShift) != 0,
        .isAutorepeat = (CGEventGetIntegerValueField(event, kCGKeyboardEventAutorepeat) != 0),
    };

    MacKeyDecision decision;
    bool newEnabledState = false;
    std::function<void(bool)> enabledCallback;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        decision = router_.handleKeyDown(macEv);
        if (decision.kind == DecisionKind::ToggleEnabled) {
            newEnabledState = router_.isEnabled();
            enabledCallback = onEnabledChanged;
        }
    }

    switch (decision.kind) {
        case DecisionKind::ToggleEnabled:
            if (enabledCallback) {
                dispatch_async(dispatch_get_main_queue(), ^{
                    enabledCallback(newEnabledState);
                });
            }
            return nullptr;
        case DecisionKind::Passthrough:
            return event;
        case DecisionKind::Inject:
            injectEdit(proxy, decision.deleteBack, decision.insertText);
            return nullptr;
    }

    return event;
}

void EventTapManager::injectEdit(CGEventTapProxy proxy,
                                 std::size_t deleteBack,
                                 const std::u32string& insertText) {
    if (deleteBack == 0 && insertText.empty()) {
        return;
    }

    const bool slow = slowAppHint_.load();
    const bool browserAutocomplete = browserAutocompleteHint_.load();
    std::size_t totalDeleteBack = deleteBack;

    const useconds_t bsDelayUs = slow ? 1500 : 800;
    const useconds_t gapDelayUs = slow ? 3000 : 1500;
    const useconds_t charDelayUs = slow ? 1200 : 800;

    if (totalDeleteBack > 0 && browserAutocomplete) {
        // Send U+202F (narrow no-break space) before Backspace to dismiss Chrome/Safari/Spotlight
        // inline URL/search autocomplete selection without relying on AX APIs.
        UniChar dismissChar = 0x202Fu;
        postSyntheticKey(proxy, eventSource_, keycode::kSyntheticUnicode, true, &dismissChar, 1);
        postSyntheticKey(proxy, eventSource_, keycode::kSyntheticUnicode, false, nullptr, 0);
        usleep(charDelayUs);
        ++totalDeleteBack;
    }

    for (std::size_t i = 0; i < totalDeleteBack; ++i) {
        postSyntheticKey(proxy, eventSource_, keycode::kDelete, true, nullptr, 0);
        postSyntheticKey(proxy, eventSource_, keycode::kDelete, false, nullptr, 0);
        usleep(bsDelayUs);
    }

    if (totalDeleteBack > 0 && !insertText.empty()) {
        usleep(gapDelayUs);
    }

    for (char32_t cp : insertText) {
        UniChar utf16[2] = {};
        UniCharCount utf16Len = 0;
        encodeUtf16(cp, utf16, utf16Len);
        postSyntheticKey(proxy, eventSource_, keycode::kSyntheticUnicode, true, utf16, utf16Len);
        postSyntheticKey(proxy, eventSource_, keycode::kSyntheticUnicode, false, nullptr, 0);
        usleep(charDelayUs);
    }
}

} // namespace vietinput::macos
