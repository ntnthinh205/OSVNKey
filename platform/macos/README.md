# OSVNKey cho macOS

Ứng dụng Menu Bar macOS sử dụng `CGEventTap` và lõi `viet_core`.

## Build, Cài vào `/Applications` & Ký cố định

Để không phải cấp lại quyền Accessibility mỗi lần rebuild `OSVNKey.app`:

1. Tạo chứng chỉ ký cục bộ trong Keychain (chỉ cần làm 1 lần):
   ```bash
   ./platform/macos/scripts/setup_cert.sh
   ```
2. Build Release, ký chứng chỉ cố định, cài vào `/Applications/OSVNKey.app` (thêm `--autostart` nếu muốn tự chạy khi đăng nhập):
   ```bash
   ./platform/macos/scripts/install.sh --autostart
   ```

Hoặc nếu chỉ muốn build nhanh để chạy thử từ thư mục `build/`:

```bash
cmake -S . -B build
cmake --build build
open build/platform/macos/OSVNKey.app
```

## Cấp quyền Accessibility

Lần đầu mở `OSVNKey.app`, macOS sẽ yêu cầu cấp quyền **Accessibility** (Trợ năng):
1. Mở **System Settings → Privacy & Security → Accessibility**.
2. Bật quyền cho **OSVNKey**.
3. Biểu tượng trên Menu Bar sẽ tự chuyển từ `V!` sang `V` ngay sau khi được cấp quyền.

> Nếu không dùng `setup_cert.sh` (dùng ad-hoc `-`), mỗi lần rebuild binary mới macOS có thể yêu cầu reset quyền (`tccutil reset Accessibility org.osvnkey.OSVNKey`).

## Cấu hình bằng file (`~/.config/osvnkey/config.ini`)

OSVNKey tự động tạo file `~/.config/osvnkey/config.ini` (hoặc `$XDG_CONFIG_HOME/osvnkey/config.ini`) khi chạy lần đầu và tự tải lại khi bạn chỉnh sửa file:

```ini
[general]
enabled = true
toggle_hotkey = ctrl+option+space  # vd: option+space, ctrl+option+space, cmd+shift+v, f8, none
input_method = telex               # telex | vni
post_space_edit = true             # true | false
auto_restore_english = true        # true | false
launch_at_login = false            # true | false (tự khởi chạy khi mở máy)
```

- **Phím tắt chuyển Tiếng Việt / Tiếng Anh**: cấu hình qua `toggle_hotkey` trong `config.ini` (mặc định `ctrl+option+space`, có thể đổi thành `option+space`, `cmd+shift+v`, v.v., đồng bộ lại vào `enabled` trong `config.ini`).
- **Menu Bar**: Xem trạng thái, bật/tắt Tiếng Việt, mở hoặc tải lại `config.ini`.
