# OSVNKey

[![CI](https://github.com/ntnthinh205/OSVNKey/actions/workflows/ci.yml/badge.svg)](https://github.com/ntnthinh205/OSVNKey/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/ntnthinh205/OSVNKey?include_prereleases)](https://github.com/ntnthinh205/OSVNKey/releases)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Bộ gõ tiếng Việt tối giản, mã nguồn mở cho **macOS** — giải quyết triệt để vấn đề khó chịu nhất của các bộ gõ truyền thống: **khi đã nhấn `Space` rồi nhấn `Backspace` quay lại sửa dấu vẫn sửa được bình thường, không biến thành từ mới sai dấu**.

---

## Điểm khác biệt cốt lõi

Ở các bộ gõ truyền thống:
```text
tooi  ->  tôi  ->  [Space]  ->  [Backspace]  ->  s  =>  tôis  ❌
```

Với **OSVNKey**:
```text
tooi  ->  tôi  ->  [Space]  ->  [Backspace]  ->  s  =>  tối   ✅
```

- **Nhấn hoặc giữ `Backspace` qua nhiều từ**: đi lùi tới 16 từ gần nhất để thêm, đổi (`f`, `r`, `x`, `j`) hoặc xóa (`z`) dấu và sửa vần.
- **Click chuột / phím mũi tên đến cuối từ bất kỳ rồi sửa dấu**: hỗ trợ qua Accessibility API trên macOS.

---

## Tính năng

- **Lõi C++20 gọn nhẹ (`viet_core`) + Menu Bar macOS siêu nhẹ (`V` / `E`)**: dùng `CGEventTap`, hoạt động ổn định trên trình duyệt, IDE, Terminal và Spotlight.
- **Kiểu gõ**: **Telex** và **VNI** (gõ dấu tự do, hoàn tác bằng phím lặp như `ass → as`, `aaa → aa`, `ddd → dd`).
- **Đặt dấu chuẩn kiểu cũ**: `hòa`, `hòe`, `thủy`, `túy`, `toán`, `huỳnh`.
- **Tự động khôi phục từ tiếng Anh**: `window`, `buffer`, `error`, `status`, `text`, `dead`, `read`, `world`, `linux`, `macos`, `return`...
- **Cấu hình tối giản bằng file (`~/.config/osvnkey/config.ini`)**: không cần dashboard cồng kềnh, tự tạo file mặc định khi chạy lần đầu và tự tải lại khi bạn chỉnh sửa.

---

## Cài đặt

### macOS

#### Cách 1: Tải từ GitHub Releases
1. Tải file `.dmg` (hoặc `.zip`) từ trang [Releases](https://github.com/ntnthinh205/OSVNKey/releases) và kéo **OSVNKey.app** vào `/Applications`.
2. Vì ứng dụng chưa có Apple Developer ID trả phí, chạy lệnh sau một lần để bỏ kiểm tra Gatekeeper:
   ```bash
   xattr -cr /Applications/OSVNKey.app
   ```
3. Mở **OSVNKey** và bật quyền tại **System Settings → Privacy & Security → Accessibility**.
   *(Nên chỉ giữ nguồn bàn phím **ABC / U.S.** trong Keyboard Input Sources để tránh xung đột với bộ gõ mặc định của macOS.)*

#### Cách 2: Tự build, ký cố định & tự chạy khi đăng nhập
```bash
git clone https://github.com/ntnthinh205/OSVNKey.git
cd OSVNKey
./platform/macos/scripts/setup_cert.sh         # tạo chứng chỉ cục bộ 1 lần để giữ quyền Accessibility
./platform/macos/scripts/install.sh --autostart
```

---

## Cấu hình (`~/.config/osvnkey/config.ini`)

OSVNKey tự tạo `~/.config/osvnkey/config.ini` (hoặc `$XDG_CONFIG_HOME/osvnkey/config.ini`) ở lần chạy đầu tiên và tự áp dụng thay đổi sau khi lưu:

```ini
[general]
# Bật / tắt gõ Tiếng Việt (true | false)
enabled = true

# Phím tắt chuyển Tiếng Việt <-> Tiếng Anh
# Ví dụ: option+space, ctrl+option+space, cmd+shift+v, alt+z, f8, none
toggle_hotkey = ctrl+option+space

# Kiểu gõ: telex | vni
input_method = telex

# Cho phép sửa dấu sau Space/dấu câu rồi Backspace hoặc click chuột
post_space_edit = true

# Tự động khôi phục từ tiếng Anh về nguyên bản
auto_restore_english = true

# Tự khởi chạy khi mở máy (macOS: true | false)
launch_at_login = false
```

---

## Build & Kiểm thử (Dành cho lập trình viên)

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure

# Giả lập nhanh các tổ hợp phím qua CLI
./build/viet_cli --eval "tooi <SPACE> <BS> s"
# -> tối
```

Xem thêm kiến trúc chi tiết tại [AGENT.md](AGENT.md) và hướng dẫn đóng góp tại [CONTRIBUTING.md](CONTRIBUTING.md).

---

## Giấy phép

Phát hành theo giấy phép [MIT](LICENSE) © 2026 [ntnthinh205](https://github.com/ntnthinh205).
# OSVNKey
