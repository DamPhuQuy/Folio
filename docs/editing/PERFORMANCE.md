# Folio v0.4.0 · Đối chứng OpenGL trên Linux

Các phép đo [V33–V37](VERIFICATION.md#ma-trận-v01v40) dùng ngưỡng đã chốt trong [Q38–Q41](SPEC.md). Xem [các lệnh chạy](../NATIVE.md#editing-benchmarks) trước khi thử trên một phiên đồ họa riêng. Các ca clipboard thay nội dung đang sao chép.

## Kết quả RC11 · 31/12/2026

**RC11 `62a2f90` đạt 4.828/4.828 phép kiểm tra trong 290 lượt hoàn chỉnh.** Toàn bộ đợt `rc11` gồm 472 tiến trình, 541.920 mẫu và 20 kịch bản. Mỗi phép kiểm tra là một chuỗi thao tác có nhiều mẫu hoặc một hành động được tính thời gian. [Lượt dở dang](#các-lượt-chưa-hoàn-tất-khi-đo-rc11) và [thử tải 30 phút](#v37--30-phút-trên-10-tab) được ghi riêng.

| Phạm vi | Lượt chạy | Mẫu | Số phép đạt | Số phép trượt |
| --- | ---: | ---: | ---: | ---: |
| 11 kịch bản chung trên v0.3.1 | 182 | 252.360 | 3.429 | 523 |
| 11 kịch bản chung trên RC11 | 182 | 252.360 | 3.952 | 0 |
| 9 kịch bản chỉnh sửa riêng của RC11 | 108 | 37.200 | 876 | 0 |

Trong 523 lần trượt ở v0.3.1 có 504 chuỗi khi ứng dụng khác đọc clipboard, 14 lần chạm sang trang bên, hai nét ngắn và ba lần chuyển tab. Cả hai bản đều có kết quả Wayland cho mọi mẫu. Trong 95.812 khung Qt gửi có mẫu mới trên RC11, Wayland trình chiếu 94.308 khung và bỏ qua 1.504 khung trung gian.

| Chỉ số RC11 trong các lượt chuẩn | Cao nhất | Ngưỡng |
| --- | ---: | ---: |
| Khởi động tới khi viết được, 34 lượt nguội | 391,145 ms | 1.000 ms |
| Khởi động tới khi viết được, 194 lượt nóng | 418,555 ms | 1.000 ms |
| Chạm đầu khi viết | 26,339 ms | 33,3 ms |
| P99 của từng chuỗi viết | 24,215 ms | 33,3 ms |
| Khoảng giữa các cập nhật khi viết | 28,284 ms | 50 ms |
| Bộ đệm trang và ảnh thu nhỏ | 209.964.736 byte | 268.435.456 byte |
| Undo và Redo | 262.720.256 byte | 268.435.456 byte |

Thời gian viết trong bảng tính đến lúc Qt gửi khung. Nếu tính đến lúc Wayland báo trình chiếu, P99 cao nhất của một chuỗi viết trên RC11 là 35,887 ms. Hai mốc này đều chưa đo được độ trễ từ tiếp xúc bút thật đến lúc điểm ảnh trên màn hình phát sáng.

## Phương pháp

- Máy Ryzen 7 8840HS, Radeon 780M, Linux 7.3.11-2-omarchy, Mesa 26.3.1, OpenGL 4.6, MSAA 4×. Chế độ nguồn balanced, bộ điều tốc powersave. Xác minh tên trình dựng của Qt và thời gian `drm-engine-gfx` tăng trên thiết bị PCI `0000:03:00.0` của chính tiến trình.
- Sway chạy riêng với đầu ra ảo 60 Hz, DPR 1. Đặt cả đầu ra và cửa sổ thành 1180 × 800 hoặc 3840 × 2160. GPU là phần cứng thật. Tín hiệu Wayland cho biết lúc trình tổng hợp ghi nhận khung. Cần thiết bị đo ngoài để xác định độ trễ từ đầu bút thật tới ánh sáng màn hình.
- Hai bản Release dùng Qt 6.12.1, GCC 16.2.1 và `-O3 -DNDEBUG -std=c++26`. Đối chứng là mã ứng dụng v0.3.1 (`219e9f3`). Liên kết cùng bộ đo vào thư viện của từng bản, bỏ các ca chỉ có ở v0.4.0 khi dựng đối chứng. Mỗi lượt khởi động tiến trình mới với dữ liệu và cấu hình tạm. Hai bản có bộ đệm Qt và Mesa riêng cho từng kích thước và kịch bản. Nguội là thư mục bộ đệm trống, chưa xóa bộ đệm tệp của Linux.
- Gửi sự kiện bút mô phỏng theo lịch 200 Hz. Đếm cả thời gian gửi trễ, kể cả khi luồng giao diện bị chặn. Tính từ lịch gửi đến `frameSwapped` đầu tiên đã đồng bộ mẫu. Đo khoảng dài nhất giữa hai lần cập nhật, gồm cả lần đầu sau nghỉ. Đếm số khung riêng với số mẫu vì một khung có thể chứa nhiều mẫu.
- Với Wayland, nếu compositor bỏ một khung và khung tiếp theo còn mang mẫu đó, lấy thời điểm của khung được trình chiếu. Ghi riêng số lần bỏ khung và phản hồi thiếu. Đánh giá ngưỡng theo mốc Qt. Giữ lượt có kết quả bất lợi.
- Tính lại từ nhật ký microgiây. Trung vị lấy trung bình hai phần tử giữa nếu số mẫu chẵn. P95 và P99 lấy hạng làm tròn lên. Kiểm tra từng chuỗi theo ngưỡng trước khi gộp số liệu. Với hành động đơn như Copy, một lần thực hiện là một mẫu.
- Đảo thứ tự hai phiên bản giữa các cặp. Dùng cùng bộ Natural mặc định và 400 mẫu mỗi bút. Tính [trung vị phần trăm thay đổi CPU theo cặp](../settings/PERFORMANCE.md#quy-trình-so-sánh-đề-xuất) cho từng bút. Tách các lượt có xuất PDF và sao lưu vì khối lượng công việc nền có thể khác nhau.
- Trong hồ sơ trống có cảnh báo `QFSFileEngine::open: No file name specified`. Đã tái hiện khi chỉ khởi tạo `QGuiApplication`. Ngăn xếp dừng ở `ConfigManager::loadFromPath` của trình cắm giao diện `qt6engine` trên máy. Giữ nguyên môi trường này cho cả hai bản.

### V33 · Đọc số liệu

Mỗi dòng trong [nhật ký lượt chạy](measurements/m7/runs.tsv) ứng với một tiến trình hoàn chỉnh. Ghép theo đợt (`series`), kích thước, kịch bản, bản, trạng thái bộ đệm và số thứ tự. [Danh mục bản dựng](measurements/m7/builds.tsv) liên kết đợt với mã cây Git của thư mục `app` và SHA-256 của bộ đo. Đối chứng v0.3.1 mang tên `stable`. `new` là ứng viên ở từng đợt.

[Bảng tổng hợp](measurements/m7/summary.tsv) tách từng bút và hành động. `p99` lấy trên các mẫu đã gộp, `worst_p99` là giá trị cao nhất trong các P99 tính riêng từng chuỗi. Đối chiếu [các lần trượt](measurements/m7/misses.tsv) và [phản hồi Wayland thiếu](measurements/m7/incomplete.tsv) trước khi đọc trung vị. Nhật ký gốc lưu cục bộ ở `out/editing-next/gpu` cùng mã kiểm tra trong bảng lượt chạy. Các phép đo có gắn thêm công cụ chẩn đoán được ghi riêng bên dưới.

## V34 · Chỉnh sửa và viết tiếp sau khi dán

**RC11 `62a2f90` đạt 108/108 lượt**, gồm 9 kịch bản, mỗi kịch bản chạy 1 lần nguội và 5 lần nóng ở từng kích thước. Cả `a1e415b` và RC8 `42f157b` đã đạt 108/108. RC10 trượt hai lần khi tô sáng ở 4K, xem [phân tích nguyên nhân](#tô-sáng-sau-khi-dán-ở-rc10). Không có đối chứng cho thao tác dán và xoay nhóm trên v0.3.1. Mỗi nét có 200 mẫu. Phóng trang vừa vùng làm việc, tỷ lệ 0,637137 ở 1180 × 800 và 1,85414 ở 3840 × 2160.

Bảng ghi giá trị xấu nhất trong sáu lượt chuẩn cho mỗi ô, đơn vị ms. Hai cột nhả bút tính tới khung hoàn chỉnh sau khi bỏ bản xem trước. Thời gian Copy gồm tạo bản sửa được trong Folio và cung cấp PNG trên clipboard. Bài thử đọc PNG từ ứng dụng khác khi đang viết được báo riêng ở V35.

| Số nét | Cửa sổ | Chọn | Copy | Paste | Kéo P99 | Xoay P99 | Nhả sau kéo | Nhả sau xoay |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1.000 | 1180 × 800 | 6,881 | 35,701 | 27,361 | 17,563 | 17,527 | 37,331 | 35,584 |
| 1.000 | 3840 × 2160 | 7,815 | 36,772 | 30,711 | 17,396 | 17,455 | 39,085 | 34,864 |
| 5.000 | 1180 × 800 | 7,257 | 96,968 | 108,845 | 17,706 | 17,495 | 125,211 | 155,002 |
| 5.000 | 3840 × 2160 | 8,676 | 102,326 | 123,087 | 17,357 | 17,413 | 140,091 | 148,751 |
| 10.000 | 1180 × 800 | 6,832 | 178,690 | 208,385 | 17,853 | 18,143 | 237,818 | 249,662 |
| 10.000 | 3840 × 2160 | 7,277 | 165,994 | 207,971 | 17,604 | 19,064 | 247,397 | 257,094 |

- Thêm một chấm cố định vào trang đích rồi dán 5.000 nét. P99 kéo và xoay cao nhất là 18,059 và 17,850 ms. Khi dịch các nét chồng và đổi lực nhấn, hai số đo là 18,100 và 17,366 ms.
- Dán 1.000 nét cùng ảnh 2.800 × 1.800 và chữ tiếng Việt. P99 kéo cao nhất là 17,739 ms, nhả sau kéo 46,948 ms. Đã xác nhận khóa xoay cả nhóm.
- Trong 36 lượt viết ngay sau khi dán, cả ba bút đều đạt, tổng cộng 108 chuỗi. Chạm đầu chậm nhất 26,339 ms, P99 cao nhất 24,215 ms, khoảng cập nhật dài nhất 28,284 ms. Riêng Highlighter ở 4K, P99 tệ nhất sau 5.000 nét là 19,782 ms và lần chạm đầu chậm nhất sau 10.000 nét là 25,685 ms.
- Đã đọc lại và kiểm tra 103.200.000 mẫu sau khi dán, tính cả các lần lặp. Có 24 lần thử thêm 10.000 nét vào chính trang nguồn vượt ngân sách. Tất cả bị từ chối trong tối đa 38,200 ms, số đối tượng, lịch sử và trạng thái sửa giữ nguyên. Các lần từ chối tách khỏi thời gian dán thành công.

### Thời gian Cut và kiểm tra bản phục hồi

Phép đo bổ sung dùng thư viện ứng dụng RC10 `1d3b57a`. Thay phần sau khi chọn Box trong bộ đo bằng lệnh Cut, tính tới lúc Qt gửi khung đã xóa nhóm. Cut tạo PNG, ghi và đọc lại bản phục hồi rồi mới thay đổi nguồn. [Mỗi ô có sáu lượt](measurements/m7/cut.tsv), gồm một lượt nguội. Bảng ghi trung vị và chậm nhất bằng ms. Với sáu lượt, P95 và P99 đều bằng giá trị cao nhất. Q39 không quy định ngưỡng riêng cho Cut.

| Số nét | 1180 × 800 | 3840 × 2160 | Dung lượng bản phục hồi |
| ---: | ---: | ---: | ---: |
| 1.000 | 108,124 / 124,671 | 112,572 / 137,323 | 8.245.248 byte |
| 5.000 | 267,888 / 302,692 | 288,117 / 307,798 | 41.103.360 byte |
| 10.000 | 488,636 / 560,476 | 498,575 / 532,076 | 82.173.952 byte |

Sau mỗi lần cắt, lưu lại và xác nhận trang nguồn trống. Đọc mốc trong `History/Cuts` rồi Undo một lần, lưu và đọc lại nguồn. Cả 36 lượt đều khớp dữ liệu gốc trên clipboard nội bộ, trong mốc trước Cut và trong sổ sau Undo. Đã đối chiếu tổng cộng 38.400.000 mẫu gốc. Khi cắt cả trang 10.000 nét, người dùng có thể phải đợi hơn nửa giây.

## V35 · Viết sau nghỉ và khi đang làm việc khác

Mỗi hàng có 252 chuỗi cho mỗi bản, gồm hai kích thước cửa sổ, một lượt nguội và sáu lượt nóng mỗi kích thước. Mỗi lượt viết 18 chuỗi bằng Calligraphy, Pen và Highlighter, nghỉ 1, 2 hoặc 5 giây. Cả sáu ca đều bật tự lưu. Các cột thời gian lấy giá trị xấu nhất của từng chuỗi, đơn vị ms. Ngưỡng 33,3 ms áp dụng cho lần chạm đầu và P99 ở Qt. Cột Wayland ghi riêng để thấy thời gian tới lúc trình chiếu.

| Tác vụ thêm | Trượt v0.3.1 | Trượt RC11 | Chạm đầu RC11 | P99 Qt v0.3.1 | P99 Qt RC11 | Khoảng cập nhật RC11 | P99 Wayland RC11 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Không | 0 | 0 | 6,402 | 17,881 | 18,690 | 18,256 | 33,059 |
| Xuất PDF | 0 | 0 | 5,720 | 17,220 | 18,190 | 20,838 | 32,866 |
| Sao lưu | 0 | 0 | 4,386 | 16,918 | 18,066 | 20,202 | 32,985 |
| Xuất PDF và sao lưu | 0 | 0 | 5,029 | 16,951 | 17,947 | 18,458 | 32,842 |
| Đọc clipboard | 252 | 0 | 5,521 | 166,126 | 18,393 | 19,007 | 33,153 |
| Đọc clipboard, xuất PDF và sao lưu | 252 | 0 | 6,113 | 179,566 | 18,116 | 18,176 | 32,887 |

**RC11 đạt 1.512/1.512 chuỗi trong các lượt hoàn chỉnh.** Trong hai ca có ứng dụng khác đọc clipboard, cả hai bản đều gửi đúng 504/504 ảnh PNG. v0.3.1 trượt cả 504 chuỗi, lần chạm đầu chậm nhất mất 178,482 ms. Trên RC11, chạm đầu chậm nhất ở hai ca đó mất 6,113 ms.

Trong bốn ca không đọc clipboard, cả hai bản đều đạt. P99 cao nhất của RC11 cao hơn đối chứng từ 0,809 đến 1,148 ms tùy ca. Khối lượng nền khác nhau. RC11 xử lý 2.757.088 trang PDF và 291.926 lượt sao lưu, v0.3.1 xử lý 2.686.913 trang PDF và 296.668 lượt sao lưu. Xem riêng [những lượt xuất PDF chưa hoàn chỉnh](#các-lượt-chưa-hoàn-tất-khi-đo-rc11).

**Trang dày.** Với `--stress`, mỗi bản đạt cả 42 chuỗi. Chạm đầu chậm nhất ở RC11 là 23,681 ms. Với `--dense` trên trang 5.000 nét, RC11 đạt 224/224 chuỗi, v0.3.1 đạt 210/224. Cả 14 lần trượt đều xảy ra khi chạm sang trang bên sau 65 ms. Ở v0.3.1, cả 28 lần chạm sang trang bên sau 65 ms đều còn thay đổi chưa ghi. Ở RC11, cả 28 lần đều đã lưu xong. Tính cả 1, 2 và 5 giây nghỉ, chạm sang trang kế chậm nhất ở RC11 là 22,094 ms ở 1180 × 800 và 19,595 ms ở 4K.

**Nét ngắn.** RC11 đạt 1.428/1.428 nét, mỗi loạt 42 nét. v0.3.1 trượt hai lần, mỗi kích thước một lần. Sau mỗi loạt, bộ đo lưu, đóng và đọc lại đúng 5.042 nét. RC11 ghi ba lần mỗi loạt, v0.3.1 ghi hai lần. P99 xấu nhất ở RC11 là 19,727 ms, ở v0.3.1 là 52,909 ms.

## V36 · CPU và bộ nhớ

Đo Natural với 11 cặp ở mỗi kích thước cửa sổ. Mỗi bản đạt 66/66 chuỗi khi tính cả lượt nguội. Bảng ghi trung vị thay đổi CPU của [10 cặp nóng](measurements/m7/cpu.tsv). Cột cuối dùng [16 cặp nóng](measurements/m7/burst.tsv) riêng của `--burst`, gồm cả thời gian xử lý trong các khoảng nghỉ 65 ms và tự lưu trước khung cuối. Mức tăng cho phép là 5%.

| Cửa sổ | Calligraphy | Pen | Highlighter | Tổng ba bút | 42 nét ngắn |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1180 × 800 | −6,066% | −4,645% | −6,947% | −5,987% | −0,8814% |
| 3840 × 2160 | −9,483% | −6,059% | −13,785% | −9,417% | −0,8722% |

**Mười tab, mỗi sổ 1.000 trang.** Ở RC11, 140 lần mở sổ mất tối đa 120,535 ms và 420 lần chuyển tab mất tối đa 18,932 ms. Ở v0.3.1, ba lần đổi tab vượt 100 ms, chậm nhất 233,885 ms. Cả hai bản dùng tối đa 209.964.736 byte cho trang và ảnh thu nhỏ. Xem thêm [bộ nhớ khi ghi liên tục và sau khi đóng sổ](#v37--30-phút-trên-10-tab).

## Những thay đổi đã đo riêng khi phát triển

### Lượt thăm dò

Trong 12 tiến trình đầu chạy nguội, mỗi bản có hai chuỗi vượt ngưỡng. Ở v0.3.1, lần chạm đầu trên trang dày mất 76,630 ms ở 1180 × 800 và khoảng cập nhật ở 4K lên đến 57,882 ms. Ở bản đang phát triển, khoảng cập nhật ở 4K lên đến 82,048 ms khi tô sáng và 195,298 ms trên trang dày. Riêng lần cuối có 195,232 ms ở bước đổi bộ đệm. Chưa xác định được nguyên nhân của từng lần trượt. Giữ đợt này riêng vì thiếu mã cây nguồn trong nhật ký và chưa có lượt nóng.

### Clipboard và nhóm đã dán

**Clipboard Wayland.** Chạy `wl-paste` khi viết sau nghỉ và kiểm tra điểm ảnh ở bên nhận. Cùng một cửa sổ 1180 × 800, mỗi lần chạy có 18 chuỗi. Bảng ghi giá trị lớn nhất theo chuỗi, đơn vị ms.

| Cách đưa ảnh cả trang lên clipboard | Trượt | P99 | Chạm đầu | Khoảng cập nhật |
| --- | ---: | ---: | ---: | ---: |
| Trước khi sửa | 18/18 | 190,275 | 188,689 | 188,689 |
| Có sẵn PNG nhưng vẫn kèm ảnh để Qt mã hóa | 18/18 | 384,250 | 376,524 | 376,524 |
| Chỉ đưa PNG đã mã hóa lên Wayland | 0/18 | 17,304 | 3,420 | 18,829 |

Qt Wayland có thể mã hóa lại ảnh trên luồng giao diện. [Đường sao chép cả trang](../../app/src/sheet/output/output.cpp) hiện chuẩn bị PNG ở luồng nền. Các nền tảng khác vẫn nhận thêm dữ liệu ảnh qua Qt.

**Kéo nhóm đã dán.** Một lượt ở 1180 × 800 với 5.000 nét trên trang có sẵn một chấm cố định. P99 kéo và xoay lần lượt là 258,480 và 108,666 ms. Khi [tách lớp giấy và dùng lại lớp mực của nhóm](../../app/src/canvas/render/scene.cpp), hai số đo còn 17,187 và 16,379 ms. Sau khi nhả, Folio dựng lại hình học hoàn chỉnh. Kiểm tra chấm đứng yên, màu, lực nhấn, độ rộng, vị trí và Undo/Redo riêng với thời gian xem trước.

Đây là các lượt chẩn đoán trong quá trình sửa. Đợt đối chứng giữa hai phiên bản có nhật ký riêng.

### Đổi tab ở 4K

Ở đợt đầu, cả v0.3.1 và ứng viên `f94deba` trượt một lần trong 210 lần đổi tab ở 4K. Hai giá trị lần lượt là 107,995 và 102,403 ms, vượt mục tiêu 100 ms. Bộ đo lúc đó mở trực tiếp tài liệu, giống lúc truyền tệp qua dòng lệnh. Khi mở Folio từ cửa sổ chính, ứng dụng còn lưu tên sổ cho lần chạy sau. Đã bổ sung phiên chính tạm vào cả hai phía của phép so sánh.

Mỗi tiến trình mở 10 tài liệu 1.000 trang, cuộn qua 20 trang rồi quay lại trang 501 và chuyển tab 30 lần. Mỗi đợt dưới đây có 19 cặp, gồm một cặp nguội. Cột thời gian tính bằng ms cho tất cả thao tác. So sánh trong cùng đợt vì tải đọc ghi khác nhau giữa các đợt.

| Đợt | Mã ứng dụng | Lượt quá 100 ms | Trung vị | P95 | P99 | Chậm nhất |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| tabs1 | `f94deba` | 28/570 | 28,428 | 99,941 | 155,836 | 164,817 |
| tabs1 | Bỏ ghi trùng | 43/570 | 46,775 | 111,677 | 158,384 | 256,849 |
| tabs2 | `f94deba` | 7/570 | 27,769 | 73,880 | 102,308 | 138,377 |
| tabs2 | Bỏ ghi trùng và gộp cập nhật khi đổi tab | 0/570 | 15,712 | 17,165 | 49,359 | 98,910 |

Trong 450 lần chẩn đoán sau bước bỏ ghi trùng, có 32 lần trượt. Lần chậm nhất mất 274,926 ms, trong đó 261,273 ms nằm giữa lúc khôi phục vị trí và cập nhật xong sổ gần đây. [Bản sửa](../../app/src/sheet/session/documents.cpp) vẫn lưu nội dung và vị trí trước khi rời tab. Khi chuyển liên tục qua các sổ đã mở, Folio chờ khoảng 250 ms và đợi nhấc bút để cập nhật danh sách gần đây cho sổ cuối. Nếu tiến trình dừng đột ngột trong khoảng chờ, tên sổ mở khi khởi động có thể vẫn là sổ trước. [Kiểm thử](../../app/tests/sheet/documents_tests.cpp) xác nhận sổ nguồn đã lưu, đóng bình thường cập nhật ngay và Save As giữ tên đích mới.

### Chuyển trang khi đang chờ lưu

Ở 50% thu phóng, trang trên có 5.000 nét, mỗi nét 200 mẫu. Trang dưới trống lúc đầu. Mỗi bản chạy bảy lượt ở mỗi kích thước với Pen và Highlighter. Sau nghỉ 1, 2 hoặc 5 giây, cả v0.3.1 và `a1e415b` đều đạt 168/168 chuỗi. Viết tiếp trên cùng trang sau 65 ms đều đạt 28/28. [Khoảng 65 ms](../settings/PERFORMANCE.md) là ca chẩn đoán thêm. Bảng tách riêng lần chạm sang trang bên cạnh sau 65 ms.

| Bản | Cửa sổ | Trượt | Trung vị xử lý sự kiện (ms) | Chạm đầu chậm nhất (ms) | P99 cao nhất theo chuỗi (ms) | Khoảng cập nhật dài nhất (ms) |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| v0.3.1 | 1180 × 800 | 9/14 | 27,202 | 43,710 | 40,718 | 43,710 |
| v0.3.1 | 3840 × 2160 | 12/14 | 30,563 | 42,865 | 41,481 | 42,865 |
| `a1e415b` | 1180 × 800 | 8/14 | 29,175 | 61,717 | 61,717 | 61,717 |
| `a1e415b` | 3840 × 2160 | 9/14 | 27,578 | 58,840 | 58,840 | 58,840 |

Trong cả 28 lần chạm sang trang bên cạnh ở `a1e415b`, trang nguồn chưa lưu xong. [Hàm chuyển trang](../../app/src/sheet/pages/document_pages.cpp) chờ lưu thành công trước khi nạp trang đích. Đo riêng thời gian SQLite thực hiện `COMMIT` trong tiến trình thử ở 1180 × 800. Với tệp tạm trên Btrfs, hai lần ghi mất 14,413 và 17,260 ms trong tổng thời gian xử lý sự kiện 20,400 và 21,845 ms. Đặt riêng tệp thử trên tmpfs, các số tương ứng còn 0,055 và 0,070 ms trong 5,550 và 4,451 ms. Giữ tệp trên Btrfs cho các lượt đối chứng.

### Tần suất lưu khi viết nhiều nét ngắn

Thử yêu cầu lưu nền sau 25 ms khi cùng nhìn thấy hai trang. Cả 32 chuỗi thăm dò trên hai kích thước đều đạt, nhưng mỗi nét ngắn lại phát sinh một lần ghi. Ở 1180 × 800, viết 42 nét Pen, mỗi nét 20 mẫu, nghỉ 65 ms giữa các nét. Trong bốn cặp đầu, số lần ghi tăng từ 2 lên 42. Trung vị thay đổi CPU của ba cặp sau là +71,997%. Có một lần chạm mất 41,514 ms. Đã bỏ phương án lưu sớm sau mỗi nét.

[Bản gộp](../../app/src/sheet/session/autosave.cpp) chỉ yêu cầu lưu sớm ở đầu đợt viết. Các lần sửa cách nhau dưới 350 ms dùng chung lịch lưu định kỳ và lưu khi nghỉ 700 ms. Giữ kiểm tra bút đã nhấc, phiên bản trên đĩa và cơ chế phục hồi khi ghi lỗi. Nếu chuyển trang khi còn thay đổi, Folio vẫn phải chờ ghi xong.

Khi gộp, số lần ghi cho 42 nét còn 3. Ở bảy cặp thăm dò, cả 294 nét của bản gộp đều đạt độ trễ, trung vị CPU tăng 7,952% ở sáu cặp sau. Đã thử tiếp ba bản theo đủ sáu thứ tự, hai vòng mỗi kích thước sau lượt đầu. Bản dùng lịch cũ và bản gộp dùng cùng mã, chỉ thay phần tự lưu. Các đợt này tính cả 65 ms nghỉ cuối và lệnh lưu tường minh.

| Cửa sổ | CPU bản gộp so với v0.3.1 | CPU bản gộp so với lịch cũ | Trượt độ trễ trên v0.3.1 | Trượt khi dùng lịch cũ | Trượt trên bản gộp |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1180 × 800 | +6,440% | +2,220% | 0/546 | 1/546 | 0/546 |
| 3840 × 2160 | +2,860% | +2,599% | 0/546 | 2/546 | 0/546 |

Lượt thăm dò chuyển trang sau khi gộp đạt 31/32 chuỗi. Ở 4K, lần chạm sang trang kế sau 5 giây mất 22,408 ms nhưng P99 của chuỗi là 37,946 ms. Tại mẫu 35, phần chuẩn bị khung mất 29,162 ms.

Đo riêng CPU từng luồng ở 1180 × 800 cho đến khung cuối theo Q40, tách lệnh lưu sau cùng. Trong sáu bộ sau lượt đầu, CPU bản gộp tăng 3,378% so với v0.3.1. Luồng giao diện tăng 11,8 ms theo trung vị chênh lệch từng cặp. Kể cả lượt đầu, v0.3.1 trượt 4/294 nét, bản dùng lịch cũ 2/294 và bản gộp 2/294. Mẫu chậm nhất của bản gộp mất 236,761 ms, gồm 235,923 ms trễ trước khi gửi sự kiện. Chưa xác định nguyên nhân. Đã bỏ thông báo trạng thái trùng khi trang đang chờ lưu và tránh kiểm tra clipboard mỗi lần nhấc bút khi nút Paste đang ẩn.

### Kiểm tra lại bằng bộ đo tích hợp

Mã `7b8de3f` bổ sung [`--burst`](../NATIVE.md#measuring-input-latency). Đo từ trước nét đầu tới khung cuối, sau đó lưu, mở lại và đối chiếu 5.042 nét. Có 17 cặp mỗi kích thước. Cả 68 tiến trình đều đọc lại đúng nội dung, đủ 57.120 mẫu đầu vào và đủ phản hồi Wayland. Tính trung vị CPU riêng ở 16 cặp nóng. Số lượt vượt độ trễ tính cả lượt nguội.

| Cửa sổ | CPU so với v0.3.1 | Trượt ở v0.3.1 | Trượt ở `7b8de3f` | P99 xấu nhất ở `7b8de3f` (ms) |
| --- | ---: | ---: | ---: | ---: |
| 1180 × 800 | +5,0222% | 1/714 | 0/714 | 31,791 |
| 3840 × 2160 | +2,6653% | 7/714 | 5/714 | 85,935 |

Ở 1180 × 800, CPU vượt ngưỡng 5%. Ở 4K có cả lần chờ yêu cầu cập nhật 57,910 ms và lần mất 58,902 ms ở bước đổi bộ đệm. Cuối đợt, có tiến trình đối chứng dùng 1,380 giây CPU trong hơn 34 giây thực. Chỉ số áp lực I/O của Linux trong 60 giây đạt 46,58% ở mức `some`. Chỉ số này đo toàn máy. Chưa thể gán từng lần trượt cho một tiến trình khác.

Trong đợt thăm dò riêng `workload`, mỗi kích thước có một cặp nguội. Cả hai bản đều đạt 35/36 chuỗi viết tiếp nếu chỉ có tự lưu. Khi ứng dụng khác đọc PNG, v0.3.1 trượt cả 36 chuỗi và `7b8de3f` đạt cả 36. Kết quả tương tự khi chạy thêm xuất PDF và sao lưu. Ở tải kết hợp, P99 xấu nhất của ứng viên là 16,726 ms. Đã đối chiếu đầy đủ 72 ảnh nhận từ ứng viên.

### Yêu cầu vẽ cuối trên Wayland

[Ca hồi quy](../../app/tests/canvas/ink_tests.cpp) giữ lại yêu cầu cập nhật đầu tiên của cửa sổ khi vẽ nét ngắn. Trước khi sửa, cả ba lượt đều hết thời gian chờ khung hình. [Khi nhận mẫu bút](../../app/src/canvas/input/gesture.cpp), Folio bắt đầu tính giờ từ lúc có mực chưa đồng bộ. Sau khoảng 20 ms, nếu cửa sổ vẫn hiển thị và Qt chưa lấy dữ liệu, [canvas](../../app/src/canvas/canvas.cpp) gửi lại một yêu cầu cập nhật. Cả ba lượt sau sửa đều thấy khung hình và viết tiếp được. Cách xử lý này không rút ngắn thời gian đợi khi luồng giao diện đang bị chặn hoặc khi driver đã bắt đầu đổi bộ đệm.

Đồng thời, mục Paste trong Insert chỉ theo dõi trạng thái bút khi menu mở. Khi tự lưu, Folio đếm dung lượng của nét thường đã kiểm tra và chưa đổi trước khi dựng mô tả đối tượng. [Kiểm thử lưu từng phần](../../app/tests/document/document_tests.cpp) xác nhận từ chối nét thiếu mẫu và không ghi lại các hàng nguyên vẹn.

### Khi tẩy ngay sau nét cuối

Ở `7c77bc3`, cả 14 lượt `--stress` đều có đủ 1.700 mẫu tới Qt. Wayland thiếu mốc trình chiếu của tổng cộng 40 mẫu ở cuối `dense-short`. Khung cuối bị thay trước khi trình chiếu. Bộ đo dừng đối chiếu khi chuyển từ viết sang tẩy, vì nội dung đã đổi. Giữ nguyên trạng thái thiếu bằng chứng cho các lượt này.

Nhật ký chẩn đoán cho thấy sau khi Qt đã đồng bộ nét cuối, thao tác tẩy đánh dấu trang cần vẽ lại. Bộ hẹn giờ của nét cũ nhầm thay đổi này với nét chưa đồng bộ. Ở một lượt, chỉ 1,58 ms sau khi bắt đầu chuỗi kế tiếp, cửa sổ lại gửi khung mới. Khi bật bộ hẹn giờ, bốn lượt đều gặp lỗi. Khi tắt, cả bốn đều đủ phản hồi. Mỗi nhóm gồm hai lượt đầy đủ và hai lượt rút ngắn nét dài còn 80 mẫu.

[Bài thử chuyển sang tẩy](../../app/tests/canvas/ink_tests.cpp) ghi nhận hai yêu cầu thay vì một trong cả ba lượt trước sửa. Folio nay theo dõi riêng mẫu bút còn chờ và xóa cờ khi [đồng bộ lớp nét](../../app/src/canvas/render/scene.cpp) hoặc thay trang. Cả năm lượt chạy lại đều đạt, kể cả ca cố ý giữ yêu cầu đầu tiên. Đợt `tipguard` có đủ mốc Qt và Wayland cho 23.800 mẫu. Còn 5/7 lần chạm đầu trên trang dày vượt ngưỡng ở 1180 × 800.

### Chi phí khung đầu trên trang dày

Ngay sau khi nạp 1.000 nét trong một lần xử lý sự kiện, Qt có thể đã đồng bộ và gửi khung đầu trong lúc khung kế tiếp vẫn đang chờ đổi bộ đệm. Trong một lượt chẩn đoán ở 1180 × 800, yêu cầu cập nhật của lần chạm đầu tới sau 0,080 ms nhưng phải đợi thêm 17,683 ms mới bắt đầu khung. Đây là thời gian chờ trước khi đồng bộ nét mới.

Với nét đã lưu, mỗi đầu tròn hoặc góc gấp dùng chung một đỉnh tâm và 20 đỉnh trên đường tròn. Trước đó cần 60 đỉnh. [Kiểm thử hình học](../../app/tests/canvas/ink_tests.cpp) khai triển các chỉ số rồi so sánh từng byte tọa độ với nét trực tiếp ở các ranh giới khối. Đợt `caps` đủ phản hồi cho 23.800 mẫu, còn 3/7 lần chạm đầu vượt ngưỡng ở 1180 × 800. Trung vị giảm từ 38,064 xuống 32,581 ms qua hai đợt liên tiếp. Hai đợt này chỉ để chẩn đoán, chưa đối chứng xen kẽ.

### Chọn cỡ ô khi trang lớn hơn cửa sổ

Đã thử riêng 62 tiến trình để chọn cỡ ô. Chế độ rút gọn chỉ đo 80 mẫu đầu nên P99 trùng giá trị lớn nhất. Với 1.200 mẫu, P99 có thể đạt dù một lần chạm đầu bị chậm. Cả hai chế độ đều kiểm tra riêng từng lần chạm. CPU bên dưới tính cho toàn tiến trình, kể cả tạo trang, nên không dùng để xét ngưỡng CPU khi đang viết với Natural.

| Cửa sổ | Mẫu nét dài | Cạnh ô (px) | Chạm đầu tệ nhất (ms) | P99 tệ nhất (ms) | Trung vị CPU (giây) | RSS đỉnh (MiB) | Lượt trượt |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1180 × 800 | 1.200 | 256 | 29,076 | 16,592 | 1,396 | 221,9 | 0/5 |
| 1180 × 800 | 1.200 | 512 | 39,947 | 16,685 | 1,349 | 215,5 | 3/5 |
| 3840 × 2160 | 80 | 256 | 2,165 | 17,598 | 0,4765 | 218,1 | 0/6 |
| 3840 × 2160 | 80 | 512 | 15,947 | 27,294 | 0,4205 | 191,8 | 0/6 |
| 3840 × 2160 | 80 | 1.024 | 29,197 | 40,665 | 0,3945 | 180,6 | 6/6 |

Trong đợt tích hợp `cropped` dùng ô 256 px ở cửa sổ nhỏ và 1.024 px ở 4K, 1180 × 800 đạt 21/21 chuỗi. Ở 4K có một lần chạm đầu mất 34,066 ms, trong đó chờ tới lúc bắt đầu khung đã mất 32,954 ms. Cả hai kích thước đủ phản hồi Wayland. 420 lần chuyển tab đều đạt, chậm nhất 18,363 ms.

Trên trang lớn, chọn cạnh 512 px vì đủ nhanh trong cả sáu lượt thăm dò và dùng ít bộ nhớ hơn cạnh 256 px. [Điều kiện chia ô](../NATIVE.md) xét phần trang vượt cửa sổ và kích thước nét để hạn chế sao chép hình học. [Bài thử OpenGL](../../app/tests/canvas/ink_tests.cpp) kiểm tra cỡ texture, độ trong suốt ngay giao điểm bốn ô, cuộn, tẩy, kéo, xoay và hoàn tác ở nhiều mức zoom.

### Đo lại ba bút và đổi tab

Trên `7c77bc3`, cả 66 chuỗi Natural với 400 mẫu đều đạt. Mức tăng CPU cao nhất theo từng bút là 0,676%. Với `--burst`, CPU tăng 4,7225% ở 1180 × 800 và 2,2038% ở 4K. Cả 68 tiến trình mở lại đúng 5.042 nét. Hai lần trượt của ứng viên đều ở 4K. Lần đầu mất 34,537 ms, trong đó 33,757 ms trôi qua trước khi Folio nhận sự kiện. Lần sau mất 40,836 ms, với 39,405 ms từ lúc nhận mẫu đến yêu cầu cập nhật.

Trong 420 lần đổi tab mỗi bản, v0.3.1 có ba lần quá 100 ms và `7c77bc3` có một lần. Ở lần 127,913 ms của ứng viên, lệnh chuyển tài liệu chiếm 122,370 ms. Trong mười tiến trình chẩn đoán 4K, cả mười đều ghi vị trí trang ở lần chuyển tab đầu sau khi cuộn qua 20 trang. Riêng bước lưu vị trí mất tới 70,306 ms. Folio hiện giữ vị trí từng sổ trong bộ nhớ khi đổi tab nhanh và ghi các vị trí cùng đợt cập nhật sổ gần đây. Khi đóng tab hoặc kết thúc phiên, Folio ghi ngay. Nếu ứng dụng bị dừng đột ngột khi đang chờ, lần mở sau có thể dùng vị trí cũ. Nội dung sổ vẫn được lưu trước khi rời tab.

### Ghi cấu hình giữa các nét

Trên `c40baab`, cả 42 chuỗi trên trang dày, 420 lượt đổi tab và 66 chuỗi Natural đều đạt. Mức tăng CPU lớn nhất trong bài 400 mẫu là 4,105% với bút thư pháp ở 1180 × 800. Bài `--burst` vẫn trượt. Cả 68 tiến trình đọc lại đủ 5.042 nét. Từng bản có 714 nét mới mỗi kích thước, gồm cả lượt nguội.

| Cửa sổ | CPU so với v0.3.1, 16 cặp nóng | Trượt ở v0.3.1 | Trượt ở `c40baab` | P99 xấu nhất ở `c40baab` (ms) |
| --- | ---: | ---: | ---: | ---: |
| 1180 × 800 | +6,9493% | 2 | 2 | 518,061 |
| 3840 × 2160 | +4,7648% | 1 | 8 | 252,960 |

Trong hai lần trượt ở nét thứ ba, Folio nhận đủ mẫu và chờ 35,890 hoặc 39,879 ms đến yêu cầu cập nhật. Hai lần trượt dài nhất ở mỗi cỡ cửa sổ lại nằm ở bước đổi bộ đệm, lần lượt 516,573 và 252,422 ms. Khi lần đổi bộ đệm ở 1180 × 800 kéo dài, bộ đếm thời gian đồ họa của tiến trình đứng yên qua hai lần đọc cách nhau 200 ms, trong khi tiến trình dùng gần trọn một lõi CPU. Không gán những lần trượt này cho thao tác ghi cấu hình.

[32 lượt chẩn đoán](measurements/m7/tool-save.tsv) dùng năm nét đầu của bài `--burst` ở 1180 × 800. Ghi thời điểm đổi sang Pen, nhấc bút, lưu `lastTools` và gửi khung. Xen kẽ lịch của RC5 (`base`) với lịch bắt đầu lại 180 ms mỗi lần nhấc khi còn hẹn ghi (`after`). Ở tám cặp đầu, lịch cũ ghi trùng lúc chờ khung của nét trong bốn lượt, cả hai lịch đều đạt độ trễ. Ở tám cặp sau, chèn thêm 38 ms vào riêng bước lưu cấu hình trên cả hai bản đo. Lịch cũ trượt cả ba lần ghi trùng lần chạm thứ hai, P99 xấu nhất 68,861 ms. Lịch mới ghi sau khung cuối ở cả 16 lượt, P99 xấu nhất 19,267 ms. Giữ riêng các lượt chèn trễ khỏi số liệu nghiệm thu.

[Ca kiểm thử](../../app/tests/settings/settings_tests.cpp) tái hiện việc ghi khi mới nhấc bút được 120 ms. [Lịch mới](../../app/src/settings/settings.cpp) chỉ đặt lại hẹn giờ khi có yêu cầu ghi còn chờ. Lỗi ghi vẫn cần Retry. Đóng bình thường vẫn ghi ngay. Nếu ứng dụng dừng đột ngột trong đợt viết, lựa chọn bút mới có thể chưa được ghi. Tự lưu nội dung sổ dùng lịch riêng.

### Cấp thêm bộ đệm khi gửi khung

Mười lần chạy bản chẩn đoán ở 4K ghi thời gian các lệnh DRM của chính tiến trình. Ở nét mất 62,209 ms, lệnh `AMDGPU_GEM_CREATE` trong bước chuẩn bị khung chiếm 45,858 ms. Ở nét mất 98,944 ms, lệnh đó trong bước đổi bộ đệm chiếm 97,727 ms, gồm 94,636 ms CPU trong nhân Linux. Lần thử nạp đầu dò đầu tiên kết thúc bằng SIGSEGV trước khi bắt đầu đo. Đã liên kết đầu dò với libdrm và kiểm tra địa chỉ hàm trước khi gọi. Bộ đo nghiệm thu và AppImage đều chạy trực tiếp, không nạp đầu dò.

Đo tiếp năm lượt mỗi kích thước. Tại 4K, cả 17 lần cấp thêm vùng nhớ 33.751.040 byte đều xảy ra sau hai lần đồng bộ cách nhau dưới 1 ms. Ngăn xếp cho thấy Mesa tạo ảnh phục vụ EGL. Ví dụ, một mẫu mới đến giữa lúc Qt lấy dữ liệu và lúc gửi khung. Qt nhận yêu cầu vẽ kế tiếp sau 224 µs, rồi đồng bộ lần nữa chỉ 20 µs sau khi khung trước kết thúc.

Đã thử hai cách trên cùng lịch lưu cấu hình mới. Mỗi cách có sáu cặp đảo thứ tự ở từng kích thước. Mỗi lượt dùng 42 nét như `--burst`.

1. Hoãn đánh dấu canvas cần vẽ (`coalesce`). Trong 9 lần đồng bộ, bộ đo đã thấy mẫu mới nhưng nút đồ họa của canvas chưa lấy mẫu đó. Đã bỏ cách này.
2. Giữ nguyên việc đánh dấu canvas, [gộp yêu cầu cập nhật cửa sổ](../../app/src/canvas/input/input.cpp) trong lúc đang gửi khung mực trên Wayland (`pace`). [Khi Qt báo kết thúc khung](../../app/src/canvas/render/scene.cpp), yêu cầu cập nhật lại nếu đang có lệnh chờ. Đã đối chiếu mẫu của từng lần đồng bộ với lúc canvas cập nhật. Cả 12 lượt bật cách này đều khớp và mở lại đúng 5.042 nét.

| Cửa sổ | Gộp yêu cầu | Cấp thêm bộ đệm màn hình | Khung mực bị Wayland bỏ | Số nét trượt / 252 | P99 xấu nhất (ms) |
| --- | --- | ---: | ---: | ---: | ---: |
| 1180 × 800 | Tắt | 28 | 178 | 0 | 21,463 |
| 1180 × 800 | Bật | 6 | 0 | 0 | 21,994 |
| 3840 × 2160 | Tắt | 37 | 149 | 1 | 47,662 |
| 3840 × 2160 | Bật | 6 | 0 | 0 | 23,610 |

[Dữ liệu khung](measurements/m7/frames.tsv) ghi `original` cho lượt tắt và `wait` cho lượt bật. `unmatched_syncs` chỉ đo ở lượt bật. [Lệnh chậm từ 1 ms](measurements/m7/alloc.tsv) ghi `-1` khi chưa thu kích thước. [Mã băm](measurements/m7/probes.tsv) đối chiếu 68 bộ nhật ký gốc. Các số đo có đầu dò dùng để chẩn đoán. Đánh giá CPU và độ trễ phát hành dựa trên bản Release riêng.

### Nét đầu sau khi đổi sang Pen

Trên `34ceb3b`, bài `--stress` đạt cả 42 chuỗi. Trong 23.800 mẫu mỗi bản, Wayland bỏ 8 khung trung gian ở RC6 và 1.044 ở v0.3.1. Đã nhận đủ phản hồi cho từng mẫu. Với `--burst`, CPU giảm 0,8479% ở 1180 × 800 và giảm 1,3991% ở 4K. Ở cỡ nhỏ cả 714 nét đạt, P99 xấu nhất 19,099 ms. Tại 4K, ứng viên trượt 4/714 và v0.3.1 trượt 6/714. Cả bốn lần trượt của ứng viên đều ở nét đầu, với P99 từ 38,238 đến 66,655 ms.

[Thử bật và tắt hiệu ứng gạch chân](measurements/m7/motion.tsv) trên thanh công cụ, mỗi bên 16 lượt viết năm nét ở 4K. Cả hai bên đều có 64 lần cấp vùng nhớ 2 MiB trong nét đầu. Trong một lượt khi hiệu ứng bật, riêng lần cấp 2 MiB lúc kết thúc khung chiếm 133,116 ms, với 117,662 ms CPU trong nhân Linux. Giữ nguyên hiệu ứng.

[Tám cặp khác](measurements/m7/mesh.tsv) giữ nguyên giao diện, thử dùng chỉ số đỉnh cho cả nét đang viết. Số lần cấp 2 MiB ở nét đầu giảm từ 32 còn 16. Cả hai bên đều đạt độ trễ trong 40 nét. P99 xấu nhất là 18,450 ms khi tắt và 20,288 ms khi bật. Dữ liệu thăm dò này cho thấy số lần cấp phát giảm. Chưa thể suy ra giới hạn thời gian của từng lần cấp phát.

Đã dùng chung hàm dựng tam giác cho nét đang viết, nét lưu sẵn và đường viền hình. So với `34ceb3b`, chuỗi tọa độ sau khi khai triển chỉ số trùng từng byte trong 3.540 lần chụp trên 20 nét, mỗi nét 1.200 mẫu, gồm lúc viết, dựng lại và nhấc bút. Mã SHA-256 của danh sách đối chiếu là `51098956bdbe671770acaef6ad21bfd84c39d46868c0eb8aadd90acbfc1657e1`. [Ca biên](../../app/tests/canvas/ink_tests.cpp) kiểm tra trực tiếp đỉnh dùng chung và thứ tự tam giác tại 96, 97, 98, 384, 385, 386 và 769 mẫu.

### Lần chạm ngay sau khi tạo bộ đệm

Trên `5e3fb2d`, cả 66 chuỗi của `--settings` đều đạt. Trong 42 chuỗi của `--stress`, có một lần chạm đầu ở 4K mất 60,777 ms, riêng bước đổi bộ đệm chiếm 60,195 ms. Ở `--burst`, trượt 4/714 nét tại 1180 × 800 và 2/714 ở 4K. Cả sáu lần đều rơi vào ba nét đầu. Bước chuẩn bị khung ở lần ngắt dài nhất của các nét này mất từ 20,034 đến 72,012 ms.

[Đo riêng 88 lượt có đầu dò](measurements/m7/cache-contact.tsv). Với năm nét ngắn trên trang 5.000 nét, đã thử giữ nguyên (`orig`), làm tròn dung lượng hình học (`fix`), chỉ làm tròn số đỉnh (`vert`) và đặt `StreamPattern` cho Qt (`stream`). Mỗi cách có bốn lượt ở mỗi kích thước. Ở 4K, tổng số lần cấp 2 MiB tương ứng là 16, 16, 20 và 16. Không giữ các thay đổi này.

Trong 56 lượt còn lại, so sánh yêu cầu vẽ sớm ở M1 (`push`) với để Wayland điều phối (`paced`). Cột `expedite_requested` đếm lần thỏa điều kiện cũ ở cả hai cách. Chỉ `push` gửi yêu cầu. Mỗi ô dưới đây có bảy lượt, mỗi lượt viết 80 mẫu ngay sau khi tạo bộ đệm cho trang 1.000 nét. Đếm lần cấp bộ đệm màn hình trong 19 ms đầu. Các mốc thời gian là giá trị xấu nhất tính bằng ms.

| Cửa sổ | Gửi sớm | Cấp thêm | Chạm đầu | P99 | Khoảng cập nhật |
| --- | --- | ---: | ---: | ---: | ---: |
| 1180 × 800 | Có | 7 | 17,446 | 22,567 | 18,498 |
| 1180 × 800 | Không | 0 | 22,556 | 22,556 | 22,556 |
| 3840 × 2160 | Có | 6 | 9,889 | 31,169 | 29,860 |
| 3840 × 2160 | Không | 0 | 25,117 | 25,117 | 25,117 |

Khi thử lại với năm nét ngắn, cả 28 lượt đều đạt. P99 cao nhất từ 19,103 xuống 17,769 ms ở cỡ nhỏ và từ 23,566 xuống 19,219 ms ở 4K. Lần chạm ngay sau khi tạo bộ đệm có thể chậm hơn. Đã bỏ yêu cầu gửi sớm và giữ [bộ hẹn giờ 20 ms](../../app/src/canvas/input/gesture.cpp) để [thử lại khi khung vẫn đang chờ](../../app/src/canvas/canvas.cpp).

### Chạm sang trang bên cạnh ở RC8

Ngày 31/12/2026, `42f157b` hoàn thành 20 kịch bản trên hai kích thước cửa sổ. Có 290 tiến trình ứng viên và 182 đối chứng, tổng cộng 541.920 mẫu. Hai lượt gián đoạn ghi riêng bên dưới. Ứng viên đạt 66/66 chuỗi Natural, 420/420 lần chuyển tab, 1.428/1.428 nét ngắn và 1.512/1.512 chuỗi viết sau nghỉ. Riêng hai bài có ứng dụng khác đọc clipboard, 504/504 ảnh nhận được khớp từng điểm ảnh ở mỗi bản. v0.3.1 trượt cả 504 chuỗi, RC8 đạt cả 504. Trung vị thay đổi tổng CPU khi viết Natural là −8,179% ở cỡ nhỏ và −7,107% ở 4K.

Còn sáu lần trượt ở ứng viên. Với `--stress` tại 1180 × 800, nét dài có P99 39,973 ms và khoảng cập nhật 98,252 ms, gồm 83,375 ms chuẩn bị khung. Với `--dense` ở 4K, một lần viết trên cùng trang có P99 34,007 ms. Bốn lần chuyển sang trang kế mất 33,481 đến 40,562 ms. Cả bốn lần, quá trình tự lưu đã kết thúc. Tính cả hai kích thước, RC8 trượt 5/224 chuỗi `--dense`, v0.3.1 trượt 30/224.

[Đo riêng việc dùng lại ảnh giấy](measurements/m7/paper.tsv) với [mã băm từng tệp](measurements/m7/paper-hash.tsv). Mỗi hàng là một lần đặt bút sang trang bên, công cụ 1 là Pen, 3 là Highlighter. Các cột bắt đầu bằng `run_` ghi số liệu cả tiến trình. Đo số byte cấp mới bằng `AMDGPU_GEM_CREATE` từ hạn gửi mẫu đầu đến lúc Qt gửi khung chứa mẫu đó. Số byte tích lũy có thể bao gồm cả vùng được giải phóng ngay sau đó.

Đầu tiên, thử cả sáu thứ tự của ba cách ở từng kích thước, sau 65 và 1.000 ms. Trên 48 lần chạm mỗi cách, giữ nguyên (`normal`) và dùng chung điểm ảnh của trang hiện tại (`share`) đều đạt. Lưu riêng dải ảnh đã rút gọn (`strip`) trượt một lần ở 1180 × 800, chạm đầu mất 46,392 ms. Chọn `share` vì giảm cấp phát mà không cần giữ thêm bản sao dải ảnh.

Tiếp theo, đo trọn bài `--dense`, sáu cặp đảo thứ tự mỗi kích thước. Mỗi ô bảng dưới dùng 48 lần chạm sang trang bên, gồm cả nghỉ 2 và 5 giây. Hai cách đều đạt trong đợt chẩn đoán này. Cột cấp phát ghi trung bình, cột chuẩn bị dùng trung vị. Các cột thời gian tính bằng ms.

| Cửa sổ | Dùng lại giấy | Cấp phát (MiB) | Chuẩn bị | Chạm đầu trung vị | P95 | Chậm nhất | Chạm đầu trung vị đến Wayland |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1180 × 800 | Không | 24,761 | 4,228 | 12,035 | 19,670 | 21,399 | 12,21 |
| 1180 × 800 | Có | 3,476 | 1,373 | 8,921 | 14,675 | 15,185 | 9,18 |
| 3840 × 2160 | Không | 24,761 | 3,839 | 11,678 | 16,318 | 16,372 | 11,82 |
| 3840 × 2160 | Có | 3,559 | 0,797 | 8,591 | 14,477 | 14,553 | 8,76 |

[Lớp giấy](../../app/src/canvas/render/scene.cpp) so bảng màu và từng hàng điểm ảnh của giấy dùng màu lập chỉ mục. Chỉ giữ texture khi độ phân giải hiển thị, hệ số thu và trạng thái đổi màu đều khớp. [Kiểm tra OpenGL](../../app/tests/canvas/ink_tests.cpp) đổi giấy, mực, bảng màu, độ phóng đại và cách hiển thị giấy thích ứng.

### Tô sáng sau khi dán ở RC10

Ngày 31/12/2026, RC10 `1d3b57a` hoàn tất 20 kịch bản ở hai kích thước. Có 290 tiến trình ứng viên và 182 đối chứng, tổng cộng 541.920 mẫu. RC10 đạt 4.826/4.828 phép kiểm tra. Trong 95.688 khung có mẫu mới, Wayland trình chiếu 94.232 khung và bỏ 1.456 khung trung gian. Có mốc trình chiếu cho đủ 289.560 mẫu. Cả 228 lần đo khởi động đều dưới một giây, cao nhất 338,092 ms khi nguội và 311,385 ms khi nóng.

Chọn, Copy, Paste, kéo, xoay và nhả bút đều đạt. Đã mở lại và đối chiếu 103.200.000 mẫu sau khi dán. Khi viết tiếp ngay, hai trong 108 chuỗi trượt, đều là Highlighter ở 4K. Sau 5.000 nét, P99 là 40,903 ms. Trong khoảng cập nhật 44,017 ms, chuẩn bị khung chiếm 28,345 ms. Sau 10.000 nét, chạm đầu mất 33,780 ms, trong đó đợi yêu cầu cập nhật 21,912 ms. Giữ cả hai lần trượt theo Q40.

Trong 10 lượt chẩn đoán thêm, một lần dán lại 10.000 nét mất 508,860 ms, gồm 300,786 ms chuẩn bị khung. Ở một lượt khác, P99 của nét tô sáng là 43,862 ms. Trong 33,969 ms chuẩn bị khung chậm, lệnh cấp 2 MiB mất 33,508 ms, gồm 32,228 ms CPU trong nhân Linux. Ngăn xếp đi qua `QSGPlainTexture::commitTextureOperations`. Đây là lần tái hiện có đo cấp phát, chưa thể xác định chính xác lệnh gây chậm ở hai lượt chuẩn.

Đã thử ghép ảnh các ô tô sáng vào một texture chung của Qt (`TextureCanUseAtlas`). Trong sáu cặp ở 4K với 10.000 nét, bản bật trượt 5/6 lần tô sáng. Bản tắt đạt cả sáu. Riêng một lần cấp 67.371.008 byte của bản bật mất 44,376 ms. Đã bỏ phương án này.

### Cấp bộ nhớ cho ô tô sáng khi đang viết

Đã chạy thêm [102 tiến trình chẩn đoán](measurements/m7/aft.tsv) ở 4K, gồm cả các thử nghiệm nêu trên. [Mã SHA-256](measurements/m7/aft-hash.tsv) ghi riêng nhật ký, thời điểm các bước vẽ và cấp phát AMDGPU. Mỗi tiến trình có ba lần dán, mỗi lần viết tiếp bằng một bút. Có 13/306 chuỗi viết và bảy hành động khác trượt ngưỡng, kể cả một lần khởi động mất 2.349,907 ms. Các cột bắt đầu bằng `run_` lặp lại số liệu của cùng một tiến trình ở cả ba dòng.

Việc thêm viền trống cho ảnh mà vẫn giữ nguyên vùng vẽ cũ làm thay đổi 141/161 khung ở mỗi mức 125%, 150% và 200%. Đã bỏ cách này. Cách giữ lại mở rộng đồng thời ảnh và vùng hiển thị theo bước 128 px trong ô 256 px, cắt ở mép trang và chỉ lấy mẫu lại phần nét thay đổi. Thao tác phát lại nét đã lưu và bộ hẹn giờ Wayland giữ nguyên.

Ở đợt `grow`, sau khi dán 10.000 nét, tổng cấp phát trong bốn lần tô sáng giảm từ 45 lần với 90 MiB (`orig`) xuống 17 lần với 34 MiB (`blankgrid128`). Trung vị tổng thời gian đồng bộ mỗi nét giảm từ 11,158 xuống 9,369 ms. Đổi lại, tổng dung lượng ảnh cập nhật mỗi nét theo trung vị tăng từ 1,86 lên 6,12 MiB. Đây là kích thước ảnh, không đo băng thông thực trên bus.

Đã đối chiếu [danh sách khung hình](measurements/m7/highlight.tsv) của bản sửa (`final11`) với RC10 (`exact10`) trên Radeon 780M. Mỗi mức 100%, 125%, 150% và 200% gồm bảy nét đổi hướng, cỡ và lực nhấn, mỗi nét có 20 khung tiếp xúc, một khung nhấc bút, Undo và Redo. Cả 644 khung RGBA trùng từng byte.

## Lượt bị gián đoạn

### Các lượt chưa hoàn tất khi đo RC11

[Bảng lượt chạy dở](measurements/m7/stopped.tsv) giữ riêng số chuỗi đã đo tại Qt, số lần trượt, phần còn thiếu và SHA-256 của từng nhật ký và bộ đếm DRM. Không gộp số liệu dở dang vào bảng lượt hoàn chỉnh.

**Tạm dừng theo yêu cầu.** Ngày 31/12/2026, sau 365 tiến trình hoàn chỉnh, đã dừng lượt nóng số 2 của RC11 ở 1180 × 800 với `--export` bằng SIGTERM. Ba chuỗi đầu đạt ở Qt, P99 cao nhất 17,628 ms. Thiếu 15 chuỗi và phần tổng hợp Wayland.

Khi tiếp tục, đã kiểm tra lại cây mã ứng dụng, SHA-256 của hai tệp thực thi bộ đo và 365 nhật ký, phiên bản Qt, Mesa, nhân Linux, nguồn AC và chế độ nguồn. Giữ bộ đệm trên đĩa, khởi tạo lại phiên Sway. Hai nửa cặp số 2 chạy ở hai phiên khác nhau. Đã giữ lượt đối chứng hoàn chỉnh và chạy lại từ đầu lượt ứng viên. Nhãn nóng chỉ trạng thái bộ đệm Qt và Mesa trên đĩa.

**Tệp thay đổi khi xuất PDF.** Bộ xuất dừng khi tự lưu làm thay đổi phiên bản nguồn giữa lúc lấy danh sách và chụp dữ liệu. Dòng `Failed to resume writing` kèm chuỗi rỗng đến từ [điều kiện kiểm tra tác vụ nền](../../app/benchmarks/ink_benchmark.cpp). Khi `jobs.ok` đã sai do lỗi xuất, bộ đo dừng trước khi gọi `resumeStroke`. Đã giữ các chuỗi đã gửi và chạy bù phần còn thiếu, không thay thế lượt hoàn chỉnh.

- Ở 1180 × 800, RC11 dừng hai lần khi vừa xuất vừa sao lưu. Lượt nóng số 3 dừng sau 17 chuỗi viết, 66.000 trang PDF và 6.951 lần sao lưu. Lượt số 6 dừng sau một chuỗi, 3.000 trang và 434 lần sao lưu. Khi chỉ xuất PDF, lượt số 3 dừng sau một chuỗi và 3.000 trang. Cả 19 chuỗi đã gửi đều đạt ở Qt. Chưa có phản hồi Wayland tổng hợp cho các lượt này.
- Ở cùng kích thước với `--clipboard --export --backup`, lượt nóng số 5 của v0.3.1 dừng sau bốn ảnh PNG, mỗi ảnh 139.190 byte, 21.000 trang PDF và 2.167 lần sao lưu. Cả bốn chuỗi đều trượt ở Qt. Chạm đầu và P99 cao nhất đều là 157,989 ms, mẫu chậm nhất 162,375 ms. Thiếu 14 chuỗi và kết quả Wayland.

### Các đợt trước RC11

Trong đợt RC10, lượt nóng số 1 của **v0.3.1** ở 4K với `--clipboard --export --backup` dừng khi bộ xuất phát hiện phiên bản tài liệu trên đĩa đã đổi. Trước khi dừng, đã nhận đúng một ảnh PNG 139.190 byte, xử lý 4.000 trang PDF và sao lưu 559 lần. Chuỗi đầu tiên trượt ở Qt với chạm đầu và khoảng cập nhật 157,988 ms, P99 159,310 ms, mẫu chậm nhất 164,310 ms. Thiếu 17 chuỗi tiếp theo và kết quả Wayland. Đã giữ lượt này riêng, giữ nguyên lượt RC10 đã hoàn tất và chạy lại phần đối chứng còn thiếu rồi tiếp tục các cặp số 2 đến 6. Mã SHA-256 của log là `01fcf0c4f6b3f97feee072a473926397a426aac533886446db074d6e91dd5f68`, của bộ đếm là `c9bc66e53a2f057d166b191ba55d4381579a87b805195bf56451b8f032d11731`.

Trong đợt RC9 (`2d138aa`), khi vừa xuất PDF vừa sao lưu ở 1180 × 800, lượt nóng số 1 của ứng viên báo sai định dạng tệp nguồn ở bước xuất. Đã xử lý 36.000 trang PDF và 2.309 lượt sao lưu. Cả 9 chuỗi trước khi dừng đều đạt, với chạm đầu cao nhất 4,725 ms, P99 17,352 ms và khoảng cập nhật 16,755 ms. Thiếu 9 chuỗi còn lại và phản hồi Wayland. Trong 3,030 giây cuối có số liệu, tổng thời gian Linux ghi nhận ít nhất một tác vụ chờ I/O tăng 2,607 giây. Mã SHA-256 của log là `47e65f6f8889300fe8bf0afb8106d8ad1ece99713f5a2a8846f1e6f68770af92`, của bộ đếm là `3d94ff6289abd27d81cc5e1a2ee2873d5e5b8d3d9af34f9e927cd084cc03bd55`.

Đã chạy lại từ đầu cặp đó. Đợt RC9 có 360 tiến trình hoàn chỉnh, 340.320 mẫu, 16 kịch bản. Ứng viên đạt cả 224 chuỗi `--dense`, 42 chuỗi `--stress` và 504 chuỗi sau nghỉ có xuất PDF. Đối chứng trượt 14 chuỗi `--dense` và một lần đổi tab. Khi kiểm tra riêng, có thể tái hiện thông báo sai định dạng bằng một khóa ghi độc quyền. Tệp tạm trong lượt bị gián đoạn đã được dọn khi thoát nên chưa thể xác định nguyên nhân của chính lượt đó.

Trong đợt RC8, lượt nóng số 5 của ứng viên ở 4K với `--export` dừng sau 5/18 chuỗi và 25.000 trang PDF. Cả năm chuỗi có đủ 100 mẫu ở Qt và đạt, thiếu bước tổng hợp Wayland. Nguồn đã thay đổi giữa lúc chọn phiên bản và lúc tạo bản chụp. Bộ xuất từ chối xuất bản khác với phiên bản đã chọn. Đã thử lại từ đầu cặp số 5. Mã SHA-256 của log là `ad244cc464deb872a17d3c0d9f336c101112af4845d8e7f8965642282299926f`, của bộ đếm là `9687f0f7cbcef9a0b38c3c1feb81fe8de9f44f7e5509e1a63c2311d6909f8597`. Đã kiểm tra riêng thao tác thử lại của người dùng trong [hồ sơ nghiệm thu](VERIFICATION.md).

Trong đợt RC8, v0.3.1 ở 4K báo SQLite `database is locked` khi kiểm tra tự lưu ở lượt nóng số 2 của `--burst`. Cảnh báo cho biết Folio đã lưu trang phục hồi. Tệp gốc chưa ghi được thay đổi. Bài thử kết thúc trước bước đọc lại và tổng hợp phản hồi Wayland. Trong 42 nét đã đo phía Qt, nét thứ 37 trượt với P99 108,598 ms, khoảng cập nhật 107,973 ms và bước đổi bộ đệm 107,921 ms. Trong 11,100 giây có số liệu DRM, tổng thời gian Linux ghi nhận ít nhất một tác vụ chờ I/O trên máy tăng 9,175 giây. Chưa xác định tác vụ giữ khóa. Không thể kết luận tải I/O gây lỗi.

Đã giữ lượt này riêng với các cặp đủ số liệu và chạy lại từ đầu cặp số 2. Mã SHA-256 của log là `8909e217993cab51689c0df7aa7b6322438f58469e08cbaf2eded5757d069b1f`, của bộ đếm là `f4ba5f35163e2e4d1ccb7bfddf639b32ebef83658a43da7e338cff9b7b379bb0`. Lượt trượt này cộng thêm vào số liệu v0.3.1 nếu chỉ xét độ trễ phía Qt.

Trong bài `--settings` của `5e3fb2d` ở 4K, lần đầu chạy ứng viên cho cặp nóng số 5, Linux trả lỗi I/O khi đọc chế độ nguồn sau khi tiến trình thoát. Lượt đó khởi động trong 498,403 ms và đạt cả ba chuỗi. P99 của Calligraphy, Pen và Highlighter lần lượt là 16,871, 17,107 và 17,473 ms. Giữ riêng lượt này vì không đủ bằng chứng về chế độ nguồn ở cuối lượt. Mã SHA-256 của log là `6b8506235884ee506937f0671d57cf4fbc3d07a6a8485cdadbf6bd31b5f99296`. Mã của bộ đếm DRM là `bddb622ca2680f1758342d8d8a75392714959ee11fd5d0d8052ea4e1a901248b`. Đã kiểm tra nguồn và chạy lại từ đầu cặp số 5. Trình thu số liệu thử đọc lại cảm biến nếu gặp lỗi I/O, tối đa bốn lần cách nhau 150 ms, trước hoặc sau tiến trình đo.

Hai lượt tải ở 1180 × 800 dừng tại 244,412 giây (188 vòng hoàn chỉnh) và 624,431 giây (485 vòng). Lượt đầu thiếu mẫu DRM. Lượt sau dừng do SIGTERM và có một lần trượt ở vòng 129. P99 là 52,485 ms, khoảng cập nhật 55,342 ms và bước chuẩn bị khung mất 40,756 ms. Chưa xác định được nguyên nhân của lần trượt. Kiểm tra tính toàn vẹn SQLite và khóa ngoại đạt trên toàn bộ 20 tệp còn lại. Cả hai lượt đều thiếu bước đối chiếu nội dung sau khi đóng và mở lại, nên chưa đủ cho V37.

Hai lượt này chạy tác vụ PDF trên nhóm luồng chung. [Ứng dụng](../../app/src/sheet/output/exporter.cpp) dùng một luồng riêng có ưu tiên thấp. [Bài thử](../../app/benchmarks/soak.h) đã chuyển sang cùng cách chạy tác vụ như ứng dụng.

## V37 · 30 phút trên 10 tab

### RC11 trên nguồn AC

**Cả 2.845 vòng đều đạt khi giữ nguyên nguồn điện.** Sau khi có lần trượt lúc đổi nguồn bên dưới, đã chạy lại từ đầu cả hai kích thước trên cùng mã ứng dụng và bộ đo. Đợt `rc11ac` dùng Radeon 780M, OpenGL 4.6, đầu ra Sway riêng 60 Hz. [1.790 lần đọc trạng thái nguồn](measurements/m7/power-samples.tsv) trong hai tiến trình đều ghi nhận AC, balanced và powersave. Khoảng cách lớn nhất giữa hai lần đọc là 3,311 giây.

Mỗi vòng viết 64 mẫu, sửa chữ, tẩy các nét cũ nếu có, chuyển vùng chọn giữa hai sổ, xoay, đổi cỡ, Undo và Redo, chờ tự lưu và xác nhận xuất một tệp PDF. Sau mỗi lượt, đóng cả 10 sổ rồi mở lại từng sổ để so đối tượng, chữ, khung, tọa độ, lực nhấn và bán kính. Cả hai lượt đều khớp. Xem [các mốc 5 phút](measurements/m7/soak.tsv) và [kết quả từng bút](measurements/m7/summary.tsv) theo mã `rc11ac`.

| Chỉ số | 1180 × 800 | 3840 × 2160 |
| --- | ---: | ---: |
| Thời gian vòng lặp (giây) | 1.801,105 | 1.800,066 |
| Vòng, lần dán, tự lưu và PDF, mỗi loại | 1.433 | 1.412 |
| Cut / Copy | 716 / 717 | 706 / 706 |
| Thao tác tẩy | 2.144 | 2.112 |
| Mẫu viết / khung có mẫu mới | 91.712 / 29.694 | 90.368 / 29.254 |
| Chạm đầu chậm nhất (ms) | 18,954 | 17,263 |
| P99 cao nhất trong từng chuỗi tại Qt (ms) | 24,527 | 24,135 |
| Khoảng cập nhật dài nhất (ms) | 24,612 | 24,515 |
| P99 trên toàn bộ mẫu tại Qt (ms) | 17,642 | 17,631 |
| P99 trên toàn bộ mẫu tại Wayland (ms) | 32,595 | 32,591 |
| CPU tích lũy trong vòng lặp (giây) | 312,538 | 321,383 |
| GPU hoạt động trong tiến trình theo DRM (giây) | 40,497 | 268,806 |
| VRAM / GTT lớn nhất khi lấy mẫu (MiB) | 25,23 / 115,79 | 48,25 / 314,23 |
| RSS trước tải / đỉnh / sau đóng sổ (MiB) | 187,387 / 594,6 / 572,973 | 187,680 / 592,9 / 571,371 |

Wayland ghi nhận cả 58.948 khung có mẫu viết mới. Ở mỗi kích thước, bộ đếm trang và ảnh thu nhỏ đạt đỉnh 64.702.184 byte. Lịch sử thu gọn lần đầu ở vòng 1.361, đỉnh 268.434.094 byte. Cả hai bộ đếm về 0 sau khi đóng sổ. RSS còn cao và giữ nguyên trong bốn lần đọc sau đó, cách nhau hai giây. [Lượt đo heap riêng](#kiểm-tra-ram-còn-lại) trên bản trước giúp giải thích hiện tượng này. Sáu giây quan sát ở RC11 chưa đủ để loại trừ rò rỉ nhỏ.

**Giới hạn phép đo.** Bốn vòng kéo dài hơn hai giây, lâu nhất 5,424 giây ở 1180 × 800 và 3,897 giây ở 4K. P99 khi viết ở hai vòng này lần lượt là 18,049 và 17,390 ms. Mỗi vòng tính cả các thao tác khác và thời gian chờ lưu, xuất. Nhật ký chưa tách được bước nào chiếm phần thời gian tăng thêm. Bài thử đối chiếu dữ liệu và thời gian gửi khung, chưa kiểm tra bằng mắt từng khung hình trong một giờ.

### RC11 khi đổi nguồn điện

Ở 1180 × 800, lượt `rc11soak` bắt đầu khi dùng nguồn AC ở chế độ balanced và kết thúc khi dùng pin ở chế độ quiet. **Có một lần trượt ngưỡng trong 1.412 chuỗi.** Đã giữ nguyên kết quả này trong [bảng lượt trượt](measurements/m7/misses.tsv), tách khỏi các lượt giữ nguyên nguồn. Tất cả 90.368 mẫu có thời gian trình chiếu, 10 sổ đều mở lại đúng và bộ đếm bộ nhớ đệm cùng lịch sử đều về 0.

Ở vòng 1.015, khi viết Calligraphy, P99 là 41,271 ms và khoảng cập nhật dài nhất là 41,924 ms. Mẫu thứ 12 mất 17,647 ms đến bước đồng bộ, 1,006 ms để đồng bộ, 4,410 ms chuẩn bị khung và 17,467 ms đổi bộ đệm. P99 gộp cả lượt chỉ là 17,908 ms nên sẽ bỏ sót lần trượt này nếu chỉ nhìn số gộp.

[Lịch sử nguồn của UPower](measurements/m7/power-transition.tsv) ghi nhận bắt đầu xả pin lúc 19:58:46, khoảng 1.271 giây sau khi khởi chạy. Vòng 1.015 diễn ra từ giây 1.271,087 tới 1.272,281 tính từ lúc đã mở 10 sổ. Hai mốc gần nhau. Độ phân giải một giây của UPower và chênh lệch điểm bắt đầu chưa cho phép xác định quan hệ nhân quả.

Lượt 4K bắt đầu khi dùng pin, rồi máy được cắm sạc lúc 20:10:03. Đã dừng bằng SIGTERM để đo lại từ đầu với nguồn ổn định. 118 chuỗi đã ghi tại Qt đều đạt, P99 cao nhất 20,099 ms. Lượt dở thiếu bước đối chiếu tệp và tổng hợp Wayland. SHA-256 của nhật ký là `d463a04cbf4c8c3de2d3ebdb8e31fbec961b198fe8b680cc0701f0825b489a01`, của bộ đếm là `caa5ed2f4838b3632c42e9c72d5808ce6b0ab146cc1e9cda1dc08a42f03b7bd7`.

**Thử đổi nguồn có chủ đích.** Trong 180,204 giây ở 1180 × 800 trên cùng GPU và bản dựng, máy được rút rồi cắm lại sạc ba lần. Đợt `rc11switch` đạt 138/138 chuỗi viết, mỗi bút 46 chuỗi. Ở mốc Qt, chạm đầu chậm nhất mất 20,988 ms, P99 cao nhất của một chuỗi là 27,760 ms và khoảng cập nhật dài nhất là 26,070 ms. Wayland ghi nhận đủ 2.808 khung chứa 8.832 mẫu. P99 cao nhất của một chuỗi ở mốc này là 41,372 ms. Đã kiểm tra 138 lần tự lưu, 138 bản PDF và mở lại đúng cả 10 sổ.

[Các lần đổi nguồn và từng chuỗi viết](measurements/m7/power-switch.tsv) dùng chung đồng hồ đơn điệu, tính từ khi khởi chạy bài thử. Dòng `power` ghi thay đổi trạng thái sạc hoặc cấu hình nguồn khi đọc sysfs khoảng 40 ms một lần. Dòng `ink` ghi lúc đọc được kết quả cho chuỗi vừa xong và trạng thái nguồn gần nhất. Thời điểm này không cho biết bút có chạm giấy đúng lúc đổi nguồn hay không. Lần trượt 41,271 ms chưa lặp lại và chưa rõ nguyên nhân. Giữ riêng cả hai lượt đổi nguồn với kết quả trên AC.

### Lượt trước RC11

**Đạt trên Linux ở 1180 × 800.** Lượt `continuous3` ngày 30/12/2026 dùng mã ứng viên cục bộ `f94deba`. Trong 1.800,114 giây, bài thử hoàn thành 1.401 vòng, gồm 700 lần Cut, 701 lần Copy, 1.401 lần dán sang sổ khác và 2.096 thao tác tẩy. Mỗi vòng có xoay, đổi cỡ, sửa chữ, Undo, Redo, tự lưu và xuất một PDF. Đóng rồi mở lại cả 10 tệp, đối chiếu được đầy đủ đối tượng, chữ, khung, tọa độ, lực nhấn và bán kính. Xem [diễn biến mỗi 5 phút](measurements/m7/soak.tsv).

| Mốc của 89.664 mẫu | Trung vị (ms) | P95 | P99 | Chậm nhất |
| --- | ---: | ---: | ---: | ---: |
| Qt gửi khung | 8,732 | 16,000 | 16,895 | 20,083 |
| Wayland trình chiếu | 23,696 | 30,974 | 31,729 | 33,659 |

Mỗi bút được thử 467 lượt. Cả 1.401 chuỗi đều đạt. P99 lớn nhất theo chuỗi, lần chạm đầu chậm nhất và khoảng cập nhật dài nhất phía Qt đều là 20,083 ms. Trong 33.917 khung có mẫu mới, Wayland báo trình chiếu 21.406 và bỏ qua 12.511. Theo dõi được mọi mẫu đến khung trình chiếu. Không đánh giá được cảm giác viết hoặc khẳng định mọi khung đều đúng về mặt thị giác từ các bộ đếm này.

CPU tích lũy 339,606 giây trong vòng lặp. Thời gian xử lý đồ họa đo qua DRM là 45,037 giây trong cả tiến trình. VRAM cao nhất khi lấy mẫu là 16,05 MiB, GTT là 135,70 MiB. Bộ đệm trang và ảnh thu nhỏ đạt tối đa 64.702.184 byte. Lịch sử bắt đầu thu gọn ở vòng 1.361 và đạt tối đa 268.434.094 byte, dưới giới hạn 268.435.456 byte.

RSS từ 191,0 MiB trước tải lên 587,4 MiB ở vòng cuối. Đỉnh tiến trình là 609 MiB. Sau khi đóng và kiểm tra lại 10 sổ, bốn lần đọc trong hơn 6 giây đều ghi bộ đệm và lịch sử bằng 0, RSS còn 587,7 MiB.

### Kiểm tra RAM còn lại

Đã liên kết thêm một bản đo riêng để đọc `mallinfo2()` trên Linux. Trong 1.800,237 giây, cả 1.402 vòng đều đạt độ trễ và 10 sổ mở lại đúng. Số liệu dưới đây thuộc cùng một tiến trình chẩn đoán. Hai cột heap là số liệu của bộ cấp phát glibc, không bao gồm toàn bộ ánh xạ bộ nhớ của Qt và driver.

| Mốc | RSS (MiB) | Heap đang dùng (MiB) | Heap trống (MiB) |
| --- | ---: | ---: | ---: |
| Trước tải | 191,598 | 42,507 | 5,997 |
| Vòng 1.402 | 583,348 | 330,727 | 119,902 |
| Sau khi đóng sổ và kiểm tra nội dung | 583,719 | 75,172 | 375,457 |
| Hủy cửa sổ và bộ đo | 571,559 | 14,691 | 435,938 |
| Kết thúc các luồng làm việc | 567,867 | 13,903 | 436,726 |
| Yêu cầu glibc trả trang trống | 228,262 | 13,902 | 420,445 |

Đóng tab giải phóng khoảng 255,6 MiB heap đang dùng. Sau khi kết thúc các luồng, gọi `malloc_trim(0)` làm RSS giảm thêm 339,6 MiB trong khi heap đang dùng gần như không đổi. Như vậy phần lớn RAM còn lại ở lượt này là trang trống do bộ cấp phát giữ. Folio không ép trả bộ nhớ khi đổi hay đóng tab. Phép đo này chưa loại trừ mọi rò rỉ nhỏ.
