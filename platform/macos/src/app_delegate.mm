#import "app_delegate.h"

#import <ApplicationServices/ApplicationServices.h>

#include <filesystem>
#include <memory>
#include <system_error>

#include "event_tap.hpp"
#include "vietinput/config_file.hpp"

namespace {

bool isBrowserOrSpotlightBundle(NSString* bundleId) {
    if (bundleId == nil) {
        return false;
    }
    static NSSet<NSString*>* browserBundles = [NSSet setWithArray:@[
        @"com.apple.Spotlight",
        @"com.apple.Safari",
        @"com.google.Chrome",
        @"com.google.Chrome.canary",
        @"com.brave.Browser",
        @"com.microsoft.edgemac",
        @"company.thebrowser.Browser",
        @"org.chromium.Chromium",
        @"org.mozilla.firefox",
        @"com.vivaldi.Vivaldi",
        @"com.operasoftware.Opera",
    ]];
    return [browserBundles containsObject:bundleId];
}

bool isSlowBundleIdentifier(NSString* bundleId) {
    if (bundleId == nil) {
        return false;
    }
    if (isBrowserOrSpotlightBundle(bundleId)) {
        return true;
    }
    static NSSet<NSString*>* slowBundles = [NSSet setWithArray:@[
        @"com.microsoft.VSCode",
        @"com.google.antigravity",
        @"com.tinyspeck.slackmacgap",
        @"com.hnc.Discord",
        @"notion.id",
        @"ru.keepcoder.Telegram",
    ]];
    if ([slowBundles containsObject:bundleId]) {
        return true;
    }
    return [bundleId hasPrefix:@"com.electron."] ||
           [bundleId hasPrefix:@"com.todesktop."] ||
           [bundleId hasPrefix:@"com.jetbrains."];
}

bool engineConfigEquals(const vietinput::EngineConfig& a, const vietinput::EngineConfig& b) {
    return a.inputMethod == b.inputMethod &&
           a.autoRestoreEnglish == b.autoRestoreEnglish &&
           a.enablePostSpaceEdit == b.enablePostSpaceEdit;
}

NSString* formatMacHotkeyLabel(const vietinput::Hotkey& hk) {
    if (hk.isDisabled()) {
        return @"";
    }
    NSMutableString* out = [NSMutableString string];
    if (hk.ctrl) {
        [out appendString:@"⌃"];
    }
    if (hk.alt) {
        [out appendString:@"⌥"];
    }
    if (hk.meta) {
        [out appendString:@"⌘"];
    }
    if (hk.shift) {
        [out appendString:@"⇧"];
    }
    if (hk.key == "space") {
        [out appendString:@"Space"];
    } else if (hk.key == "return") {
        [out appendString:@"Return"];
    } else if (hk.key == "tab") {
        [out appendString:@"Tab"];
    } else if (hk.key == "escape") {
        [out appendString:@"Esc"];
    } else if (hk.key == "backspace") {
        [out appendString:@"⌫"];
    } else {
        NSString* keyStr = [NSString stringWithUTF8String:hk.key.c_str()];
        if (keyStr != nil) {
            [out appendString:[keyStr uppercaseString]];
        }
    }
    return out;
}

void syncLaunchAtLoginMacOS(bool enabled) {
    NSString* bundleId = [[NSBundle mainBundle] bundleIdentifier];
    if (bundleId == nil || [bundleId length] == 0) {
        bundleId = @"org.osvnkey.OSVNKey";
    }

    NSString* agentsDir = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/LaunchAgents"];
    NSString* plistPath =
        [agentsDir stringByAppendingPathComponent:[NSString stringWithFormat:@"%@.plist", bundleId]];
    NSFileManager* fm = [NSFileManager defaultManager];

    if (!enabled) {
        if ([fm fileExistsAtPath:plistPath]) {
            [fm removeItemAtPath:plistPath error:nil];
        }
        return;
    }

    NSString* execPath = [[NSBundle mainBundle] executablePath];
    if (execPath == nil || [execPath length] == 0) {
        return;
    }

    NSDictionary* desired = @{
        @"Label" : bundleId,
        @"ProgramArguments" : @[ execPath ],
        @"RunAtLoad" : @YES,
        @"KeepAlive" : @NO,
        @"ProcessType" : @"Interactive",
    };

    NSDictionary* existing = [NSDictionary dictionaryWithContentsOfFile:plistPath];
    if (existing != nil && [existing isEqualToDictionary:desired]) {
        return;
    }

    [fm createDirectoryAtPath:agentsDir withIntermediateDirectories:YES attributes:nil error:nil];
    NSData* data =
        [NSPropertyListSerialization dataWithPropertyList:desired
                                                   format:NSPropertyListXMLFormat_v1_0
                                                  options:0
                                                    error:nil];
    if (data != nil) {
        [data writeToFile:plistPath atomically:YES];
    }
}

} // namespace

@interface AppDelegate ()
@property(nonatomic, strong) NSStatusItem* statusItem;
@property(nonatomic, strong) NSMenuItem* statusInfoItem;
@property(nonatomic, strong) NSMenuItem* enabledItem;
@property(nonatomic, strong) NSMenuItem* configSummaryItem;
@property(nonatomic, strong) NSMenuItem* accessibilityItem;
@property(nonatomic, strong) NSTimer* permissionTimer;
@property(nonatomic, strong) NSTimer* configTimer;
@property(nonatomic, strong) id workspaceObserver;
@end

@implementation AppDelegate {
    std::unique_ptr<vietinput::macos::EventTapManager> tapManager_;
    std::filesystem::path configPath_;
    std::filesystem::file_time_type lastConfigMtime_;
    bool hasLastMtime_;
    bool launchAtLogin_;
}

- (void)applicationDidFinishLaunching:(NSNotification*)notification {
    (void)notification;

    configPath_ = vietinput::defaultConfigPath();
    const vietinput::ConfigLoadResult loaded = vietinput::loadConfigFile(configPath_, true);
    [self updateLastMtime];
    launchAtLogin_ = loaded.settings.launchAtLogin;
    syncLaunchAtLoginMacOS(launchAtLogin_);

    tapManager_ = std::make_unique<vietinput::macos::EventTapManager>(
        loaded.settings.engine, loaded.settings.toggleHotkey);
    tapManager_->setEnabled(loaded.settings.enabled);

    __weak AppDelegate* weakSelf = self;
    tapManager_->onEnabledChanged = [weakSelf](bool enabled) {
        AppDelegate* strongSelf = weakSelf;
        if (!strongSelf) {
            return;
        }
        [strongSelf saveCurrentSettingsToFile];
        (void)enabled;
        [strongSelf refreshMenuState];
    };

    [self setupMenuBar];
    [self setupWorkspaceObserver];
    [self updateFrontmostAppHint];
    [self startEventTapOrRequestPermission];
    [self startConfigWatchTimer];
    [self refreshMenuState];
}

- (void)applicationWillTerminate:(NSNotification*)notification {
    (void)notification;
    if (self.permissionTimer != nil) {
        [self.permissionTimer invalidate];
        self.permissionTimer = nil;
    }
    if (self.configTimer != nil) {
        [self.configTimer invalidate];
        self.configTimer = nil;
    }
    if (self.workspaceObserver != nil) {
        [[[NSWorkspace sharedWorkspace] notificationCenter] removeObserver:self.workspaceObserver];
        self.workspaceObserver = nil;
    }
    if (tapManager_) {
        tapManager_->stop();
    }
}

- (void)updateLastMtime {
    std::error_code ec;
    const auto mtime = std::filesystem::last_write_time(configPath_, ec);
    if (!ec) {
        lastConfigMtime_ = mtime;
        hasLastMtime_ = true;
    } else {
        hasLastMtime_ = false;
    }
}

- (void)saveCurrentSettingsToFile {
    if (!tapManager_) {
        return;
    }
    vietinput::AppSettings settings{
        .engine = tapManager_->config(),
        .enabled = tapManager_->isEnabled(),
        .toggleHotkey = tapManager_->toggleHotkey(),
        .launchAtLogin = launchAtLogin_,
    };
    vietinput::saveConfigFile(configPath_, settings);
    [self updateLastMtime];
}

- (void)applyLoadedSettings:(const vietinput::AppSettings&)settings {
    if (!tapManager_) {
        return;
    }
    const vietinput::EngineConfig currentCfg = tapManager_->config();
    const bool currentEnabled = tapManager_->isEnabled();

    if (!engineConfigEquals(currentCfg, settings.engine)) {
        tapManager_->setConfig(settings.engine);
        tapManager_->reset();
    }
    if (tapManager_->toggleHotkey() != settings.toggleHotkey) {
        tapManager_->setToggleHotkey(settings.toggleHotkey);
    }
    if (currentEnabled != settings.enabled) {
        tapManager_->setEnabled(settings.enabled);
    }
    if (launchAtLogin_ != settings.launchAtLogin) {
        launchAtLogin_ = settings.launchAtLogin;
        syncLaunchAtLoginMacOS(launchAtLogin_);
    }
}

- (void)reloadConfigFromDisk {
    const vietinput::ConfigLoadResult loaded = vietinput::loadConfigFile(configPath_, true);
    [self applyLoadedSettings:loaded.settings];
    [self updateLastMtime];
    [self refreshMenuState];
}

- (void)startConfigWatchTimer {
    __weak AppDelegate* weakSelf = self;
    self.configTimer =
        [NSTimer scheduledTimerWithTimeInterval:2.0
                                         repeats:YES
                                           block:^(NSTimer* timer) {
                                               (void)timer;
                                               AppDelegate* strongSelf = weakSelf;
                                               if (!strongSelf) {
                                                   return;
                                               }
                                               std::error_code ec;
                                               const auto mtime = std::filesystem::last_write_time(
                                                   strongSelf->configPath_, ec);
                                               if (ec) {
                                                   return;
                                               }
                                               if (!strongSelf->hasLastMtime_ ||
                                                   mtime != strongSelf->lastConfigMtime_) {
                                                   [strongSelf reloadConfigFromDisk];
                                               }
                                           }];
}

- (void)setupMenuBar {
    self.statusItem = [[NSStatusBar systemStatusBar] statusItemWithLength:NSVariableStatusItemLength];
    NSMenu* menu = [[NSMenu alloc] initWithTitle:@"OSVNKey"];

    self.statusInfoItem = [[NSMenuItem alloc] initWithTitle:@"OSVNKey" action:nil keyEquivalent:@""];
    self.statusInfoItem.enabled = NO;
    [menu addItem:self.statusInfoItem];

    self.configSummaryItem = [[NSMenuItem alloc] initWithTitle:@"" action:nil keyEquivalent:@""];
    self.configSummaryItem.enabled = NO;
    [menu addItem:self.configSummaryItem];

    self.enabledItem = [[NSMenuItem alloc] initWithTitle:@"Bật Tiếng Việt (⌃⌥Space)"
                                                  action:@selector(toggleVietnamese:)
                                           keyEquivalent:@""];
    self.enabledItem.target = self;
    [menu addItem:self.enabledItem];

    [menu addItem:[NSMenuItem separatorItem]];

    NSMenuItem* openConfigItem = [[NSMenuItem alloc] initWithTitle:@"Mở config.ini"
                                                            action:@selector(openConfigFile:)
                                                     keyEquivalent:@""];
    openConfigItem.target = self;
    [menu addItem:openConfigItem];

    NSMenuItem* reloadConfigItem = [[NSMenuItem alloc] initWithTitle:@"Tải lại config.ini"
                                                              action:@selector(reloadConfigAction:)
                                                       keyEquivalent:@""];
    reloadConfigItem.target = self;
    [menu addItem:reloadConfigItem];

    [menu addItem:[NSMenuItem separatorItem]];

    self.accessibilityItem = [[NSMenuItem alloc] initWithTitle:@"Mở cài đặt Accessibility..."
                                                        action:@selector(openAccessibilitySettings:)
                                                 keyEquivalent:@""];
    self.accessibilityItem.target = self;
    [menu addItem:self.accessibilityItem];

    NSMenuItem* quitItem = [[NSMenuItem alloc] initWithTitle:@"Thoát OSVNKey"
                                                      action:@selector(terminate:)
                                               keyEquivalent:@"q"];
    [menu addItem:quitItem];

    self.statusItem.menu = menu;
}

- (void)setupWorkspaceObserver {
    __weak AppDelegate* weakSelf = self;
    NSNotificationCenter* center = [[NSWorkspace sharedWorkspace] notificationCenter];
    self.workspaceObserver =
        [center addObserverForName:NSWorkspaceDidActivateApplicationNotification
                            object:nil
                             queue:[NSOperationQueue mainQueue]
                        usingBlock:^(NSNotification* note) {
                            (void)note;
                            AppDelegate* strongSelf = weakSelf;
                            if (!strongSelf || !strongSelf->tapManager_) {
                                return;
                            }
                            strongSelf->tapManager_->onAppSwitched();
                            [strongSelf updateFrontmostAppHint];
                        }];
}

- (void)updateFrontmostAppHint {
    if (!tapManager_) {
        return;
    }
    NSRunningApplication* app = [[NSWorkspace sharedWorkspace] frontmostApplication];
    NSString* bundleId = app.bundleIdentifier;
    tapManager_->setSlowAppHint(isSlowBundleIdentifier(bundleId));
    tapManager_->setBrowserAutocompleteHint(isBrowserOrSpotlightBundle(bundleId));
}

- (void)startEventTapOrRequestPermission {
    if (AXIsProcessTrusted()) {
        tapManager_->start();
        return;
    }

    NSDictionary* opts = @{(__bridge NSString*)kAXTrustedCheckOptionPrompt : @YES};
    AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)opts);

    __weak AppDelegate* weakSelf = self;
    self.permissionTimer =
        [NSTimer scheduledTimerWithTimeInterval:1.5
                                         repeats:YES
                                           block:^(NSTimer* timer) {
                                               AppDelegate* strongSelf = weakSelf;
                                               if (!strongSelf || !strongSelf->tapManager_) {
                                                   [timer invalidate];
                                                   return;
                                               }
                                               if (AXIsProcessTrusted()) {
                                                   strongSelf->tapManager_->start();
                                                   [timer invalidate];
                                                   strongSelf.permissionTimer = nil;
                                                   [strongSelf refreshMenuState];
                                               }
                                           }];
}

- (void)refreshMenuState {
    if (!tapManager_) {
        return;
    }

    const BOOL trusted = AXIsProcessTrusted() && tapManager_->isRunning();
    const bool enabled = tapManager_->isEnabled();
    const vietinput::EngineConfig cfg = tapManager_->config();

    if (!trusted) {
        self.statusItem.button.title = @"V!";
        self.statusInfoItem.title = @"Chờ cấp quyền Accessibility";
    } else {
        self.statusItem.button.title = enabled ? @"V" : @"E";
        self.statusInfoItem.title = enabled ? @"Đang bật Tiếng Việt" : @"Đang tạm tắt (English)";
    }

    NSString* methodStr = (cfg.inputMethod == vietinput::InputMethod::Vni) ? @"VNI" : @"Telex";
    self.configSummaryItem.title = [NSString stringWithFormat:@"Config: %@", methodStr];

    NSString* hkLabel = formatMacHotkeyLabel(tapManager_->toggleHotkey());
    self.enabledItem.title = ([hkLabel length] > 0)
                                 ? [NSString stringWithFormat:@"Bật Tiếng Việt (%@)", hkLabel]
                                 : @"Bật Tiếng Việt";

    self.enabledItem.state = enabled ? NSControlStateValueOn : NSControlStateValueOff;
    self.accessibilityItem.hidden = trusted;
}

- (void)toggleVietnamese:(id)sender {
    (void)sender;
    const bool next = !tapManager_->isEnabled();
    tapManager_->setEnabled(next);
    [self saveCurrentSettingsToFile];
    [self refreshMenuState];
}

- (void)openConfigFile:(id)sender {
    (void)sender;
    std::error_code ec;
    if (!std::filesystem::exists(configPath_, ec)) {
        [self saveCurrentSettingsToFile];
    }
    NSString* pathStr = [NSString stringWithUTF8String:configPath_.c_str()];
    if (pathStr != nil) {
        NSURL* fileUrl = [NSURL fileURLWithPath:pathStr];
        [[NSWorkspace sharedWorkspace] openURL:fileUrl];
    }
}

- (void)reloadConfigAction:(id)sender {
    (void)sender;
    [self reloadConfigFromDisk];
}

- (void)openAccessibilitySettings:(id)sender {
    (void)sender;
    NSURL* url = [NSURL URLWithString:
        @"x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"];
    if (url != nil) {
        [[NSWorkspace sharedWorkspace] openURL:url];
    }
}

@end
