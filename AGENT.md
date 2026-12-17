# AGENT.md — OSVNKey

Hướng dẫn kiến trúc, quy ước phát triển và quy trình kiểm thử cho các AI agent và lập trình viên làm việc trên dự án **OSVNKey**.

---

## 1. Tổng quan dự án

**OSVNKey** là bộ gõ tiếng Việt mã nguồn mở đa nền tảng cho **macOS** và **Linux**, được thiết kế với mục tiêu cốt lõi là giải quyết triệt để hạn chế của các bộ gõ truyền thống: **khả năng sửa dấu và sửa vần ngay cả sau khi đã nhấn `Space` rồi nhấn `Backspace` quay lại từ trước đó** (Post-Space Word Re-editing).

### Nguyên tắc thiết kế cốt lõi
1. **Core thuần C++20, không phụ thuộc OS (`core/`)**: Toàn bộ logic xử lý tiếng Việt, phân tích âm tiết, quy tắc Telex/VNI, kiểm tra từ tiếng Anh và quản lý lịch sử từ (`HistoryStack`) nằm trong thư viện tĩnh `viet_core`. Không bao giờ `#include` header của macOS (Cocoa/CoreGraphics) hay Linux (Fcitx5/IBus/X11) vào `core/`.
2. **Post-Space Re-editing là tính năng hạng nhất**: Khi nhấn `Space` (hoặc ký tự ngắt từ), từ đã gõ không bị vứt bỏ mà được đẩy vào `HistoryStack`. Khi nhấn `Backspace` xóa ký tự ngắt từ, từ trước đó được gắn lại làm từ đang hoạt động để tiếp tục thêm/đổi/xóa dấu hoặc sửa vần.
3. **Differential Edit Actions**: Core không giả định frontend dùng preedit hay fake-backspace. Mọi thay đổi text đều mô tả rõ số ký tự cần xóa ngược (`deleteBack`) và chuỗi cần chèn (`insertText`) bằng common-prefix diff để giảm nhấp nháy và độ trễ.
4. **An toàn con trỏ (Strict Invalidation)**: Bất kỳ thao tác nào làm thay đổi vị trí con trỏ ngoài luồng gõ liên tục (phím mũi tên, `Enter`, `Tab`, `Esc`, phím tắt `Cmd/Ctrl/Alt`, click chuột, đổi focus/cửa sổ) **bắt buộc** phải gọi `invalidateHistory()` / `reset()` để không bao giờ xóa nhầm văn bản cũ.
5. **Test-first với Simulator không cần GUI**: Mọi quy tắc gõ và kịch bản `Space → Backspace → Sửa dấu` phải có unit test tự động trong `tests/` chạy qua `ctest` trước khi tích hợp vào frontend OS.

---

## 2. Cấu trúc thư mục

```text
OSVNKey/
├── .github/
│   ├── ISSUE_TEMPLATE/bug_report.yml
│   └── workflows/
│       ├── ci.yml                  # CI build & ctest cho macOS
│       └── release.yml             # Tạo DMG/ZIP khi push tag v*
├── .gitignore
├── AGENT.md                        # Tài liệu hướng dẫn này
├── CMakeLists.txt                  # Cấu hình build CMake (C++20)
├── CONTRIBUTING.md
├── LICENSE                         # Giấy phép MIT (ntnthinh205)
├── README.md
├── config.example.ini              # Mẫu file cấu hình (~/.config/osvnkey/config.ini)
├── core/
│   ├── include/vietinput/          # Public headers của thư viện viet_core
│   │   ├── config.hpp              # Cấu hình Telex/VNI, Hotkey, toggles
│   │   ├── config_file.hpp         # Đọc/ghi/tạo ~/.config/osvnkey/config.ini
│   │   ├── engine.hpp              # Giao diện chính vietinput::Engine & EditAction
│   │   ├── history.hpp             # HistoryStack cho Post-Space Re-editing
│   │   ├── processor.hpp           # Bộ xử lý Telex/VNI, âm vị & trích xuất từ
│   │   ├── syllable.hpp            # Mô hình âm tiết & Unicode NFC
│   │   └── utf.hpp                 # Chuyển đổi UTF-8 <-> UTF-32 dùng chung
│   └── src/                        # Implementation của viet_core
│       ├── config_file.cpp
│       ├── engine.cpp
│       ├── history.cpp
│       ├── processor.cpp
│       └── syllable.cpp
├── apps/
│   └── cli.cpp                     # Ứng dụng CLI mô phỏng gõ & replay (--eval, --config)
├── tests/
│   ├── config_test.cpp             # Unit test parser & round-trip config.ini
│   ├── engine_test.cpp             # Unit test vòng đời Engine & computeDiff
│   ├── syllable_test.cpp           # Unit test Unicode NFC & quy tắc đặt dấu
│   ├── telex_test.cpp              # Unit test Telex, VNI, undo & tiếng Anh
│   ├── post_space_test.cpp         # Bộ test golden cho Space -> Backspace -> Sửa dấu
│   └── macos_router_test.cpp       # Unit test MacKeyRouter cho CGEventTap frontend
└── platform/                       # Frontend riêng cho từng OS
    └── macos/                      # CGEventTap + Menu Bar App (OSVNKey.app)
        ├── CMakeLists.txt
        ├── Info.plist
        ├── README.md
        ├── scripts/
        │   ├── setup_cert.sh       # Tạo chứng chỉ ký cục bộ trong Keychain
        │   └── install.sh          # Build, ký, cài /Applications & LaunchAgent
        └── src/
            ├── ax_surrounding.hpp / .mm
            ├── key_router.hpp / .cpp
            ├── event_tap.hpp / .mm
            ├── app_delegate.h / .mm
            └── main.mm
```

---

## 3. Build & Test

Dự án sử dụng **CMake >= 3.20** và **C++20**.

```bash
# Configure
cmake -S . -B build

# Build tất cả target (viet_core, viet_cli, viet_core_test)
cmake --build build

# Chạy toàn bộ unit tests
ctest --test-dir build --output-on-failure
```

### Quy tắc xác minh trước khi hoàn thành tác vụ
- Luôn chạy `cmake --build build` và `ctest --test-dir build --output-on-failure` sau khi sửa code trong `core/`, `apps/` hoặc `tests/`.
- Không để lại warning compiler (khuyến khích bật `-Wall -Wextra -Wpedantic` khi mở rộng `CMakeLists.txt`).
- Mọi bug được phát hiện phải đi kèm ít nhất 1 test case tái hiện bug đó trong `tests/`.

---

## 4. Kiến trúc `viet_core` & Các bất biến (Invariants)

### Biểu diễn chuỗi nội bộ
- Sử dụng `std::u32string` (UTF-32) bên trong `viet_core` để mỗi code point tiếng Việt dựng sẵn (NFC) có độ dài đúng bằng `1` (ví dụ `U"tôi".size() == 3`). Điều này đảm bảo phép tính `deleteBack` và common-prefix diff luôn chính xác theo từng ký tự hiển thị.
- Chuyển đổi UTF-8 / UTF-16 chỉ thực hiện ở biên giới (platform adapter / CLI).
- Chuẩn hóa đầu ra luôn dùng **Unicode NFC** (dựng sẵn, không dùng NFD tổ hợp).

### Các bất biến của `Engine`
1. **Nhất quán trạng thái sau `commit()` và `reset()`**:
   - Sau `reset()`, cả trạng thái đang gõ (`rawInput_`, `preedit_`) lẫn trạng thái gắn kết đều phải rỗng.
   - Sau `commit()`, buffer đang gõ phải rỗng (`hasComposition() == false`, `preedit().empty() == true`), nhưng từ vừa commit được chuyển vào `HistoryStack` (trừ khi `reset()` / `invalidateHistory()` được gọi).
2. **Bảo toàn chữ hoa / thường (Case preservation)**:
   - Gõ `Tooi` → `Tôi`, `TOOI` → `TÔI`, `ToOi` → `TôI`. Khi thêm/đổi dấu sau `Space → Backspace`, trạng thái hoa/thường của từng vị trí phải được giữ nguyên.
3. **Tính idempotent & hoàn tác dấu (Undo)**:
   - Gõ lặp phím dấu phải hoàn tác dấu và giữ lại ký tự gốc (Telex: `ass` → `as`, `aaa` → `aa`, `ddd` → `dd`).
4. **Không làm hỏng từ tiếng Anh**:
   - Các chuỗi vi phạm quy tắc âm vị tiếng Việt (ví dụ `window`, `buffer`, `error`, `status`, `text`, `git`) phải tự động khôi phục về chuỗi phím gốc (`rawKeys`).
5. **Hành vi Post-Space Re-editing**:
   - `tooi` + `Space` + `Backspace` + `s` ⇒ `tối` (không phải `tôis`).
   - `toois` + `Space` + `Backspace` + `f` ⇒ `tồi`.
   - `toois` + `Space` + `Backspace` + `z` ⇒ `tôi`.
   - `tooi` + `Space` + `ArrowLeft` + `ArrowRight` + `Backspace` + `s` ⇒ **không** sửa dấu (vì `ArrowLeft` đã gọi `invalidateHistory()`).

---

## 5. Hướng dẫn theo nền tảng

### macOS (`platform/macos/`)
- **Cơ chế chính**: `CGEventTap` (kết hợp `CGEventKeyboardSetUnicodeString` + gửi `Backspace` theo diff-patch từ `viet_core`) để hoạt động ổn định trên Terminal, IDE, trình duyệt và Spotlight.
- **Sự kiện bắt buộc phải gọi `invalidateHistory()`**:
  - `kCGEventLeftMouseDown`, `kCGEventRightMouseDown`
  - Chuyển ứng dụng đang active (`NSWorkspaceDidActivateApplicationNotification`)
  - Mọi phím có modifier `Cmd`, `Ctrl`, hoặc phím điều hướng (`Arrows`, `Home`, `End`, `Return`, `Tab`, `Escape`).
- **Quyền hệ thống**: Ứng dụng cần hướng dẫn người dùng cấp quyền Accessibility (`AXIsProcessTrustedWithOptions`).

---

## 6. Quy ước code (Coding Conventions)

- **Ngôn ngữ**: C++20 cho `core/`, `tests/`, `apps/`. Objective-C++ cho `platform/macos/`.
- **Namespace**: Toàn bộ code trong `core/` nằm trong namespace `vietinput`.
- **Đặt tên**:
  - Class / Struct / Enum: `PascalCase` (vd: `Engine`, `EngineUpdate`, `SyllableState`).
  - Function / Method: `camelCase` hoặc `snake_case` nhất quán theo file (ưu tiên `camelCase` cho public API khớp với `hasComposition()` hiện có).
  - Member variable: `camelCase_` với dấu gạch dưới ở cuối (vd: `rawInput_`, `preedit_`).
- **Không dùng thư viện nặng cho `core/`**: Chỉ dùng thư viện chuẩn C++20 (STL) để `viet_core` biên dịch nhanh, dễ nhúng vào cả macOS app và Fcitx5 plugin.
- **Tài liệu & Commit**:
  - Giải thích rõ *tại sao* khi thêm ngoại lệ cho một ứng dụng cụ thể (app-specific quirks) hoặc quy tắc âm vị tiếng Việt đặc biệt (như `gi`, `qu`, `uy`, `oa`, `oe`).

---

## 7. Lộ trình phát triển (Roadmap)

- [x] **Phase 1**: Hoàn thiện `viet_core` — mô hình `SyllableState`, bảng Unicode NFC, bộ đặt dấu (kiểu cũ: `hòa, thủy`), `EditAction` diff-patch.
- [x] **Phase 2**: Bộ luật Telex đầy đủ, VNI, gõ dấu tự do, hoàn tác dấu, khôi phục từ tiếng Anh.
- [x] **Phase 3**: `HistoryStack` & Post-Space Re-editing + bộ test golden (`post_space_test.cpp`) + simulator tương tác (`apps/cli.cpp`).
- [x] **Phase 4**: Frontend macOS (`CGEventTap` + Menu Bar App).
- [ ] **Phase 5**: Frontend Linux (Fcitx5 addon cho Wayland/X11 — sẽ merge sau).
- [x] **Phase 6**: Chuẩn hóa đóng gói mã nguồn mở (`README`, `LICENSE`, CI/CD GitHub Actions, `.dmg`/`.zip`).
