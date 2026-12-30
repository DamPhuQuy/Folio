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

## Lượt bị gián đoạn

Hai lượt tải ở 1180 × 800 dừng tại 244,412 giây (188 vòng hoàn chỉnh) và 624,431 giây (485 vòng). Lượt đầu thiếu mẫu DRM. Lượt sau dừng do SIGTERM và có một lần trượt ở vòng 129. P99 là 52,485 ms, khoảng cập nhật 55,342 ms và bước chuẩn bị khung mất 40,756 ms. Chưa xác định được nguyên nhân của lần trượt. Kiểm tra tính toàn vẹn SQLite và khóa ngoại đạt trên toàn bộ 20 tệp còn lại. Cả hai lượt đều thiếu bước đối chiếu nội dung sau khi đóng và mở lại, nên chưa đủ cho V37.

Hai lượt này chạy tác vụ PDF trên nhóm luồng chung. [Ứng dụng](../../app/src/sheet/output/exporter.cpp) dùng một luồng riêng có ưu tiên thấp. [Bài thử](../../app/benchmarks/soak.h) đã chuyển sang cùng cách chạy tác vụ như ứng dụng.
