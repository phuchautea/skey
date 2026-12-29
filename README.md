# SKey

**Bộ gõ tiếng Việt mã nguồn mở cho macOS và Windows** — lõi C11 không cấp phát bộ nhớ (**64 ns/phím**), **100% offline**, kiểm chứng hình thức tự động trên CI.

![SKey](docs/skey-hero.png)

[**Tải về từ Releases**](https://github.com/vuhoanglam/skey/releases) · [Cài đặt](#cài-đặt) · [Kiểm chứng hình thức](#kiểm-chứng-hình-thức--quyền-riêng-tư) · [Code Signing Policy](#code-signing-policy) · [Bảo mật](SECURITY.md)

---

## Điểm nổi bật

- **Siêu nhẹ & không cấp phát heap:** lõi C11 ([`include/skey.h`](include/skey.h)) chạy hoàn toàn trên stack cố định (`32` ký tự), đạt **64,25 ns/phím** ([số liệu đo](docs/evidence/v0.5.0/README.md)).
- **Không gạch chân trên macOS:** ứng dụng menu-bar độc lập (`/Applications/SKey.app`), dùng `CGEventTap` + hàng đợi bất đồng bộ với cấu hình tương thích cho Chrome, Safari, Spotlight, VS Code, Terminal, Electron, JetBrains.
- **Hai chế độ trên Windows:** **Universal Hook Mode** (mặc định, siêu nhẹ **~0.6 MB RAM**, **0 mouse wakeups/giây** lúc nghỉ) và **TSF Native IME** (`ITfComposition`, `ITfTextInputProcessorEx`), loại trừ lẫn nhau.
- **Đầy đủ chuẩn gõ Việt:** Telex, Simple Telex 1/2, VNI, kiểu dấu **Hòa / Hoà**, khôi phục phím gốc bằng `Esc`, tự động khôi phục từ sai âm tiết, bảng gõ tắt (Macro), nhớ ngôn ngữ theo ứng dụng.
- **100% offline:** không ghi nhật ký phím, không gửi dữ liệu gõ ra mạng, không telemetry. Chỉ kiểm tra phiên bản trên GitHub Releases (có thể tắt).

## Giao diện

### Windows

Mọi tùy chọn gõ nằm ngay trang đầu, nền kính theo chủ đề sáng, tối hoặc theo hệ thống.

![Bảng điều khiển SKey trên Windows, nền tối và nền sáng](docs/win-ui.png)

Nhấn phải biểu tượng ở khay để đổi nhanh:

<p align="center"><img src="docs/win-flyout.png" width="560" alt="Bảng ở khay của SKey trên Windows, nền tối và nền sáng"></p>

### macOS

![Bảng điều khiển SKey trên macOS, nền tối và nền sáng](docs/mac-ui.png)

Bấm biểu tượng V/E trên thanh menu để đổi nhanh:

<p align="center"><img src="docs/mac-menu.png" width="560" alt="Bảng trên thanh menu của SKey trên macOS, nền tối và nền sáng"></p>

## Kiểm chứng hình thức & Quyền riêng tư

Toàn bộ lõi xử lý tiếng Việt được kiểm chứng tự động trong [CI](.github/workflows/ci.yml) ([chi tiết & phạm vi](verify/README.md), [báo cáo kiểm thử](docs/validation.md)):

| Lớp kiểm chứng | Nội dung |
|---|---|
| **CBMC 6.11** | Kiểm tra vét cạn an toàn con trỏ, biên mảng, tràn số nguyên, mã Unicode hợp lệ và chuyển trạng thái trên `session`, `compose`, `rules`, `policy`, `tones`, `phonology`, `edit`. |
| **Lean 4.19** | Chứng minh phép sửa đuôi tối thiểu ([`Edit.lean`](verify/Edit.lean)) và tính đúng đắn của trie âm vị ([`Trie.lean`](verify/Trie.lean)). |
| **Frama-C / WP** | Chứng minh hợp đồng ACSL và bất biến vòng lặp của [`sk_make_edit`](src/edit.c) bằng SMT solver Z3. |
| **Fuzz & Parity** | `libFuzzer` + ASan/UBSan và đối chiếu **200.000 phím + 128 tổ hợp quy tắc** giữa native CLI và WebAssembly ([`tests/demo.mjs`](tests/demo.mjs)). |
| **Platform tests** | COM mock `ITfContext` + Hook engine (Windows) và `Smoke.swift` (macOS). |

Chi tiết về quyền riêng tư và cách báo cáo lỗ hổng xem tại [SECURITY.md](SECURITY.md).

## Cài đặt

### macOS (13 trở lên · Apple Silicon & Intel)
1. Tải và mở `SKey-<phiên-bản>-macOS-universal.pkg`, sau đó chạy `/Applications/SKey.app`.
2. Giữ bàn phím hệ thống **ABC**, bấm biểu tượng **SKey** trên thanh menu → **Cấp quyền Accessibility…**.
3. Nếu chưa thấy **SKey** trong danh sách vừa mở, kéo biểu tượng từ cửa sổ hướng dẫn vào danh sách. Bật công tắc cạnh **SKey** và xác nhận với macOS. Bạn có thể gõ ngay mà không cần mở lại SKey.
4. Mở **Bảng điều khiển…** để chọn kiểu gõ, ghi phím tắt và chọn mở SKey khi đăng nhập. Ba nút dưới thanh bên cho phép chọn giao diện theo hệ thống, sáng hoặc tối.
- **Gỡ cài đặt:** thoát SKey, kéo `/Applications/SKey.app` vào Thùng rác (tùy chọn xóa `~/Library/Application Support/SKey`). Xem thêm [platform/macos/README.md](platform/macos/README.md).

### Windows (10/11 · x64)
1. Tải và chạy `SKey-<phiên-bản>-Windows-x64.exe` — SKey tự khởi động ngay sau khi cài/cập nhật, không cần khởi động lại máy.
2. Mặc định bật sẵn chế độ **Hook** (gõ ngay trên bàn phím `ENG`); có thể đổi sang **IME (TSF)** ngay trong bảng điều khiển hoặc Tray Flyout.
- **Gỡ cài đặt:** **Settings → Apps → SKey → Uninstall**. Xem thêm [platform/windows/README.md](platform/windows/README.md).

> Phím tắt mặc định: **Ctrl + Shift + Space** (đổi Việt / Anh) · **Esc** (khôi phục phím gốc).

## Biên dịch từ mã nguồn

```sh
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
ctest --test-dir build/release --output-on-failure
build/release/skey-cli --telex 'Tooi yeeu tieengs Vieetj!'
```

Chạy kiểm chứng hình thức: `./verify/check.sh all` · Bản gõ thử WebAssembly: `./demo/build.sh` · Đóng gói phát hành: [packaging/README.md](packaging/README.md).

## Code Signing Policy

- **Authors / Maintainers:** [@vuhoanglam](https://github.com/vuhoanglam) và cộng tác viên [vuhoanglam/skey](https://github.com/vuhoanglam/skey).
- **Reviewer & Approver:** [@vuhoanglam](https://github.com/vuhoanglam).
- **Build provenance:** Bản phát hành được dựng trực tiếp từ git tag `vX.Y.Z` bởi [`.github/workflows/release.yml`](.github/workflows/release.yml) kèm `SHA256SUMS.txt`.
- **macOS:** Ký bằng **Apple Developer ID** (`Hoang Lam Vu`) và công chứng (Notarized).
- **Windows:** Free code signing on Windows planned via [SignPath.io](https://signpath.io/), certificate by [SignPath Foundation](https://signpath.org/) *(các bản phát hành trước khi được duyệt sẽ ghi rõ chưa ký)*.
- **Privacy & Security:** xem [SECURITY.md](SECURITY.md).

## Giấy phép

Phát hành theo giấy phép [GNU General Public License v3.0](LICENSE) (`GPL-3.0-only`).
