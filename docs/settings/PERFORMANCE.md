# Folio · Kế hoạch đo hiệu năng Settings

[Đặc tả](SPEC.md) Q30 và Q50 quy định điều kiện nghiệm thu. [Nhật ký nghiệm thu](VERIFICATION.md) ghi trạng thái và phạm vi đã đo.
Ở [M0](PLAN.md), đo lại bản Release `b243162` trước khi thêm Settings.
Đo lại từng ca bị ảnh hưởng sau mỗi thay đổi về nhập bút, dựng hình hoặc lưu nền.
Ở M8, chạy toàn bộ trên từng nền tảng và ghi bằng chứng vào [VERIFICATION.md](VERIFICATION.md).

Xem [kết quả đo lại F–I](#đo-lại-sau-khi-sửa-ngày-27122026) sau các thay đổi về chuyển trang, dựng nét, thanh công cụ và hộp thoại Settings.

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
Tách kết quả Linux x86-64 và Windows x64. Chạy lần lượt, để cửa sổ hiện trên màn hình.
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
./out/app/ink-benchmark --settings --fixed
./out/app/ink-benchmark --settings --fixed --idle
./out/app/ink-benchmark --dense --fixed
./out/app/ink-benchmark --settings --fixed --preset responsive
./out/app/ink-benchmark --settings --fixed --preset smooth
./out/app/ink-benchmark --settings --fixed --preset custom-min
./out/app/ink-benchmark --settings --fixed --preset custom-max
```

- Chạy `ink-tests` trong phiên đồ họa để so sánh điểm ảnh trên GPU. CTest chạy ngoài màn hình bỏ qua phần này.
- [Bộ đo](../../app/benchmarks/ink_benchmark.cpp) mặc định dùng thư viện cũ. Có nét tô sáng 400 mẫu trên trang trống và trang 1.000 nét. `--resume-ui` dùng cửa sổ chính với thư viện tạm, nghỉ 1 và 2 giây.
- `--documents` mở 10 tệp 1.000 trang tại trang 501, chuyển tab 30 lần và ghi bộ đếm bộ nhớ. Mốc khởi động tính từ đầu hàm `main` của bộ đo. Cần đo thêm khởi động ứng dụng thật và phục hồi các tab nạp theo nhu cầu.
- Mỗi lượt `--resume-documents` có 18 lần viết tiếp, gồm ba bút × ba khoảng nghỉ × hai lần, 100 mẫu mỗi nét ở 200 Hz danh định. Kiểm tra số trang PDF và lượt sao lưu để xác nhận [tác vụ nền](../../app/benchmarks/documents.h) thực sự chạy. Ghi `saved_ago` để nhận biết lần chạm khi chưa lưu xong.

## Bộ đo Settings và ca cần bổ sung

Dùng `QT_FORCE_STDERR_LOGGING=1` trên Linux để ghi nhật ký khi Qt chuyển thông báo sang systemd.
`--fixed` yêu cầu 1.180 × 800. Đối chiếu kích thước, DPR và tần số quét thực tế trong nhật ký.
Dựng đối chứng từ cây nguồn sạch của `b243162` với cùng hai tệp đo `app/benchmarks/ink_benchmark.cpp` và `app/benchmarks/settings.h`.
Chạy `ink-benchmark --settings-baseline --fixed` cho đối chứng và `ink-benchmark --settings --fixed` cho bản mới.
Bộ đo chờ cùng thời lượng ở hai phía. Bản mới mở vùng thử, viết, tẩy, tô sáng, xóa và đóng hộp thoại mười lần. Kiểm tra số nét, trạng thái lưu của trang chính và vòng đời vùng thử.
Mỗi bút có một nét khởi động và một nét 400 mẫu tính CPU. `--idle` thêm hai khoảng nghỉ 60 giây.
`--dense` thử Pen và Highlighter trên hai trang liên tiếp. Tùy chọn `--preset` cũng dùng được với `--resume-documents`.
Với `custom-max`, bút tô sáng dùng 20 mm và độ đậm 80%. Khi một lượt trượt, đọc `gap_sample` để tìm điểm bắt đầu của khung hình có khoảng cập nhật dài nhất. `input_interval` là thời gian giữa hai lần gửi mẫu liên tiếp, bằng 0 ở mẫu đầu. `to_sync` tính từ lúc gửi, sau đó là các giai đoạn đồng bộ, chuẩn bị, dựng hình và gửi khung hình. Dòng `saved_ago` chỉ theo dõi lưu tự động ở các ca `--resume-ui` và `--resume-documents`.
Từ lượt F, `sample_span` đo thời gian giữa mẫu đầu và cuối, `max_input_interval` là khoảng gửi mẫu dài nhất và `longest_dispatch` là thời gian dài nhất trong một lần gửi sự kiện chạm hoặc di chuyển. Khi trượt hoặc `max_gap` vượt 33,3 ms, bộ đo ghi thêm số mẫu gộp và thời gian tới `UpdateRequest`, `afterAnimating`, `beforeFrameBegin` ở khung có khoảng cập nhật dài nhất. Các mốc này cùng tính từ mẫu đầu trong khung. Giá trị −1 nghĩa là chưa thấy mốc tương ứng từ lúc nhận mẫu.

Các phép đo này cần được bổ sung bằng các kiểm tra dưới đây.

| Ca | Cách thực hiện và bằng chứng |
|---|---|
| Cảm giác viết Q21–Q24 | Lặp các chuỗi viết tiếp và nét dài trên `.folio` cho Natural, Responsive, Smooth và Custom tại hai biên. Ghi giá trị thực tế đã nạp. Thử chấm, dấu tiếng Việt, đổi áp lực, tô chồng ở 20 mm và 80% độ đậm. Kiểm tra số nét, độ bám, màu và Undo sau khi mở lại. |
| Trang dày | Hai trang Letter ở 50%, trang đầu 5.000 nét × 200 mẫu, trang kế trống. Đo riêng chạm lại cùng trang và chạm sang trang kế sau sửa. Thử 65 ms khi còn chờ lưu và 1, 2, 5 giây. Ghi trạng thái lưu và bộ đệm đích. Mốc 65 ms dùng chẩn đoán riêng. |
| Cursor và giao diện Q25–Q27, Q46, Q49 | Đo hover, tiếp xúc và nhấc bút, chuyển chuột và stylus, zoom, đổi DPI. Đếm lần tạo cursor và đọc cấu hình khi thông số giữ nguyên. Thử Light, Dark, Adaptive Paper, theme cá nhân và Focus. Ghi thời gian từ lúc áp dụng đến khung hình đúng màu và độ trễ nét đầu sau đổi. |
| Phiên Q28, Q38 | Mở lại 10 tab, đo đến khi viết được trên tab chính. Ghi số trang giải mã, thời gian kích hoạt tab chưa nạp và tab đã nạp riêng, `cache_bytes`, `undo_bytes` và RAM sau khi đóng. |
| Vùng thử Q24 | Mở lần đầu, viết và tẩy thử, xóa vùng thử, đóng rồi lặp 10 lần. Kiểm tra tài nguyên được giải phóng sau khi đóng. Nét thử không làm thay đổi tài liệu, thêm bước Undo hay kích hoạt tự lưu. |

## Quy trình so sánh đề xuất

Chạy ít nhất năm cặp đối chứng và bản mới, đảo thứ tự giữa các cặp.
Giữ nguyên tệp đầu vào, chuỗi sự kiện, tỉ lệ và chế độ nền. Giữ mọi lượt đo độ trễ, kể cả lần đầu.

**CPU khi viết.** Với Natural, phát cùng một chuỗi nét cố định trên từng bản.
Từ lần chạm đầu tới khung hình cuối sau nhấc bút, cộng thời gian CPU chế độ người dùng
và hệ thống của mọi luồng. Tính trung vị của `100 × (CPU mới / CPU gốc − 1)` theo cặp cho từng ca.
Đo khi chỉ viết để xét mức 5%. Báo cáo tải xuất và sao lưu riêng vì số tác vụ hoàn tất có thể khác nhau.

**RAM của Settings.** Lấy RAM thường trú hiện thời của tiến trình tại cùng trang sau khi giao diện ổn định.
Dùng RSS trên Linux, working set trên Windows. Tính `RAM mới − RAM gốc`.
Đối chứng luôn đóng hộp thoại. Đo bản mới trước mở, đang mở và sau đóng.
Lấy trung vị chênh lệch theo cặp ở từng trạng thái, kiểm tra cả sau chu kỳ thứ mười.
Ghi thêm đỉnh tiến trình và xu hướng tăng qua các lần mở.

**Khi rảnh.** Sau khi tự lưu xong, để yên 60 giây mỗi trạng thái Settings đóng và mở.
Ghi số khung hình, lần đánh thức và thời gian CPU. Phân biệt lịch sao lưu vốn có với cập nhật do Settings tạo ra.

Trên Linux, dùng `cpu_ms` theo từng bút và `resident_mib` theo từng chu kỳ. Dòng cuối của bộ đo ghi CPU toàn lượt và RSS đỉnh, tách riêng với hai chỉ số trên.
Ghi công cụ đo của từng hệ điều hành, giữ nhật ký từng lượt và đánh dấu **chưa đo** nếu thiếu bằng chứng.

## Linux ngày 27/12/2026

Máy thử chạy Omarchy x86-64 trên Ryzen 7 8840HS với Radeon 780M, chế độ nguồn Balanced. Hai bản Release dùng GCC 16.2.1 và Qt 6.12.1. Dùng Wayland 60 Hz, sự kiện bút mô phỏng 200 Hz danh định. Xem [nhật ký từng lượt](measurements/linux-2026-12-27.txt) để kiểm tra kích thước và DPR. Đối chứng dùng mã ứng dụng `b243162`. Đầu nhật ký ghi dấu vân tay mã nguồn B và E.

**Lượt A.** Cả năm cặp đều ở 1.180 × 800, DPR 1. CPU Calligraphy tăng 6,456%, Pen tăng 3,438%, Highlighter tăng 1,049%. Một lượt Pen có khoảng cập nhật 51,478 ms. RAM sau 10 lần đóng hộp thoại giảm 6,390 MiB so với đối chứng. Lượt này mới mở vùng thử trống. Trong thư viện cũ, thước đạt 67,123 ms và A0 đạt 50,922 ms ở khoảng cập nhật lớn nhất. Ba nhóm viết tiếp trên tài liệu không tải nền, xuất PDF, sao lưu riêng đều đạt 18/18. Lượt kết hợp dừng khi chuyển sang dựng bản B, chỉ có hai mẫu chạm đầu nên không tính là đạt.

**Lượt B.** Sau khi sửa giao diện, màu mực, đồng bộ nhiều cửa sổ và lưu phiên, cả hai bản dùng cùng bộ đo có dấu thời gian của các khung hình. Bản mới thực hiện đủ các thao tác trong vùng thử. Sáu cặp đã chạy, dùng cặp 1, 2, 3, 5, 6 để tính chênh lệch vì cả hai bên cùng 1.180 × 800, DPR 1. Cặp 4 có DPR 1 và 2, vẫn giữ nguyên trong nhật ký và thống kê độ trễ.

| Lượt B, Natural | Trung vị chênh lệch theo cặp | Ngưỡng | Kết quả |
|---|---:|---:|---|
| CPU Calligraphy | −8,466% | +5% | Đạt |
| CPU Pen | +5,280% | +5% | Không đạt |
| CPU Highlighter | −1,830% | +5% | Đạt |
| CPU tổng ba bút | −1,245% | Theo dõi | Xét từng bút riêng |
| RAM trước khi mở | −19,238 MiB | +5 MiB | Đạt |
| RAM đang mở lần 1 | −7,047 MiB | +30 MiB | Đạt |
| RAM đang mở lần 10 | −6,137 MiB | +30 MiB | Đạt |
| RAM sau khi đóng lần 10 | −6,141 MiB | +5 MiB | Đạt |

Các mức RAM trên là chênh lệch RSS hiện thời với đối chứng. RSS đỉnh báo qua `getrusage` của năm cặp cùng DPR lên tới 208,4 MiB ở bản thử và 204,3 MiB ở đối chứng. Ảnh nền Letter kẻ dòng giảm từ 32.350.000 xuống 8.087.500 byte nhờ bảng màu. Con số này chỉ tính nền giấy.

Ở lượt B, CPU Pen dao động từ −5,87% đến +13,48%. Mức tăng trung vị vượt giới hạn 0,28 điểm phần trăm. Kết quả giữa hai lượt A và B cũng dao động. Chưa thể xác định một nguyên nhân duy nhất.

Trong sáu lần chạy mỗi bản, cả đối chứng lẫn bản thử đạt 16/18 nét dài. Ở cặp 1 của bản thử, Calligraphy có P99 40,617 ms. Khung hình chậm nhất bắt đầu tại mẫu 285, chờ 49,639 ms trước đồng bộ. Ở cặp 5, khoảng cập nhật là 56,834 ms ngay sau chạm đầu. Mẫu thứ hai mất 51,150 ms tới đồng bộ và 0,677 ms ở bước gửi khung hình. Pen của đối chứng cũng có một lần chờ 51,675 ms trước đồng bộ. `to_sync` bao gồm cả phân phối sự kiện nên các dấu thời gian này chưa đủ để quy nguyên nhân cho trình điều khiển, bộ dựng hình hay mã ứng dụng.

### Độ trễ khi viết tiếp ở lượt B

Mỗi cột thời gian là giá trị lớn nhất của từng chỉ số trong nhóm, đơn vị ms. Các nhóm tài liệu dùng trang 501 của tệp 1.000 trang, cửa sổ 1.180 × 800, DPR 1. Khoảng nghỉ là 1, 2 hoặc 5 giây.

| Tải nền | Lượt đạt | Chạm đầu | P99 | Khoảng cập nhật | Tác vụ hoàn tất |
|---|---:|---:|---:|---:|---|
| Không tải | 17/18 | 4,131 | 41,631 | 47,476 | — |
| PDF | 18/18 | 3,462 | 17,904 | 22,410 | 1.885 trang |
| Sao lưu | 17/18 | 3,390 | 42,666 | 51,751 | 14.085 lượt |
| PDF và sao lưu | 18/18 | 3,538 | 21,186 | 32,055 | 1.826 trang và 13.199 lượt |

Cả 72 lần chạm đầu đều dưới 33,3 ms. Hai nét Pen trượt ở phần sau của nét nên chỉ 70/72 lượt đạt toàn bộ điều kiện. Khi nghỉ 2 giây và không có tải nền, chạm đầu 1,091 ms, mẫu 33 chờ 45,007 ms tới đồng bộ. Khi nghỉ 1 giây và có sao lưu, chạm đầu 1,055 ms, mẫu 16 chờ 45,931 ms tới đồng bộ.

- Cửa sổ chính dùng thư viện cũ đạt 11/12 lượt, P99 cao nhất 40,799 ms. Bộ đo độc lập ở 1.896 × 1.002 đạt 19/20, khoảng cập nhật lớn nhất 52,868 ms khi viết nét ngắn trên trang dày.
- Mở 10 tài liệu mất tối đa 152,897 ms mỗi tệp. Chuyển tab đã nạp mất tối đa 17,384 ms. Bộ đếm bộ đệm cao nhất 207,78 MiB, về 0 khi đóng hết tab. Các số liệu này tách biệt với đỉnh RSS của tiến trình.
- Trang 5.000 nét ở 50% đạt 12/16. Chạm lại cùng trang đạt 8/8. Chạm sang trang kế với Pen sau 65 ms mất 38,587 ms, đây là ca chẩn đoán riêng. Với Highlighter sau 1, 2 và 5 giây, thời gian lần lượt là 34,354, 36,938 và 42,304 ms. Riêng ca 2 giây có 20,408 ms đồng bộ và 11,224 ms từ sau đồng bộ tới trước khi dựng hình.

### Preset và trạng thái rảnh ở lượt B

| Preset, một nét 400 mẫu mỗi bút | Lượt đạt | P99 cao nhất (ms) | Khoảng cập nhật dài nhất (ms) |
|---|---:|---:|---:|
| Responsive | 2/3 | 28,095 | 52,035 |
| Smooth | 3/3 | 17,831 | 36,901 |
| Custom ở biên dưới | 3/3 | 21,496 | 33,385 |
| Custom ở biên trên | 3/3 | 17,471 | 25,508 |

Pen ở Responsive trượt tại mẫu 253. Việc đo nét dài chưa bao phủ toàn bộ tổ hợp nghỉ và tải nền của mỗi preset. Trong hai khoảng nghỉ 60 giây, không có khung hình mới. CPU toàn tiến trình dùng 8,612 ms khi đóng Settings và 7,390 ms khi mở vùng thử. Chưa đếm lần đánh thức ở cấp hệ điều hành.

Khởi động cửa sổ bộ đo trong sáu cặp B mất tối đa 274,247 ms ở bản thử. Thời gian này chưa bao gồm phục hồi phiên thật với mười tab hoặc lần đầu nâng cấp.

### Thử nghiệm chuyển trang và xuất PDF

**C và D đã bỏ.** C tái sử dụng texture giấy trên GPU sau khi so sánh hai ảnh bằng toán tử bằng của QImage. Kết quả chỉ 8/16 ca trên trang dày đạt, chạm sang trang kế chậm nhất 73,536 ms. D so sánh bảng màu và khối chỉ số riêng, đạt 12/16. Với Highlighter sau 2 giây, D vẫn mất 47,194 ms khi chuyển trang. Đã trả phần dựng canvas về đúng mã B. Giữ kiểm thử GPU kiểm tra chuyển trang không sót mực, đổi bảng màu và thay điểm ảnh.

**E là bản giữ lại.** So với B, chỉ đường xuất PDF đổi cách nhận biết hai ảnh giấy giống nhau. Ảnh Indexed8 phải có cùng kích thước, số byte, bảng màu và toàn bộ chỉ số điểm ảnh. Nếu khác, bộ xuất dùng ảnh riêng. Có thêm kiểm thử cho cả hai trường hợp đổi màu và đổi điểm ảnh. Lặp lại hai tải có PDF và ca trang dày. Các số đo CPU, RAM, trạng thái rảnh và tải không có PDF ở trên thuộc lượt B.

| Lượt E | Lượt đạt | Chạm đầu tối đa (ms) | P99 cao nhất (ms) | Khoảng cập nhật tối đa (ms) | Tác vụ |
|---|---:|---:|---:|---:|---|
| PDF | 17/18 | 3,006 | 36,710 | 44,578 | 62.883 trang |
| PDF và sao lưu | 17/18 | 2,848 | 46,952 | 52,854 | 61.475 trang và 12.123 lượt sao lưu |

Khi lặp tài liệu 1.000 trang chủ yếu cùng nền trong khoảng một phút, bộ đếm tiến độ PDF tăng từ 1.885 lên 62.883 trang. Số trang có tính cả tác vụ cuối đang dở. Tốc độ này phụ thuộc mức độ trùng nền và lượng mực của tệp thử. Với tải PDF, Highlighter sau 2 giây có chạm đầu 3,006 ms, trượt P99 ở phần sau của nét. Khi chạy cả hai tác vụ, Calligraphy sau 1 giây có chạm đầu 0,900 ms, mẫu 21 chờ 49,405 ms tới đồng bộ.

Trang dày ở lượt E đạt **10/16** nếu tính cả bốn ca chẩn đoán 65 ms, **8/12** khi chỉ tính nghỉ 1, 2 và 5 giây. Sau 2 giây, Pen và Highlighter trên cùng trang mất 0,660 và 1,360 ms cho điểm đầu. Khi chạm sang trang kế, các số đo tương ứng là 35,761 và 43,008 ms. Hai bản B và E chạy cùng mã canvas. Chênh lệch giữa các lượt khi không xuất PDF chưa đủ để gán nguyên nhân cho thay đổi ở bộ xuất.

**Kết luận ở lượt E.** Chưa đạt Q30. Các điểm cần xử lý tiếp gồm chi phí đồng bộ khi chuyển trang dày, thời gian chờ trước đồng bộ trong nét và mức CPU của Pen. Chưa đủ bằng chứng Q50 để phát hành.

## Đo lại sau khi sửa ngày 27/12/2026

[Nhật ký F–I](measurements/linux-2026-12-27-recheck.txt) giữ từng lần chạy, gồm cả các lần trượt. Cùng máy, bản Release, hệ số điểm ảnh 1 và cửa sổ 1.180 × 800 ở 60 Hz. Đối chứng là `b243162` với cùng mã đo. Mỗi nhóm Natural so sánh năm cặp cùng điều kiện, đảo thứ tự chạy, mỗi bút 400 mẫu. Tách kết quả desktop Hyprland có ba màn hình khỏi phiên Sway chỉ có một đầu ra ảo. Cả hai dùng GPU Radeon 780M. Bộ đo gửi sự kiện tablet mô phỏng vào cửa sổ thật của Qt. Không suy từ `frameSwapped` ra thời điểm điểm ảnh sáng trên màn hình.

### Chuyển trang dày và chi phí dựng nét

Khi chạm sang trang kế tiếp, bản E giải phóng ngay lớp chứa hàng nghìn nét của trang cũ. Bản F ẩn lớp cũ, giữ tối đa một lớp chờ giải phóng sau 200 ms ngừng viết hoặc đến lần nạp trang khác. Thử nghiệm ban đầu cho thấy lớp nền mới có thể che nét vừa viết. Đã cố định thứ tự lớp và kiểm tra điểm ảnh trên GPU khi chạm, sau nhấc bút và sau Undo. Bộ đo kiểm cả số nét tăng thêm đúng một trên trang đích.

| Hyprland, trang 5.000 nét × 200 mẫu ở zoom 50% | E | F |
|---|---:|---:|
| Đạt cả ba ngưỡng, kể cả 4 ca 65 ms | 10/16 | 16/16 |
| Đạt khi nghỉ 1, 2 hoặc 5 giây | 8/12 | 12/12 |
| Chạm sang trang kế sau 2 giây, Pen | 35,761 ms | 19,016 ms |
| Chạm sang trang kế sau 2 giây, Highlighter | 43,008 ms | 24,277 ms |
| Highlighter trong ca trên, đồng bộ | 24,000 ms | 15,124 ms |
| Highlighter trong ca trên, hết đồng bộ đến trước khi dựng | 10,133 ms | 0,005 ms |

Ở lượt F, cùng trang sau 2 giây mất 1,244 ms với Pen và 1,176 ms với Highlighter. RSS đỉnh của toàn tiến trình ở ca trang dày là 717,4 MiB, ở E là 717,2 MiB. Bộ đếm bộ đệm trang và ảnh thu nhỏ của F tối đa 54,18 MiB. Bộ đếm này không tính toàn bộ tài nguyên đồ họa và bộ nhớ của tiến trình.

Đường dựng nét tính pháp tuyến một lần tại chỗ nối. Kiểm thử bốn đoạn cong đếm năm lần tính thay cho tám. Đầu bút đứng yên với bán kính không đổi vẫn giữ áp lực mới nhất mà không yêu cầu dựng lại hình học. Các thay đổi này giữ cùng cách dựng nét trên màn hình và khi xuất. Chuỗi 400 mẫu luôn di chuyển, vì thế không đo riêng được lợi ích khi bút đứng yên.

### CPU và RAM

Bản F vẫn nạp font thay thế cho biểu tượng trong Settings. Ảnh chụp `/proc/<pid>/smaps` trước và sau mở vùng thử trên Sway cho thấy thêm 6.776 KiB từ Iosevka Nerd Font và tăng cả vùng heap. Bản G chỉ thay ba ký tự ngoài bộ chữ Nunito bằng đường vẽ của `ActionButton`, giữ tên truy cập. Không còn phần tăng từ tệp font này trong lần kiểm lại. Chênh lệch RSS tổng bao gồm cả bộ cấp phát và cache. Không thể quy toàn bộ chênh lệch cho kích thước tệp font.

G có lỗi vẽ biểu tượng bên dưới vùng cuộn khi dùng bộ dựng hình phần mềm ở 750 × 480. H giới hạn phần vẽ đó trên bộ dựng phần mềm. [Kiểm thử giao diện](../../app/tests/qml/ui_tests.cpp) so sánh trực tiếp ảnh nút Done trước và sau khi chuyển sang Writing. Đường xử lý bút không đổi từ F tới H.

| Trung vị chênh lệch với đối chứng | F · Sway | G · Sway | G · Hyprland | H · Hyprland | I · Hyprland |
|---|---:|---:|---:|---:|---:|
| CPU Calligraphy | +1,856% | +1,094% | −4,838% | −0,374% | +0,158% |
| CPU Pen | +2,218% | +4,058% | +1,325% | +8,530% | −2,776% |
| CPU Highlighter | +2,171% | −0,653% | +2,123% | +0,781% | −1,529% |
| CPU tổng ba bút | +2,776% | +0,301% | +0,127% | +1,713% | −3,352% |
| RSS trước mở | −18,621 MiB | −19,387 MiB | −18,941 MiB | −19,160 MiB | −19,758 MiB |
| RSS mở lần 1 | +8,105 MiB | −14,953 MiB | −13,339 MiB | −13,504 MiB | −13,082 MiB |
| RSS đóng lần 1 | +8,098 MiB | −14,961 MiB | −13,347 MiB | −12,922 MiB | −11,680 MiB |
| RSS mở lần 10 | +8,504 MiB | −13,824 MiB | −12,808 MiB | −13,516 MiB | −13,086 MiB |
| RSS đóng lần 10 | +8,492 MiB | −13,836 MiB | −12,820 MiB | −12,934 MiB | −11,691 MiB |

F vượt ngưỡng RAM khi đóng. G đạt cả CPU và RAM trên hai môi trường trong các lượt so sánh này. CPU từng cặp có dao động, chẳng hạn Pen trên Sway ở G từ −1,16% tới +8,59%. Vẫn dùng trung vị CPU theo nét như đã định, giữ mọi lượt độ trễ và không chia CPU cho số khung. Hai bản F và G dùng cùng đường nhận bút nên chênh lệch CPU giữa chúng không chứng minh lợi ích của việc đổi biểu tượng khi đang viết.

Lượt H trên desktop vượt ngưỡng CPU riêng của Pen với trung vị +8,530%. H và G dùng cùng cách dựng nét. Khi đo H, ở cặp 2, Pen gửi 143 khung so với 145 của đối chứng và vẫn tốn 151,616 so với 124,400 ms CPU. Chênh lệch số khung không giải thích được toàn bộ biến động.

Lượt I dùng lại lớp hình của thanh công cụ khi nét mực thay đổi. Qt cập nhật lớp này khi chính thanh công cụ thay đổi. Bộ dựng phần mềm và cửa sổ rộng hơn 4.096 điểm ảnh vật lý vẫn vẽ trực tiếp. Bật khử răng cưa 4 mẫu cho lớp, giữ cách lấy mẫu bút và lịch gửi khung hình cũ. Sau khi kiểm thử so ảnh trên GPU có một lần lệch ở H, đặt cùng tiêu điểm trên nút Done trước khi chụp. Thay đổi này chỉ nằm trong bộ kiểm thử.

H và I mỗi bản chạy bảy cặp. Khi so CPU và RAM, dùng cặp 2, 3, 4, 6, 7 ở H và 1, 3, 5, 6, 7 ở I vì các cặp còn lại báo khác DPR lúc khởi động. Giữ cả 21 nét mỗi bản để tính độ trễ. Với I, CPU Pen giảm từ 1,135% đến 6,215% trong cả năm cặp cùng DPR. Tính thêm hai cặp lệch DPR để kiểm tra độ nhạy thì trung vị CPU Pen ở I vẫn là −2,776%. Khi đóng Settings lần 10, RSS của I thấp hơn đối chứng 11,691 MiB. Chi phí lớp thanh công cụ trong bộ nhớ GPU chưa được tách khỏi các tài nguyên khác.

### Độ trễ theo môi trường

Các cột thời gian ghi giá trị lớn nhất trong từng nhóm. Mỗi ngưỡng áp dụng riêng cho từng lượt. Bộ đo độc lập không yêu cầu chạm khi vừa tạo đối tượng phải đạt ngưỡng dành cho viết tiếp sau nghỉ.

| Bản, môi trường và ca | Lượt đạt | Chạm đầu (ms) | P99 (ms) | Khoảng cập nhật (ms) |
|---|---:|---:|---:|---:|
| F · Hyprland · trang dày | 16/16 | 27,028 | 28,286 | 33,888 |
| F · Hyprland · thư viện cũ | 12/12 | 14,697 | 17,976 | 46,923 |
| F · Hyprland · PDF và sao lưu | 17/18 | 3,118 | 43,501 | 51,698 |
| G · Sway · trang dày | 16/16 | 28,677 | 20,772 | 28,677 |
| G · Sway · thư viện cũ | 12/12 | 3,722 | 16,804 | 18,483 |
| G · Sway · tài liệu không tải | 18/18 | 3,513 | 16,578 | 18,660 |
| G · Sway · PDF | 18/18 | 3,711 | 17,545 | 17,865 |
| G · Sway · sao lưu | 18/18 | 3,759 | 16,475 | 17,630 |
| G · Sway · PDF và sao lưu | 18/18 | 3,498 | 16,680 | 17,738 |
| G · Sway · ba bút Natural | 15/15 | 2,426 | 16,539 | 27,644 |
| G · Sway · bộ đo độc lập | 20/20 | 35,742 | 25,988 | 35,742 |
| G · Sway · Responsive, Smooth, Custom min và max | 12/12 | 2,013 | 16,637 | 20,804 |
| G · Hyprland · ba bút Natural | 15/15 | 1,853 | 21,830 | 34,803 |
| G · Hyprland · trang dày | 16/16 | 25,530 | 30,450 | 39,306 |
| G · Hyprland · PDF và sao lưu | 18/18 | 2,783 | 17,814 | 20,413 |
| H · Hyprland · ba bút Natural | 21/21 | 3,048 | 24,099 | 34,499 |
| H · Hyprland · trang dày | 16/16 | 27,855 | 29,118 | 35,245 |
| H · Hyprland · PDF và sao lưu | 18/18 | 3,029 | 27,722 | 34,762 |
| I · Hyprland · ba bút Natural | 21/21 | 3,589 | 24,939 | 36,098 |
| I · Hyprland · trang dày | 16/16 | 27,009 | 31,238 | 35,853 |
| I · Hyprland · PDF và sao lưu | 18/18 | 4,277 | 27,886 | 32,507 |
| I · Sway · viết tiếp trên tài liệu, bốn tải | 72/72 | 4,373 | 16,886 | 21,629 |
| I · Sway · bốn preset | 12/12 | 3,253 | 16,897 | 22,241 |
| I · Sway · Natural trước phép đo khi rảnh | 3/3 | 2,362 | 16,713 | 22,261 |

Ở G trên desktop, nghỉ 2 giây rồi chạm lại cùng trang mất 1,320 ms với Pen và 1,630 ms với Highlighter. Chạm sang trang kế lần lượt mất 25,530 ms và 18,737 ms. Hai lần đo F và G cùng cho thấy cải thiện so với E. Mức giảm cụ thể dao động giữa các lần chạy.

Ở H, cùng trang sau 2 giây mất 1,107 ms với Pen và 1,022 ms với Highlighter. Khi chạm sang trang kế mất 23,190 ms và 19,958 ms. Chạm đầu chậm nhất trong 16 ca là 27,855 ms. RSS đỉnh là 718,2 MiB.

Ở I, Pen và Highlighter sau 2 giây trên cùng trang mất 1,019 ms và 1,251 ms. Khi chạm sang trang kế, Pen giảm từ 35,761 ms ở E xuống 19,896 ms, Highlighter giảm từ 43,008 ms xuống 20,980 ms. Đạt đủ 16/16 ca với RSS đỉnh 717,9 MiB. Thử giao diện Qt Quick trên GPU ba lần sau khi cố định tiêu điểm, mỗi lần đạt 8/8 mục QtTest tính cả khởi tạo và kết thúc.

Trên Sway, cả 72 lượt viết tiếp trên tài liệu sau khi nghỉ 1, 2 và 5 giây đều đạt. Khi chạy cùng lúc, hai tác vụ xử lý 62.234 trang PDF và 12.151 lần sao lưu bộ tệp thử. Ở bộ đo độc lập, chạm ngay sau khi tạo vùng viết mất 34,564 ms và lần đầu dùng thước mất 35,742 ms. Đây là hai ca cần theo dõi thêm dù P99 và khoảng cập nhật đạt. Tệp 1.000 trang mở tại trang 501 trong tối đa 32,485 ms, chuyển tab đã nạp tối đa 17,014 ms. Khi chuyển qua 10 tệp, bộ đệm trang và ảnh thu nhỏ đạt 192,69 MiB rồi về 0 khi đóng hết.

### Khoảng chờ giữa nét trên desktop

Ở lượt F trên Hyprland, Pen sau 2 giây khi xuất PDF và sao lưu có chạm đầu 1,063 ms. Mẫu 73 bắt đầu một khung chứa 10 mẫu. Khoảng gửi mẫu tối đa cả nét là 5,930 ms, thời gian xử lý mỗi sự kiện chạm hoặc di chuyển tối đa 0,140 ms. Từ mẫu 73 đến `UpdateRequest` mất 47,531 ms, đến đồng bộ là 47,709 ms và tới `frameSwapped` là 48,573 ms. Khoảng cách giữa hai khung lên tới 51,698 ms.

Trong [Qt Wayland 6.12.1](https://github.com/qt/qtbase/blob/v6.12.1/src/plugins/platforms/wayland/qwaylandwindow.cpp#L1630-L1652), yêu cầu cập nhật có thể chờ callback của khung trước. Riêng `to_update` bao gồm cả thời gian xếp hàng của Qt. Các mốc này chưa đủ để tách độ trễ của compositor khỏi Qt. Giữ cách cập nhật khi hình học thay đổi và không ép vẽ vòng lặp trong thời gian rảnh.

Lặp lại tải kép trên Hyprland ở G đạt 18/18. Lượt chẩn đoán riêng với WAYLAND_DEBUG=client và qt.qpa.wayland.backingstore cũng đạt 18/18. Trong lần chờ dài nhất đo được ở lượt chẩn đoán, Wayland trả callback sau 32,487 ms từ lúc gửi khung trước, Qt giao yêu cầu cập nhật khoảng 30 ms sau khi yêu cầu. Dấu thời gian của Qt làm tròn theo ms. Có bảy mẫu ở khung này. Không tái hiện được đúng lần chờ 47,531 ms của F trong nhật ký giao thức. Chỉ đính kèm số liệu thời gian đã lọc, bỏ thông tin phiên làm việc.

### Kết luận lượt I

Bản I trên Hyprland đạt cả 55 lượt ở ba nhóm đo lại. Khi đồng thời xử lý 64.501 trang PDF và 12.541 lượt sao lưu, chạm đầu tối đa 4,277 ms, P99 lớn nhất 27,886 ms và khoảng cập nhật tối đa 32,507 ms. CPU và RSS đạt ngưỡng ở năm cặp cùng điều kiện. Độ trễ vẫn phụ thuộc lịch giao khung hình và chưa có đủ bằng chứng khẳng định lần chờ của F không thể tái diễn.

Trên Sway, I đạt 72/72 lượt viết tiếp sau 1, 2 và 5 giây với bốn tải, chạm đầu tối đa 4,373 ms. Trong hai khoảng nghỉ 60 giây không có khung hình mới. CPU toàn tiến trình dùng 1,505 ms khi đóng Settings và 0,685 ms khi mở vùng thử. Chưa đếm lần đánh thức ở cấp hệ điều hành.

Các phép đo trên dùng bản phát triển trước khi tăng phiên bản lên 0.2.0. Chưa nghiệm thu toàn bộ Q30 và Q50. Còn thiếu các tổ hợp từng preset với từng tải và khoảng nghỉ, bút thật, trợ năng bằng trình đọc màn hình, tất cả tổ hợp DPI và số đo hiệu năng trên Windows và macOS.

## Mốc lịch sử để điều tra hồi quy

[Báo cáo Linux](../documents/PERFORMANCE.md) tại `4923569` ghi 72/72 lượt viết tiếp đạt trên tài liệu ít mực.
Chạm đầu cao nhất 5,079 ms, P99 cao nhất 17,516 ms và khoảng cập nhật dài nhất 18,997 ms.
[Nhật ký thư viện cũ](../documents/measurements/linux-4923569.txt) tại `1f32691` ghi khoảng cập nhật tô sáng dài nhất 19,151 ms.
Đây là hai phép đo khác nhau trước khi đổi thanh công cụ. Dùng kết quả M0 trên cùng máy để nghiệm thu Settings.
