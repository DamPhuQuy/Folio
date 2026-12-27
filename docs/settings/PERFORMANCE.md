# Folio · Kế hoạch đo hiệu năng Settings

**Chưa đo.** [Đặc tả](SPEC.md) Q30 và Q50 quy định điều kiện nghiệm thu.
Ở [M0](PLAN.md), đo lại bản Release `b243162` trước khi thêm Settings.
Đo lại từng ca bị ảnh hưởng sau mỗi thay đổi về nhập bút, dựng hình hoặc lưu nền.
Ở M8, chạy toàn bộ trên từng nền tảng và ghi bằng chứng vào [VERIFICATION.md](VERIFICATION.md).

## Ngưỡng nghiệm thu

| Kịch bản | Điều kiện đạt |
|---|---|
| Khởi động | Từ khi khởi chạy đến khung hình đúng trang, nhận được nét đầu tiên ≤ 1 giây. Kiểm tra cả khôi phục phiên. |
| Viết ở 60 Hz | P99 từng lượt ≤ 33,3 ms. Khoảng cập nhật dài nhất ≤ 50 ms trong lúc viết. |
| Viết tiếp sau 1, 2 và 5 giây | Từng lần chạm đầu ≤ 33,3 ms cho cả ba bút. Giữ các ngưỡng khi xuất PDF, sao lưu và chạy đồng thời. |
| CPU khi viết với Natural | Thời gian CPU tăng ≤ 5% so với đối chứng cho cùng lượng nét và mẫu. |
| Để yên ứng dụng | Settings không tạo vòng lặp dựng hình, thăm dò hoặc đánh thức giao diện liên tục. |
| RAM tăng thêm so với đối chứng | Đóng Settings ≤ 5 MiB, kể cả sau khi đã mở. Mở Settings ≤ 30 MiB, tính cả vùng thử. |
| Bộ nhớ toàn phiên | Bộ đệm trang và ảnh thu nhỏ cộng lại ≤ 256 MiB. Undo và Redo cộng lại ≤ 256 MiB, độc lập với bộ đệm. |
| Tài liệu và tab | Giữ [điều kiện Q44–Q45 của tài liệu](../documents/SPEC.md). Mở trang cần viết trong tệp 1.000 trang trên SSD ≤ 1 giây. Đổi tab đã nạp ≤ 100 ms. |

Đo từ lúc gửi sự kiện đến `frameSwapped` của khung hình đầu tiên đã đồng bộ sự kiện đó.
Tính P99 theo từng chuỗi mẫu đã sắp xếp, lấy hạng `ceil(0,99 × N)` tính từ 1.
Tính cả khoảng từ lần chạm đầu đến lần cập nhật đầu trong `max_gap`. Loại khoảng nghỉ chủ động.
Một lần chạm vượt ngưỡng sau nghỉ vẫn trượt dù P99 đạt. Mất mẫu, mất nét hoặc sai trang cũng trượt.
Ghi riêng độ bám đầu bút, khoảng trễ hình học và quan sát bút thật. Số đo Qt dừng khi gửi khung hình.

## Đối chứng và cách chạy

So sánh hai bản trên cùng máy, SSD, chế độ nguồn, Qt, trình biên dịch, GPU, trình điều khiển
và hệ dựng hình. Ghi mã commit, hệ điều hành, kiến trúc, độ phân giải, tần số quét, tỉ lệ hiển thị
và kích thước cửa sổ. Bắt đầu với cửa sổ chính 1.180 × 800 ở 60 Hz, tỉ lệ 100%.
Tách kết quả Linux, Windows, macOS Intel và Apple Silicon. Chạy lần lượt, để cửa sổ hiện trên màn hình.
Dùng hồ sơ và tệp thử tạm riêng cho từng lượt. Tách khởi động nguội, khởi động lại và lần đầu nâng cấp.

Sau khi [dựng Release](../NATIVE.md#build-and-run), chạy các lệnh hiện có từ gốc kho.
Điều chỉnh đường dẫn đến thư mục `Release` và phần mở rộng `.exe` khi cần.

```sh
./out/app/ink-tests
./out/app/ink-benchmark
./out/app/ink-benchmark --resume-ui
./out/app/ink-benchmark --documents
./out/app/ink-benchmark --resume-documents
./out/app/ink-benchmark --resume-documents --export
./out/app/ink-benchmark --resume-documents --backup
./out/app/ink-benchmark --resume-documents --export --backup
```

- Chạy `ink-tests` trong phiên đồ họa để so sánh điểm ảnh trên GPU. CTest chạy ngoài màn hình bỏ qua phần này.
- [Bộ đo](../../app/benchmarks/ink_benchmark.cpp) mặc định dùng thư viện cũ. Có nét tô sáng 400 mẫu trên trang trống và trang 1.000 nét. `--resume-ui` dùng cửa sổ chính với thư viện tạm, nghỉ 1 và 2 giây.
- `--documents` mở 10 tệp 1.000 trang tại trang 501, chuyển tab 30 lần và ghi bộ đếm bộ nhớ. Mốc khởi động tính từ đầu hàm `main` của bộ đo. Cần đo thêm khởi động ứng dụng thật và phục hồi các tab nạp theo nhu cầu.
- Mỗi lượt `--resume-documents` có 18 lần viết tiếp, gồm ba bút × ba khoảng nghỉ × hai lần, 100 mẫu mỗi nét ở 200 Hz danh định. Kiểm tra số trang PDF và lượt sao lưu để xác nhận [tác vụ nền](../../app/benchmarks/documents.h) thực sự chạy. Ghi `saved_ago` để nhận biết lần chạm khi chưa lưu xong.

## Ca đo cần bổ sung

Các lệnh trên chưa tự chọn preset Settings, đo RAM của hộp thoại hoặc tách CPU riêng lúc viết.
Mở rộng bộ đo tại mốc triển khai từng tính năng. Với tính năng mới, đối chiếu cả trạng thái tắt và bật trên cùng bản.

| Ca | Cách thực hiện và bằng chứng |
|---|---|
| Cảm giác viết Q21–Q24 | Lặp các chuỗi viết tiếp và nét dài trên `.folio` cho Natural, Responsive, Smooth và Custom tại hai biên. Ghi giá trị thực tế đã nạp. Thử chấm, dấu tiếng Việt, đổi áp lực, tô chồng ở 20 mm và 80% độ đậm. Kiểm tra số nét, độ bám, màu và Undo sau khi mở lại. |
| Trang dày | Hai trang Letter ở 50%, trang đầu 5.000 nét × 200 mẫu, trang kế trống. Đo riêng chạm lại cùng trang và chạm sang trang kế sau sửa. Thử 65 ms khi còn chờ lưu và 1, 2, 5 giây. Ghi trạng thái lưu và bộ đệm đích. Mốc 65 ms dùng chẩn đoán riêng. |
| Cursor và giao diện Q25–Q27, Q46, Q49 | Đo hover, tiếp xúc và nhấc bút, chuyển chuột và stylus, zoom, đổi DPI. Đếm lần tạo cursor và đọc cấu hình khi thông số giữ nguyên. Thử Light, Dark, Adaptive Paper, theme cá nhân và Focus. Ghi thời gian từ lúc áp dụng đến khung hình đúng màu và độ trễ nét đầu sau đổi. |
| Phiên Q28, Q38 | Mở lại 10 tab, đo đến khi viết được trên tab chính. Ghi số trang giải mã, thời gian kích hoạt tab chưa nạp và tab đã nạp riêng, `cache_bytes`, `undo_bytes` và RAM sau khi đóng. |
| Vùng thử Q24 | Mở lần đầu, viết và tẩy thử, xóa vùng thử, đóng rồi lặp 10 lần. Kiểm tra tài nguyên vùng thử được giải phóng, không ghi vào tài liệu, Undo, Replay hay tự lưu. |

## Quy trình so sánh đề xuất

Chạy ít nhất năm cặp đối chứng và bản mới, đảo thứ tự giữa các cặp.
Giữ nguyên tệp đầu vào, chuỗi sự kiện, tỉ lệ và chế độ nền. Giữ mọi lượt đo độ trễ, kể cả lần đầu.

**CPU khi viết.** Với Natural, phát cùng một chuỗi nét cố định trên từng bản.
Từ lần chạm đầu tới khung hình cuối sau nhấc bút, cộng thời gian CPU chế độ người dùng
và hệ thống của mọi luồng. Tính trung vị của `100 × (CPU mới / CPU gốc − 1)` theo cặp cho từng ca.
Đo khi chỉ viết để xét mức 5%. Báo cáo tải xuất và sao lưu riêng vì số tác vụ hoàn tất có thể khác nhau.

**RAM của Settings.** Lấy RAM thường trú hiện thời của tiến trình tại cùng trang sau khi giao diện ổn định.
Dùng RSS trên Linux và macOS, working set trên Windows. Tính `RAM mới − RAM gốc`.
Đối chứng luôn đóng hộp thoại. Đo bản mới trước mở, đang mở và sau đóng.
Lấy trung vị chênh lệch theo cặp ở từng trạng thái, kiểm tra cả sau chu kỳ thứ mười.
Ghi thêm đỉnh tiến trình và xu hướng tăng qua các lần mở.

**Khi rảnh.** Sau khi tự lưu xong, để yên 60 giây mỗi trạng thái Settings đóng và mở.
Ghi số khung hình, lần đánh thức và thời gian CPU. Phân biệt lịch sao lưu vốn có với cập nhật do Settings tạo ra.

Trên Linux, dòng cuối của bộ đo hiện ghi CPU toàn lượt và RSS đỉnh. Hai số này không đủ để tính hai chênh lệch trên.
Ghi công cụ đo của từng hệ điều hành, giữ nhật ký từng lượt và đánh dấu **chưa đo** nếu thiếu bằng chứng.

## Mốc lịch sử để điều tra hồi quy

[Báo cáo Linux](../documents/PERFORMANCE.md) tại `4923569` ghi 72/72 lượt viết tiếp đạt trên tài liệu ít mực.
Chạm đầu cao nhất 5,079 ms, P99 cao nhất 17,516 ms và khoảng cập nhật dài nhất 18,997 ms.
[Nhật ký thư viện cũ](../documents/measurements/linux-4923569.txt) tại `1f32691` ghi khoảng cập nhật tô sáng dài nhất 19,151 ms.
Đây là hai phép đo khác nhau trước khi đổi thanh công cụ. Dùng kết quả M0 trên cùng máy để nghiệm thu Settings.
