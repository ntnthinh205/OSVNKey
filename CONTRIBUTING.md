# Đóng góp cho OSVNKey

Cảm ơn bạn đã quan tâm và đóng góp cho **OSVNKey**!

## 1. Kiến trúc & Quy tắc cốt lõi

- `core/` chứa toàn bộ logic xử lý tiếng Việt bằng **C++20 thuần STL**, không phụ thuộc macOS hay Linux.
- Chi tiết kiến trúc, các bất biến (invariants) và quy ước code xem tại [AGENT.md](AGENT.md).

## 2. Build & Chạy Unit Test

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Yêu cầu:
- Biên dịch sạch với **0 compiler warning** (`-Wall -Wextra -Wpedantic`).
- Mọi bản sửa lỗi gõ dấu / khôi phục từ tiếng Anh / post-space re-editing phải đi kèm ít nhất 1 test case trong `tests/`.

## 3. Tái hiện nhanh lỗi gõ bằng CLI

Bạn có thể kiểm tra và tái hiện mọi chuỗi phím trực tiếp qua `viet_cli` mà không cần mở GUI:

```bash
./build/viet_cli --eval "tooi <SPACE> <BS> s"
./build/viet_cli --vni --eval "to6i <SPACE> <BS> 1"
```

## 4. Gửi Pull Request

1. Fork repo và tạo nhánh mới từ `main`.
2. Đảm bảo `ctest --test-dir build --output-on-failure` pass 100%.
3. Mô tả rõ chuỗi phím test và phiên bản macOS bạn đã kiểm thử.
