# Folio · Hiệu năng và an toàn dữ liệu sau khi sửa

Ngày 27/12/2026 · [Nhật ký từng lượt](measurements/linux-4923569.txt) · [Đặc tả Q19, Q44 và Q45](SPEC.md) · [Đợt đo trước](VERIFICATION.md)

So sánh với `80edbd9` trên cùng máy Linux. Các ca riêng về Undo, Replay,
tô sáng, tìm kiếm và đổi tên dùng `f7b8184`. Bộ đo thư viện cũ dùng
`1f32691`. Các ca ghi tệp, chuyển trang, viết tiếp và kiểm thử cuối dùng
`4923569`. Dữ liệu thử đều nằm trong thư mục tạm. Các liên kết mã nguồn
trỏ tới `3cf9289`, bản tham khảo trước khi Folio bỏ Replay.

## Bảo vệ Undo

[Kiểm tra lệnh trên trang](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sheet/pages/document_pages.cpp) tính cả
trang trắng thay thế trước khi ghi vào nguồn hoặc đích. [Chi phí Undo](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sheet/session/document_history.cpp)
chỉ tính một lần cho ảnh dùng chung trong cùng lệnh. Giữ giới hạn 256 MiB
cho Undo/Redo toàn phiên. Khi tổng nhiều lệnh vượt hạn mức, Folio vẫn
có thể loại các lệnh cũ nhất.

- Xóa hoặc chuyển cả 8 trang Letter với 8 nền khác nhau từng làm mất Undo
  ở cả hai tab. Nay Folio từ chối trước khi thay đổi số trang. Mở lại thấy
  nguồn còn 8 trang, đích còn 1 và cả hai tab vẫn Undo được.
- Xóa cả 8 trang có 1 hoặc 7 kiểu nền hoặc xóa 8 trong 9 trang
  vẫn thành công. Undo khôi phục đúng ID trang.
- Xóa trang A0 duy nhất chứa PNG 5.500 × 5.500 vượt hạn mức và bị chặn.
  Thu nhỏ ảnh 6.000 × 6.000 về 80% vẫn được phép, lưu được và Undo trả về
  đúng kích thước. [Kiểm thử phiên viết](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/sheet/documents_tests.cpp)
  còn kiểm tra việc khôi phục nội dung khi từ chối một lệnh.

## Nét đầu và chuyển trang

Hai trang Letter ở mức thu phóng 50%, trang trước có 5.000 nét × 200 mẫu,
trang sau trống. Mỗi ô là trung vị của ba tiến trình, đơn vị ms từ khi
gửi sự kiện bút đến `frameSwapped`. Các phép đo này dùng chấm bút, đọc lại
tệp sau khi lưu và không dùng để suy ra P99.

| Vị trí chạm trên tài liệu có ID cách nhau 8 | Trước | Sau |
| --- | ---: | ---: |
| Pen cùng trang, 65 ms | 1,04 | 1,03 |
| Pen cùng trang, 2 giây | 1,30 | 1,63 |
| Pen sang trang kế, 2 giây | 42,68 | 27,51 |
| Highlighter cùng trang, 65 ms | 1,41 | 1,29 |
| Highlighter cùng trang, 2 giây | 1,48 | 1,28 |
| Highlighter sang trang kế, 2 giây | 40,58 | 26,07 |

Cả sáu lượt sang trang kế sau 2 giây nằm trong khoảng 23,22–29,64 ms,
đều đã tự lưu xong. Cùng trang, cả sáu lượt sau 2 giây đều dưới 2 ms
ở cả hai bản. Mẫu này quá nhỏ để kết luận bút cùng trang nhanh hơn.

| Trạng thái khi chạm trang kế tiếp trên tệp có ID liền nhau | Trước | Sau |
| --- | ---: | ---: |
| Trang cũ chưa sửa | 35,65 | 25,65 |
| Vừa thêm một chấm, nghỉ 65 ms | 72,38 | 27,66 |
| Đã lưu trước khi chạm | 48,54 | 25,02 |
| Đã lưu và nạp trước đích | 34,06 | 22,37 |

Khi chỉ nghỉ 65 ms, thời gian xử lý trên luồng giao diện giảm từ 42,29
xuống 5,07 ms. Phần chờ lưu trong đó giảm từ 28,38 xuống 3,34 ms.
Đo thêm bảy lần với cùng điều kiện. Tổng cộng 10/10 lượt trong
26,43–29,65 ms, trung vị 27,70 ms.

Folio chỉ ghi phần mực đổi khi đã xác định được trang gốc. Ghi lại sau lỗi
dùng toàn bộ trang. Việc lưu một trang không làm mất bản xem trước của
trang kế bên vẫn hợp lệ. Khi thử thêm một chấm rồi chạm trang kế sau
65 ms, số lệnh UPSERT cho đối tượng giảm từ 5.001 xuống 1, số hàng thay đổi
vẫn là 1. Số lần nạp lại đích giảm từ 1 xuống 0. Bộ đếm chỉ đo lệnh SQLite và hàng dữ liệu.
Lượng ghi vật lý lên SSD chưa được đo.

Chủ động xóa bộ đệm buộc nạp lại đích và mất 31,86 ms tới khung hình.
Khi cố tình giữ khóa đọc SQLite 150 ms trên tệp có một nét, chạm sang
trang khác vẫn mất 190,25 ms, gồm 182,51 ms chờ lưu. Hai ca đối chứng
này đo một lượt mỗi ca. Q19 yêu cầu ghi xong khi chuyển trang chủ động.
Chưa có bằng chứng tranh chấp khóa xảy ra thường xuyên.

## Tẩy đoạn trên tài liệu đã chuyển đổi

Trang 1.000 nét × 200 mẫu, cắt nét đầu làm hai, mỗi nguồn một lượt.
Kiểm tra số nét sau Undo, Redo và mở lại. Thời gian lưu tính riêng sau khi
nhấc bút. Chi phí Undo là số byte tính vào ngân sách lịch sử.

| Nguồn | Số hàng đổi trước → sau | Undo trước → sau (byte) | Lưu trước → sau (ms) |
| --- | ---: | ---: | ---: |
| Chuyển từ thư viện | 1.001 → 2 | 13.135.464 → 12.600 | 22,14 → 2,37 |
| Chuyển từ `.wcanvas` | 1.001 → 2 | 13.135.464 → 12.600 | 19,71 → 2,07 |
| Tệp cũ có ID liền nhau, lần cắt đầu | 1.001 → 1.001 | 13.135.464 → 12.600 | 18,57 → 28,48 |

[Chuyển đổi mới](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/workspace/recovery/migration.cpp) chừa khoảng giữa
các ID. Tệp cũ có dãy ID liền nhau giữ nguyên dãy đó khi viết thêm.
Lần đầu chỉnh bên trong dãy phải ghi lại các ID bị ảnh hưởng trong cùng
giao dịch. [Kiểm thử lưu trữ](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/document/document_tests.cpp)
kiểm tra cả ảnh, thứ tự và trường hợp từ chối ánh xạ ID không hợp lệ.

## CPU khi ghi thư viện cũ

Bộ đo mặc định chạy hai lần mỗi bản, 20/20 ca đạt ở từng lượt. Bộ đếm
đo thời gian CPU của luồng gọi `writePage` qua GNU `--wrap`. Thời gian
toàn tiến trình cộng CPU các luồng. Kích thước là tổng kết quả mã hóa
qua mọi lần lưu, gồm các bản trung gian.

| Chỉ số mỗi lượt | Trước | Sau |
| --- | ---: | ---: |
| CPU tiến trình (s) | 9,256 và 9,216 | 8,352 và 8,273 |
| CPU trung bình trong `writePage` (s) | 5,710 | 4,943 |
| Lần mã hóa | 17 | 17 |
| Tổng PNG trung bình (MiB) | 41,87 | 44,37 |
| RSS đỉnh (MiB) | 578,7 và 540,8 | 568,9 và 578,0 |

CPU trung bình giảm 10,0%. [Điều chỉnh nén PNG](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/page/format/codec.cpp)
giữ nguyên chất lượng ảnh và giữ mức nén cũ khi ít dư địa dung lượng.
Đổi lại, tổng PNG tăng 6,0% ở bài này. Vẫn lưu định kỳ khi viết liên tục
theo Q19. Hai lượt chưa đủ để kết luận RSS thay đổi ở nhóm này. Không
suy mức giảm CPU này sang tài liệu SQLite `.folio`.

## Tô sáng, Replay và hộp thoại

Các số đo dưới đây thuộc bản còn hỗ trợ Replay. Folio hiện chỉ [giữ dữ liệu cũ](../FORMAT.md#legacy-page-metadata) để bảo toàn nội dung tệp.

| Kịch bản | Trước | Sau |
| --- | ---: | ---: |
| [Highlighter](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/canvas/ink_tests.cpp) chéo A0, số ô tải lên / số ô trống | 266 / 233 | 33 / 0 |
| RSS đỉnh khi mở nét trên (MiB) | 648,4 | 327,7 |
| [Replay](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/playback/replay_tests.cpp) sau 8 lần chèn rồi xóa PNG, RSS (MiB) | 686,9 | 303,8 |
| RSS đỉnh khi bật Replay (MiB) | 750,4 | 431,4 |
| [Đổi tên tệp xuất](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/sharing/exporter_tests.cpp), 1.000 nét (ms/phím) | 516,57 | 1,00 |
| Đổi tên tệp xuất, 5.000 nét (ms/phím) | 2.465,55 | 1,13 |
| [Tìm kiếm đã ẩn](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/workspace/workspace_tests.cpp), CPU trong 1 giây có thay đổi (ms) | 132,05 | 0,68 |

- Một lần mở A0 có nét chéo 500 mẫu, bán kính 8, alpha 61. Đếm ảnh 256 × 256
  hoặc nhỏ hơn và quét alpha. Đây là lúc dựng lại trang. Tốc độ viết trực
  tiếp được đo riêng.
- Trong bản thử, Replay giữ ảnh ở dạng mã hóa và chỉ giải mã khi xem hoặc
  xuất. Mỗi PNG 4.096 × 4.096 chiếm 64 MiB sau giải mã. Sau 8 cặp thao tác,
  đối chứng tắt Replay dùng 303,6 MiB. Khi bật Replay, Folio giữ dữ liệu
  cho Undo và tối đa 400 khung Replay.
- Đổi tên dùng trung vị ba phím trên trang có 200 mẫu mỗi nét. Đổi tên
  không vẽ lại trang. Lần tạo bản xem trước đầu tiên vẫn cần kết xuất ở nền.
- Tìm kiếm khớp 4.000 tên trong 100 thư mục. Sau Esc, bốn đợt thay đổi tệp
  cách nhau 250 ms từng gây bốn lượt cập nhật. Cả năm ca với thanh bên ẩn sau khi sửa
  đều không cập nhật danh sách. Tệp đang mở vẫn được theo dõi.

## Kiểm tra bản Release

- Đạt 22/22 nhóm CTest, 11/11 mục Qt Test khi chạy `ink-tests` trên GPU
  (gồm khởi tạo và dọn dẹp), `ink_qmllint` và `--smoke-test` sau khi cài vào
  thư mục tạm.
- Mở 10 tệp 1.000 trang, mỗi tệp có mực ở trang 1, 501, 1.000. Khởi động
  325,28 ms, mở tệp chậm nhất 30,13 ms, đổi tab chậm nhất 17,65 ms qua
  30 lượt. RSS đỉnh 475,2 MiB. Sau đổi tab, bộ đệm 202.034.990 byte,
  Undo 4.360 byte. Cả hai về 0 sau khi đóng hết tài liệu.

### Viết tiếp với tác vụ nền

Calligraphy, Pen và Highlighter mỗi bút thử hai lần ở từng khoảng nghỉ
1, 2 và 5 giây. Đo 100 sự kiện mỗi lượt với tần số danh định 200 Hz.
Bảng ghi giá trị lớn nhất trong các lượt, đơn vị ms. Giới hạn Q45 lần
lượt là 33,3 ms, 33,3 ms và 50 ms. Tài liệu dùng trong nhóm này có ít mực.

| Tác vụ nền | Lượt đạt | Chạm đầu | P99 cao nhất | Khoảng cập nhật dài nhất |
| --- | ---: | ---: | ---: | ---: |
| Không có | 18/18 | 5,079 | 17,516 | 18,107 |
| Sao lưu | 18/18 | 3,699 | 16,437 | 17,500 |
| Xuất PDF | 18/18 | 4,617 | 16,711 | 18,997 |
| Cả hai | 18/18 | 4,237 | 16,561 | 17,413 |

Trong ca chạy cả hai, ứng dụng xử lý 3.582 trang PDF và thực hiện 12.346
vòng kiểm tra sao lưu. Tác vụ chạy lặp để mỗi lần chạm đều trùng với công
việc nền. Một vòng có thể dùng lại bản sao hiện có.

### Cách chạy

Linux x86-64, Ryzen 7 8840HS, Radeon 780M, GCC 16.2.1, C++26, Qt 6.12.1.
Cửa sổ Qt Quick chạy lần lượt trên Sway Wayland ảo 1.180 × 800, 60 Hz,
DPR 1, OpenGL, MSAA 4×. Ca Undo và Replay dùng Qt offscreen. RSS tính cả
tiến trình, chưa đo riêng bộ nhớ GPU. Các ca chuyên biệt dùng bộ đếm tạm
ngoài kho mã. Có thể chạy lại [bộ đo chuẩn](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/benchmarks/ink_benchmark.cpp)
sau khi [dựng bản Release](../NATIVE.md) trong phiên đồ họa.

```sh
ctest --test-dir out/app --output-on-failure
cmake --build out/app --target ink_qmllint
./out/app/ink-tests
./out/app/ink-benchmark
./out/app/ink-benchmark --documents
./out/app/ink-benchmark --resume-documents
./out/app/ink-benchmark --resume-documents --backup
./out/app/ink-benchmark --resume-documents --export
./out/app/ink-benchmark --resume-documents --backup --export
```

Sự kiện bút mô phỏng không đo thời gian từ đầu bút thật đến thiết bị,
trình điều khiển và quét màn hình. Chưa kiểm tra bút thật, Windows hoặc
macOS trong đợt này.
