# SKey 0.5.0 · Kiểm tra ngày 26/12/2026

Trên Linux x86-64, Clang 17 Release, cả bốn tệp đối tượng của đường gõ mặc định (`session`, `compose`, `phonology`, `edit`) giống hệt 0.4.0 [f382c02](https://github.com/vuhoanglam/skey/commit/f382c024f1497eca9d69ae4f87f3280c6dc6c8df) từng byte. Cấu hình mới gọi `sk_step_rules` ở tệp đối tượng riêng. Hai chương trình C chỉ dùng `sk_step` có cùng SHA-256 qua hai phiên bản.

## Tốc độ lõi mặc định

Dùng chung 8.046 dòng Telex, 66.282 phím tính cả khoảng trắng để chốt, cùng CPU logic 3 trên máy ảo. Bảng ghi trung vị thời gian thực trên một phím. Các dòng đo khác nhau về trình liên kết, thời lượng và thứ tự chạy.

| Cách đo | 0.4.0 | 0.5.0 |
|---|---:|---:|
| C, 24 cặp xen kẽ, 20 lần toàn bộ dữ liệu mỗi lượt | 65,15 ns | 64,25 ns |
| Chương trình Swift + C, lần chạy đầu, 5 lượt mỗi bản | 74,69 ns | 85,48 ns |
| Cùng hai chương trình Swift + C, 6 cặp xen kẽ, 30 lượt mỗi bản | 74,76 ns | 70,17 ns |

Mỗi bản chạy 31.815.360 phím được tính giờ ở phép đo C dài. Chạy đảo thứ tự AB rồi BA, khởi động nóng trước mỗi lượt. Chương trình C có cùng mã máy, nên chênh lệch đo được không cho thấy tăng hay giảm tốc độ mặc định. [Dữ liệu C](policies.csv) và [hash, thời gian CPU, thông số](policies.json) đi cùng [bài đo riêng Telex, VNI, biên từ, hoàn tác, tràn](paired.json) và [12 cặp số liệu](paired.csv).

Chương trình Swift liên kết trực tiếp tất cả các tệp đối tượng của lõi, gồm cả tùy chọn mới. Kết quả từng lượt ngắn dao động mạnh, kể cả XKey giữ nguyên mã nguồn. Ví dụ bài lặp một từ của SKey đi từ 63,24 lên 98,15 ns/phím ở phép đo xen kẽ. Lưu [trước](before.csv), [sau](raw.csv) và [các lần chạy lại](full-runner.csv) để xem từng mẫu. Không suy rộng ra độ trễ của IMK, TSF, macro, hiển thị hay ứng dụng thật.

## Chi phí khi chọn quy tắc khác

Mỗi hàng bật đúng một tùy chọn, chạy 12 lần bằng cùng chương trình C gọi `sk_step_rules`, 1.325.640 phím mỗi lần. Các hàng có thể cho văn bản khác nhau.

| Tùy chọn | ns/phím |
|---|---:|
| Telex đơn giản 1 | 66,85 |
| Telex đơn giản 2 | 66,48 |
| Tắt chính tả | 94,93 |
| Tắt khôi phục từ sai | 65,63 |
| Tắt gõ dấu tự do | 61,80 |
| Thêm F/J/W/Z | 66,04 |

Khi tắt chính tả, lõi tiếp tục thử ghép dấu trên các chuỗi mà cấu hình mặc định sớm chuyển sang nguyên văn. Chi phí này đáng chú ý trên tập có 7.217 dòng yêu cầu khôi phục phím.

## Đối chiếu XKey

Đã đối chiếu từng dòng đầu ra mặc định của [0.4.0](before.json) với [0.5.0](telex.json), bao gồm cả 133 ca còn sai. Hai bản trùng hoàn toàn. Dùng [XKey ee58205](https://github.com/xmannv/xkey/tree/ee58205e94e55cc68cd9e14d15aa367b679482d2) và lớp thay thế dịch vụ macOS trên Linux với Swift 6.1.2. Trong phép đo ngắn đầu tiên của bản mới, cấu hình XKey nhanh nhất trên toàn tập là `xkey-prepared-override` ở 3.567,42 ns/phím. Đây là so sánh các triển khai lõi trên tập cụ thể, không đo tốc độ hiển thị của hai ứng dụng.

| Yêu cầu | Dòng | SKey mặc định | XKey |
|---|---:|---:|---:|
| Chuyển dấu | 401 | 401 | 400 |
| Khôi phục phím | 7.217 | 7.084 | 5.895 |
| Giữ chữ khi hủy dấu | 66 | 66 | 66 |
| Gõ nguyên văn | 362 | 362 | 359 |
| Tổng | 8.046 | 7.913 | 6.720 |

## Chạy lại

Cần bản XKey đã ghim tại `../xkey`, Swift, Clang, CMake và Python 3. Chọn một CPU có sẵn cho mọi lệnh đo. Lệnh dưới đây chạy từ thư mục gốc của SKey.

```sh
mkdir -p build/base05
git archive f382c02 | tar -x -C build/base05
cmake -S build/base05 -B build/base05/out -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake -S . -B build/b05 -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Release
cmake --build build/base05/out
cmake --build build/b05
taskset -c 3 python3 bench/compare/run.py --skey build/base05 --xkey ../xkey --out build/compare05before
taskset -c 3 python3 bench/compare/run.py --xkey ../xkey --out build/compare05
taskset -c 3 python3 bench/policies.py build/base05 build/b05 build/compare05 build/results05
taskset -c 3 python3 bench/recheck.py build/base05/out/skey-bench build/b05/skey-bench build/results05
taskset -c 3 python3 bench/paired_runner.py build/compare05before build/compare05 build/results05
```

Xem [phạm vi kiểm chứng](../../../verify/README.md) để phân biệt các bất biến đã kiểm tra và chất lượng ghép dấu trên ví dụ thực tế.
