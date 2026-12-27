# So sánh SKey và XKey trên Linux

Thử nghiệm chạy mã Swift của [XKey ở commit ee58205](https://github.com/xmannv/xkey/tree/ee58205e94e55cc68cd9e14d15aa367b679482d2) và mã C của SKey trong cùng một tiến trình khi đo thời gian. Bộ kiểm tra đầu ra chạy riêng. Không cài bộ gõ, kết nối dịch vụ hay truy cập bàn phím.

## Cách chạy

Cần một bản sao XKey cục bộ đúng commit trên, Python 3.10 trở lên, Swift và Clang cho Linux. Môi trường thử nghiệm dùng Swift 6.1.2 và Clang 17 đi kèm [bộ công cụ Swift cho Debian 12 x86-64](https://download.swift.org/swift-6.1.2-release/debian12/swift-6.1.2-RELEASE/swift-6.1.2-RELEASE-debian12.tar.gz). Đặt thư mục `usr/bin` của bộ công cụ vào `PATH` hoặc chỉ định riêng đường dẫn bằng `SWIFTC` và `CC`.

Chạy từ thư mục gốc SKey, với mã XKey đặt ở `../xkey`.

```sh
python3 bench/compare/run.py --xkey ../xkey --out build/compare
```

- `--skey ../old` dùng mã C của một bản SKey khác với cùng giao diện, gồm phiên bản 0.1.0.
- `--accuracy-only` bỏ phần đo thời gian.
- `--csv cases.csv` dùng CSV UTF-8 có hai cột `input`, `expected_output` và cột tùy chọn `expected_behavior`.
- `--vni` chọn VNI ở cả hai lõi, yêu cầu `--csv` chứa chuỗi phím VNI có đáp án và tự bật `--accuracy-only`. Các phép đo tốc độ chỉ dành cho Telex.
- `--lines keys.txt` nhận chuỗi phím Telex không có đáp án, mỗi dòng một chuỗi. Kết quả chỉ ghi số lần hai bên trả cùng văn bản. Các đầu vào đều phải là ASCII in được.
- Nên dùng thư mục kết quả khác nhau cho từng lần chạy. Công cụ lưu bộ đệm biên dịch Swift trong `build/compare-cache` và biên dịch lại C mỗi lần chạy.

Ví dụ chạy kiểm tra VNI trên bộ ca bổ sung đã chuẩn bị sẵn.

```sh
python3 bench/compare/run.py --xkey ../xkey --vni --csv build/dict-vni.csv --out build/compare-vni
```

Công cụ kiểm tra SHA-256 của 20 tệp Swift trước khi biên dịch và của CSV mặc định trước khi chạy. Mỗi mục trong giá trị băm mã nguồn gồm đường dẫn tương đối, byte 0 và nội dung tệp gốc. Thứ tự tệp Swift được xác định trong `original_files`. Mã C được sắp xếp theo đường dẫn. Kết quả có trong `summary.json`, gồm số bản ghi, số phím, min, median, max, checksum, phiên bản trình biên dịch và các giá trị băm. `raw.csv` ghi từng mẫu thời gian. `inputs.txt`, `xkey.json`, `skey.json` giữ nguyên thứ tự các dòng, kể cả dòng trùng.

## Đối chiếu đầu ra

Mặc định dùng [bộ ca Telex của XKey](https://github.com/xmannv/xkey/blob/ee58205e94e55cc68cd9e14d15aa367b679482d2/XKeyTests/Resources/telex_test_suite.csv) gồm 8.046 dòng, trong đó 7.217 dòng thuộc nhóm `restore_raw`. Tỷ lệ đạt chung chịu ảnh hưởng lớn của nhóm khôi phục chữ gốc. Nên xem riêng từng nhóm. Nếu dùng bộ ca này để phát triển quy tắc, kết quả trên đó là kiểm thử hồi quy. Cần dữ liệu độc lập để đánh giá khả năng tổng quát hóa.

Mỗi dòng bắt đầu bằng phiên rỗng, kết thúc bằng một phím cách để chốt từ. Bỏ đúng dấu cách thêm vào. Chấp nhận một trong các đáp án được phân tách bằng ` / ` sau chuẩn hóa Unicode NFC. `same` đếm số lần hai lõi xuất cùng chữ. `both` đếm số lần cả hai cùng thỏa đáp án, gồm cả trường hợp hai cách đặt dấu đều hợp lệ.

- Swift khởi tạo `VNEngine()` với giá trị mặc định. Khi chọn VNI, chỉ đổi phương thức gõ bằng `updateSettings` và chuyển quy tắc tách từ sang VNI. Hàm `replay` theo quy ước của [CorpusRegressionTests](https://github.com/xmannv/xkey/blob/ee58205e94e55cc68cd9e14d15aa367b679482d2/XKeyTests/CorpusRegressionTests.swift#L64-L111). Khi chốt từ, lấy kết quả phục hồi nếu có, nếu không dùng văn bản đang ghép của engine. Cách này không phát hiện mọi sai khác giữa màn hình và bộ đệm sau từng phím.
- C dùng `replay.c` áp dụng từng phép thay đuôi và kiểm tra vùng còn thuộc phiên khớp với trạng thái kế tiếp. Lệnh chốt kèm sửa chữ cũng phải áp dụng phép thay đuôi trước khi chuyển phím cho ứng dụng.

## Đo thời gian

Hai bên dùng cùng `ContinuousClock` trong Swift, năm lượt cho mỗi nhóm, đảo thứ tự thực thi sau từng lượt. Mỗi mẫu là thời gian trung bình trên một phím của toàn lượt. Các số min, median, max mô tả năm mẫu đó. Không tính đọc CSV, tạo dữ liệu đầu vào, so đáp án hay ghi báo cáo. Mỗi bên cộng checksum từ số ký tự xóa và chèn để kiểm tra tính ổn định. Hai bộ gõ có thể phát lệnh sửa khác nhau để đến cùng đích nên checksum giữa hai bên có thể khác.

- `xkey-word` và `skey-word` lặp 20.000 phím của chuỗi `truowngf ` gồm cả dấu cách. Phía Swift dùng thiết lập [KeystrokePerfTests](https://github.com/xmannv/xkey/blob/ee58205e94e55cc68cd9e14d15aa367b679482d2/XKeyTests/KeystrokePerfTests.swift#L23-L57) với `spellCheckVerdictOverride` luôn trả về đúng.
- `xkey-corpus` dùng cùng thiết lập, gồm tra mã phím, xác định chữ hoa và nhận diện phím ngắt từ trong đoạn đo. Mỗi lượt trên CSV mặc định gồm 66.282 phím đã tính dấu cách ở cuối dòng. Cả hai bên đều đặt lại trạng thái đầu mỗi dòng.
- `xkey-prepared-override` chuyển ba bước chuẩn bị sự kiện trên ra ngoài đoạn đo. Checksum phải bằng `xkey-corpus`. Đây là mốc tham khảo loại bỏ phần lớn chi phí chuẩn bị đầu vào cho XKey.
- `xkey-prepared` cũng chuẩn bị sẵn sự kiện, giữ thiết lập chính tả như khi đối chiếu đầu ra. Bộ quản lý từ điển có thể kiểm tra tệp trên đĩa kể cả khi chưa nạp từ điển.
- `skey-corpus` duyệt ASCII đã chuẩn bị sẵn. Mỗi lượt đo chỉ gọi cầu nối C một lần. C giữ toàn bộ trạng thái và kết quả từng phím bên trong vòng lặp. Swift được biên dịch với `-swift-version 5 -O -whole-module-optimization`, C với `-std=c11 -O3 -DNDEBUG`.

## Điều chỉnh để chạy XKey trên Linux

Công cụ chỉ tạo các bản sao tạm khi biên dịch. Trong 20 tệp Swift, 16 tệp giữ nguyên. Bốn thay đổi còn lại nằm trong hàm `adapt` của `run.py`.

1. `VNEngine.swift` bỏ import Cocoa và thay duy nhất hàm gỡ lỗi đọc văn bản qua Accessibility bằng lệnh dừng nếu được gọi.
2. `VNEngineSpellCheck.swift` bỏ import AppKit.
3. `MacroManager.swift` thêm import CoreFoundation.
4. `VNDictionaryManager.swift` thêm import FoundationNetworking.

`Shim.swift` dùng `UInt16` cho `CGKeyCode`. Các tùy chọn của `SharedSettings` dùng giá trị mặc định trong bộ nhớ, từ điển người dùng rỗng, không có ứng dụng trình duyệt đang nhận phím và không có dữ liệu chuyển ngôn ngữ. App Group trỏ tới thư mục tạm rỗng, nhật ký bị tắt. Lời gọi AppleSpell, thông báo liên tiến trình và ghi cấu hình sẽ dừng phép thử. `VNDictionaryManager` và các hàm xử lý phím vẫn chạy mã gốc. Không nạp Hunspell.

Đây là chi phí lõi trong môi trường Swift Foundation trên Linux. CPU, hệ điều hành, thư viện chuẩn, mô hình bộ nhớ và khối lượng công việc nội bộ đều ảnh hưởng số đo. Phép thử không đo độ trễ gõ đến lúc hiện chữ trong ứng dụng macOS hay Windows và không tách được phần chênh lệch do riêng ngôn ngữ C hay Swift.
