#pragma once

#include <ApplicationServices/ApplicationServices.h>

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

#include "key_router.hpp"

namespace vietinput::macos {

inline constexpr std::int64_t kSyntheticEventMagic = 0x4F53564E4B4559LL; // "OSVNKEY"

class EventTapManager {
public:
    explicit EventTapManager(EngineConfig config = {}, Hotkey toggleHotkey = {});
    ~EventTapManager();

    EventTapManager(const EventTapManager&) = delete;
    EventTapManager& operator=(const EventTapManager&) = delete;

    bool start();
    void stop();
    bool isRunning() const;

    bool isEnabled() const;
    void setEnabled(bool enabled);

    EngineConfig config() const;
    void setConfig(const EngineConfig& config);

    Hotkey toggleHotkey() const;
    void setToggleHotkey(const Hotkey& hotkey);

    void onAppSwitched();
    void reset();
    void setSlowAppHint(bool isSlowApp);
    void setBrowserAutocompleteHint(bool isBrowserOrSpotlight);

    std::function<void(bool)> onEnabledChanged;

private:
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    MacKeyRouter router_;

    CFMachPortRef tap_ = nullptr;
    CFRunLoopSourceRef runLoopSource_ = nullptr;
    CGEventSourceRef eventSource_ = nullptr;
    CFRunLoopRef tapRunLoop_ = nullptr;
    std::thread tapThread_;
    bool threadExited_ = false;

    std::atomic<bool> running_{false};
    std::atomic<bool> slowAppHint_{false};
    std::atomic<bool> browserAutocompleteHint_{false};

    static CGEventRef tapCallback(CGEventTapProxy proxy,
                                  CGEventType type,
                                  CGEventRef event,
                                  void* userInfo);

    CGEventRef handleEvent(CGEventTapProxy proxy, CGEventType type, CGEventRef event);
    void injectEdit(CGEventTapProxy proxy,
                    std::size_t deleteBack,
                    const std::u32string& insertText);
};

} // namespace vietinput::macos
