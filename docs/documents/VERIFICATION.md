# Folio · Kiểm chứng tài liệu độc lập trên Linux

Ngày 27/12/2026 · [Đặc tả Q01–Q45](SPEC.md) · [Kế hoạch M0–M8](PLAN.md)

Xem [kết quả sau khi sửa](PERFORMANCE.md) cho Undo, độ trễ bút, CPU, RAM và xuất tệp.

**Trạng thái phát hành còn mở.** Đã tích hợp M0–M7 và chạy phần Linux của M8.
Mã ứng dụng được kiểm tra ở `0d140ad`. Bản đối chứng là v0.1.3
(`524e337`). Các bài chạy dùng dữ liệu tạm. Chưa chuyển thư viện cá nhân.
Các liên kết mã nguồn trỏ tới `3cf9289`, bản tham khảo trước khi Folio bỏ Replay.

## Bảo toàn dữ liệu và thao tác

| Mốc | Đã kiểm tra trên Linux |
| --- | --- |
| M0 | Bản Release v0.1.3 qua 18/18 bộ CTest. Giữ kết quả đo gốc bên dưới. |
| M1 | [Kiểm thử lưu trữ](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/document/document_tests.cpp) đã đối chiếu áp lực, độ rộng, thứ tự, ảnh và bản ghi thao tác trong [tệp mẫu dùng chung](../../app/tests/document/portable-v1.folio). Ngắt tiến trình con trước, trong và sau khi ghi trang 2. Trang 1 còn nguyên. Trang 2 mở lại đúng trạng thái trước hoặc sau giao dịch, kể cả khi còn nhật ký. |
| M2 | [Phiên viết](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/sheet/documents_tests.cpp) thử nháp, lưu sang tệp mới, phiên thứ hai chỉ đọc, tệp bị thay thế hoặc mất, lưu lại trang đang sửa, ghi định kỳ và giữ nét chưa hoàn tất. Mô phỏng SQLite hết chỗ và cấm ghi bằng `max_page_count` và `query_only`. |
| M3 | [Chuyển đổi](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/workspace/workspace_tests.cpp) đọc `native.json`, `index.json.bak` khi chỉ mục hỏng và `.wcanvas`. Với thư viện cũ và tệp mới hỏng trang 52, cứu được 99/100 trang, giữ vị trí lỗi và số 53. Kiểm tra lại nội dung nguồn. |
| M4 | Thử lịch sử với thời điểm giả lập, giữ mốc theo hạn và dung lượng, tái sử dụng tệp không đổi, khôi phục ra đích mới, bảo vệ mốc cũ khi đối chiếu thất bại. |
| M5 | Thử tên tiếng Việt, tên trùng, đổi vị trí tệp bên ngoài, thư mục đang có nhiều tài liệu mở, truy cập bằng bàn phím. [Giao diện](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/qml/ui_tests.cpp) qua 12/12, quản lý thư mục qua 11/11 ở 100% và 125%. Thử chiều rộng 750–1180 px. |
| M6 | Giữ trạng thái và Undo qua 10 tab. Kiểm tra tọa độ nét khi chạm trang kế tiếp và kiểm chứng đích trước khi gỡ trang ở nguồn. Thử kéo bằng chuột cho thứ tự 1, 2, 3 → 2, 1, 3 rồi Undo về 1, 2, 3. |
| M7 | [Xuất](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/sharing/export_tests.cpp) thử phạm vi, ảnh chụp nhất quán, hủy, lỗi ghi, PDF gộp thiếu mục và bản chỉnh sửa sạch. Qt PDF và `pdfimages` kiểm tra chữ Việt, hình bị che và chữ không hiển thị. [Kiểm thử cửa sổ](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/qml/ui_tests.cpp) viết tiếp được khi thanh tiến độ xuất đang hiện. |
| M8 | Bản Release trên máy qua 22/22 bộ CTest, 10/10 kiểm tra mực trên GPU, `ink_qmllint`, cài đặt vào thư mục tạm và `--smoke-test`. Trong Docker Ubuntu 24.04 với GCC 14, 22/22 bộ cũng đạt. AppImage qua SHA-256 và thử ghi, mở lại tài liệu trên cả Ubuntu và máy chủ Linux. |

GIO nhận diện tệp mẫu là `application/x-folio` trong thư mục cài tạm.
Chạy AppRun từ AppImage đã giải nén với hai tên tệp tiếng Việt liên tiếp.
Đường dẫn truyền vào được ưu tiên hơn phiên trước. Cả hai bản mẫu giữ
nguyên nội dung sau khi mở.
`desktop-file-validate` lưu ý rằng hai nhóm Office và Education có thể
hiển thị hai mục trong menu. Đã đối chiếu phần khai báo đuôi tệp và kiểu
tài liệu trong mẫu Info.plist. Gói thử giữ số phiên bản nội bộ 0.1.3,
được đặt tên riêng `Folio-dev-0d140ad-x86_64.AppImage`.

## Điều kiện đo Q44–Q45

- Omarchy 4.6.3, Linux 7.3.10-6-omarchy x86-64, Ryzen 7 8840HS,
  RAM 15.272 MiB, SSD Samsung BM9C1 512 GB. GCC 16.2.1, CMake 4.5.1,
  Qt 6.12.1, SQLite 3.54.1, Release.
- Sway với đầu ra Wayland ảo 1180 × 800, 60 Hz, DPR 1. Qt Quick RHI,
  OpenGL 4.6, MSAA 4×, Radeon 780M, Mesa 26.3.1-arch1.3.
- Đo từ đầu `main` tới khung hình viết được hoặc từ khi gửi sự kiện bút
  mô phỏng 200 Hz tới `frameSwapped`. Chưa tính khởi chạy trình nạp AppImage,
  thiết bị số hóa, thời gian trình điều khiển gửi sự kiện và quét màn hình.
- Số CPU cộng thời gian của các luồng. RSS là đỉnh của cả tiến trình,
  gồm Qt, trang đang viết, ảnh, tác vụ nền và các vùng đệm.

### Mở 10 tài liệu và đổi tab

[Mẫu thử](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/benchmarks/documents.h) gồm 10 tệp riêng, mỗi tệp 274.432 byte,
1.000 trang Letter, mỗi trang 1, 501 và 1.000 có một nét 100 mẫu. Ứng dụng mở
ở trang 501, viết, đi qua 20 trang, quay lại rồi đổi tab 30 lần. Các cặp số
dưới đây là trung vị và lớn nhất, đơn vị ms. Lượt nguội dùng thư mục cache
mới. Hệ điều hành vẫn có thể giữ dữ liệu SSD trong RAM.

| Lượt | Khởi động | Mở tệp | Đổi tab | CPU (s) | RSS (MiB) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Tích hợp, nguội | 775,884 | 18,625 / 33,376 | 15,991 / 17,286 | 1,869 | 664,3 |
| Tích hợp, nóng 1 | 320,729 | 19,549 / 27,936 | 15,970 / 18,630 | 1,850 | 653,9 |
| Tích hợp, nóng 2 | 314,224 | 19,585 / 35,568 | 15,851 / 17,013 | 1,859 | 653,8 |
| Mã cuối, nóng | 201,607 | 22,189 / 29,598 | 15,819 / 16,837 | 1,989 | 470,2 |

Cả bốn lượt đều dưới 1.000 ms khi khởi động hoặc mở tệp và 100 ms khi đổi tab.
Sau 30 lần đổi tab, ba lượt đầu ghi nhận 69–71 lượt giải mã, 14 mục đệm
(257.407.790 byte, khoảng 245,5 MiB). Lượt cuối có 90 lượt giải mã, 7 mục
đệm (202.034.990 byte) và 4.360 byte Undo. Hai vùng đều dưới
256 MiB và trở về 0 khi đóng hết tài liệu. Ảnh nền trang đang viết dùng riêng
32.350.000 byte. Kết quả chỉ đại diện cho mẫu ít mực này.

### Viết lại sau khi nghỉ

Mỗi hàng có 18 lần chạm đầu, chia đều cho Calligraphy, Pen và Highlighter.
Mỗi bút nghỉ 1, 2, 5, 5, 2, 1 giây. Mỗi nét gồm 100 mẫu. Bảng ghi lần chạm
đầu chậm nhất ở từng khoảng nghỉ, P99 lớn nhất của các nét và khoảng cách
lớn nhất giữa hai khung hình cập nhật mực, đơn vị ms.

| Tải nền | 1 s | 2 s | 5 s | P99 | Khoảng cách | CPU (s) | RSS (MiB) |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Chỉ tự lưu | 4,177 | 3,530 | 2,250 | 16,906 | 18,595 | 1,571 | 247,3 |
| Xuất PDF | 5,839 | 4,227 | 3,079 | 16,832 | 19,100 | 59,652 | 403,6 |
| Sao lưu | 4,235 | 2,695 | 3,523 | 16,500 | 19,389 | 59,384 | 248,8 |
| Xuất và sao lưu | 5,065 | 4,193 | 2,501 | 16,879 | 19,348 | 117,722 | 397,4 |
| Xuất và sao lưu, mã cuối | 4,757 | 3,205 | 3,346 | 16,598 | 17,271 | 117,655 | 397,6 |

Toàn bộ 72 lần ở lượt tích hợp và 18 lần đo lại đồng thời hai tác vụ ở
mã cuối đạt ngưỡng 33,3 ms cho chạm đầu và P99, 50 ms cho khoảng cách
cập nhật. Để có tải liên tục, chương trình lặp xuất
tệp đang viết và sao lưu bộ 10 tệp trong suốt phép đo. CPU ở đây phản ánh
tải thử kéo dài khoảng một phút. Khi dùng bình thường các tác vụ kết thúc
sau mỗi đợt. Trong lượt chỉ sao lưu có một lần biên dịch nhỏ ở ưu tiên thấp.

### Đối chiếu các bài có từ v0.1.3

Mỗi hàng dưới đây lấy từ một lần chạy. Ba cột thời gian đầu là giá trị
lớn nhất tính theo ms. Bộ mặc định có 20 ca, gồm trang dày 1.000 nét,
thước, tô sáng, cắt nét và giấy A0. `--resume-ui` dùng thư viện cũ,
12 lần viết lại sau 1 hoặc 2 giây trên cửa sổ đầy đủ.

| Mã và bộ đo | Chạm đầu | P99 | Khoảng cách | CPU (s) | RSS (MiB) |
| --- | ---: | ---: | ---: | ---: | ---: |
| v0.1.3, mặc định | 32,521 | 30,398 | 32,521 | 8,728 | 572,7 |
| Tích hợp, mặc định | 47,236 | 28,098 | 47,236 | 10,899 | 583,9 |
| Mã cuối, mặc định | 37,292 | 17,759 | 37,292 | 9,121 | 528,2 |
| v0.1.3, `--resume-ui` | 4,783 | 17,031 | 17,377 | 5,686 | 230,1 |
| Mã cuối, `--resume-ui` | 4,444 | 16,885 | 17,496 | 5,793 | 264,4 |

Sau khi bỏ mã hóa PNG cho trang trắng cũ, CPU của bộ mặc định giảm so
với lượt tích hợp, vẫn cao hơn v0.1.3 khoảng 4,5%. RSS giảm 44,5 MiB ở
bộ này và tăng 34,3 MiB ở `--resume-ui`. Chưa đủ lượt để kết luận về
mức sử dụng thông thường.

**Cần theo dõi thước kẻ.** Chạm đầu trên trang dày ở ca `ruler` mất
29,057 ms trên v0.1.3, 47,236 ms khi tích hợp và 37,292 ms ở mã cuối.
Ca này đạt ngưỡng P99 và khoảng cách khung hình. Riêng chạm đầu vẫn
vượt 33,3 ms nếu áp cùng tiêu chí với các bài viết lại sau khi nghỉ.

## Cách chạy lại

Dùng [hướng dẫn dựng và kiểm tra](../NATIVE.md#verify-the-build) với bộ
thiết lập riêng, thư mục tạm và cửa sổ hiển thị trên GPU. Chạy lần lượt
trên cùng máy, tránh chạy đồng thời với biên dịch.

```sh
export QSG_INFO=1 QT_FORCE_STDERR_LOGGING=1 QSG_RHI_BACKEND=opengl
./out/app/ink-tests
./out/app/ink-benchmark
./out/app/ink-benchmark --resume-ui
./out/app/ink-benchmark --documents
./out/app/ink-benchmark --resume-documents
./out/app/ink-benchmark --resume-documents --export
./out/app/ink-benchmark --resume-documents --backup
./out/app/ink-benchmark --resume-documents --export --backup
```

[v0.1.3](measurements/linux-v013.txt) hỗ trợ hai lệnh benchmark đầu.
[Lượt tích hợp](measurements/linux-development.txt) dùng bộ đo bổ sung ở
`2a9dec5`, trước khi sửa việc mã hóa trang trắng và vòng lặp tính chiều rộng
thanh bên. [Lượt cuối](measurements/linux-final.txt) dùng mã `0d140ad`.
Các tệp lưu số đo từng ca, đã bỏ thông báo khởi tạo Qt.

## Giới hạn trước khi phát hành

- Chạy [workflow desktop](../../.github/workflows/desktop.yml) cho Linux
  x86-64 và Windows x64. Mở, sửa rồi chuyển cùng tệp mẫu qua từng máy.
  Kiểm tra liên kết mở tệp và thùng rác thực tế trên từng hệ điều hành.
- Thử bút thật, rút USB trong lúc ghi, thu hồi quyền ở hệ điều hành và
  trường hợp cả ổ nguồn lẫn ổ phục hồi đều hết chỗ. Khi mất ổ, bản cứu
  chỉ giữ trang đang sửa. Nối lại ổ để đọc các trang còn lại.
- Khi Undo sau khi chuyển trang, Folio khôi phục nguồn và giữ bản ở đích
  để bảo vệ các chỉnh sửa về sau. Chia nhỏ lựa chọn vượt ngân sách Undo.
  Kiểm tra riêng việc di chuyển giữa hai ổ và tốc độ xem trước khi xuất
  cây thư mục lớn. Liệt kê đầu vào và tạo bản xem trước có thể giữ giao diện
  bận trước khi bắt đầu xuất nền.
- Giữ nguyên thư viện cũ. v0.1.3 không đọc được các chỉnh sửa trong `.folio`.
  Khi chia sẻ tệp sửa được, người nhận vẫn có thể di chuyển lớp che bên trên.
