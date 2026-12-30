# Folio v0.4.0 · Đối chứng OpenGL trên Linux

Các phép đo [V33–V37](VERIFICATION.md#ma-trận-v01v40) dùng ngưỡng đã chốt trong [Q38–Q41](SPEC.md). Xem [các lệnh chạy](../NATIVE.md#editing-benchmarks) trước khi thử trên một phiên đồ họa riêng. Các ca clipboard thay nội dung đang sao chép.

## Phương pháp

- Máy Ryzen 7 8840HS, Radeon 780M, Linux 7.3.11-2-omarchy, Mesa 26.3.1, OpenGL 4.6, MSAA 4×. Chế độ nguồn balanced, bộ điều tốc powersave. Xác minh tên trình dựng của Qt và thời gian `drm-engine-gfx` tăng trên thiết bị PCI `0000:03:00.0` của chính tiến trình.
- Sway chạy riêng với đầu ra ảo 60 Hz, DPR 1. Đặt cả đầu ra và cửa sổ thành 1180 × 800 hoặc 3840 × 2160. GPU là phần cứng thật. Tín hiệu Wayland cho biết lúc trình tổng hợp ghi nhận khung. Cần thiết bị đo ngoài để xác định độ trễ từ đầu bút thật tới ánh sáng màn hình.
- Hai bản Release dùng Qt 6.12.1, GCC 16.2.1 và `-O3 -DNDEBUG -std=c++26`. Đối chứng là mã ứng dụng v0.3.1 (`219e9f3`). Liên kết cùng bộ đo vào thư viện của từng bản, bỏ các ca chỉ có ở v0.4.0 khi dựng đối chứng. Mỗi lượt khởi động tiến trình mới với dữ liệu và cấu hình tạm. Hai bản có bộ đệm Qt và Mesa riêng cho từng kích thước và kịch bản. Nguội là thư mục bộ đệm trống, chưa xóa bộ đệm tệp của Linux.
- Gửi sự kiện bút mô phỏng theo lịch 200 Hz. Đếm cả thời gian gửi trễ, kể cả khi luồng giao diện bị chặn. Tính từ lịch gửi đến `frameSwapped` đầu tiên đã đồng bộ mẫu. Đo khoảng dài nhất giữa hai lần cập nhật, gồm cả lần đầu sau nghỉ. Đếm số khung riêng với số mẫu vì một khung có thể chứa nhiều mẫu.
- Với Wayland, nếu compositor bỏ một khung và khung tiếp theo còn mang mẫu đó, lấy thời điểm của khung được trình chiếu. Ghi riêng số lần bỏ khung và phản hồi thiếu. Đánh giá ngưỡng theo mốc Qt. Giữ lượt có kết quả bất lợi.
- Tính lại từ nhật ký microgiây. Trung vị lấy trung bình hai phần tử giữa nếu số mẫu chẵn. P95 và P99 lấy hạng làm tròn lên. Kiểm tra từng chuỗi theo ngưỡng trước khi gộp số liệu. Với hành động đơn như Copy, một lần thực hiện là một mẫu.
- Đảo thứ tự hai phiên bản giữa các cặp. Dùng cùng bộ Natural mặc định và 400 mẫu mỗi bút. Tính [trung vị phần trăm thay đổi CPU theo cặp](../settings/PERFORMANCE.md#quy-trình-so-sánh-đề-xuất) cho từng bút. Tách các lượt có xuất PDF và sao lưu vì khối lượng công việc nền có thể khác nhau.

## Những thay đổi đã đo riêng khi phát triển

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

## Lượt bị gián đoạn

Hai lượt tải ở 1180 × 800 dừng tại 244,412 giây (188 vòng hoàn chỉnh) và 624,431 giây (485 vòng). Lượt đầu thiếu mẫu DRM. Lượt sau dừng do SIGTERM và có một lần trượt ở vòng 129. P99 là 52,485 ms, khoảng cập nhật 55,342 ms và bước chuẩn bị khung mất 40,756 ms. Chưa xác định được nguyên nhân của lần trượt. Kiểm tra tính toàn vẹn SQLite và khóa ngoại đạt trên toàn bộ 20 tệp còn lại. Cả hai lượt đều thiếu bước đối chiếu nội dung sau khi đóng và mở lại, nên chưa đủ cho V37.

Hai lượt này chạy tác vụ PDF trên nhóm luồng chung. [Ứng dụng](../../app/src/sheet/output/exporter.cpp) dùng một luồng riêng có ưu tiên thấp. [Bài thử](../../app/benchmarks/soak.h) đã chuyển sang cùng cách chạy tác vụ như ứng dụng.

## V37 · 30 phút trên 10 tab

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
