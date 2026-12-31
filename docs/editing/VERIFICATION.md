# Folio v0.4.0 · Ma trận nghiệm thu chỉnh sửa

**RC11 đạt cả hai lượt thử tải 30 phút trên nguồn AC và 138/138 vòng khi thử lại với ba lần rút rồi cắm sạc.** Xem [V39](#v39--lỗi-và-giới-hạn-còn-lại) về lần trượt trước đó và các ca chưa xác minh, [V40](#v40--quyết-định-phát-hành) về phạm vi phát hành. Mã Q thuộc [đặc tả](SPEC.md), mã M thuộc [kế hoạch triển khai](PLAN.md). [Ma trận bên dưới](#ma-trận-v01v40) nêu điều kiện nghiệm thu cho từng nền tảng.

| Phạm vi | Linux x86-64 | Windows x64 |
| --- | --- | --- |
| Chức năng, tệp và phục hồi | Đã thử [sao chép và cắt](#m1--sao-chép-cắt-và-phục-hồi), [dán](#m2--dán-nhóm-giữa-trang-và-tab), [xoay, đọc chéo với v0.3.1 và phục hồi sau gián đoạn](#m3m6--chỉnh-sửa-và-tích-hợp-trên-linux) | Qua CTest trên Windows Server 2025. Chưa trao đổi tệp giữa hai hệ điều hành |
| Bộ gõ, giao diện và trợ năng | Đã thử Telex bằng Fcitx5 và Lotus, các tỷ lệ hiển thị và điều hướng AT-SPI. Chưa nghe trình đọc màn hình | Qua kiểm thử giao diện ngoài màn hình. Chưa thử bộ gõ thực và trình đọc màn hình |
| Bút thật và nút vật lý | GAOMON gửi tín hiệu cả hai nút. Đã phát lại chuỗi sau khi sửa. Còn một số ca cần thử trực tiếp [ở M4](#m4--hai-nút-hông) | Chưa chạy |
| OpenGL trên GPU vật lý và tải kéo dài | RC11 đạt 4.828/4.828 phép kiểm tra trong các lượt chuẩn trên Radeon 780M. Xem [số liệu và lượt bị gián đoạn](PERFORMANCE.md) | Chưa chạy |
| Gói cài đặt | [AppImage cục bộ và bản dựng trên GitHub](#m8--appimage-linux-x86-64) đã chạy trên Radeon 780M | [ZIP đã giải nén và chạy thử](#v38--gói-linux-và-windows-trên-github-actions) |

## M0 · Đối chứng Linux

**Ngày 29/12/2026.** Đối chứng là mã nguồn tag `v0.3.1` (`219e9f3`). M0 bổ sung bài thử và thống kê cho benchmark. Cả hai bản Release báo phiên bản 0.3.1 và dùng cùng mã ứng dụng. Đây là phép đo độ lặp lại trước khi thêm tính năng. Xem [số liệu từng lượt và SHA-256](measurements/m0/linux.txt).

### V01 · Mẫu và kiểm tra lưu tệp

- Dùng [sổ A7](measurements/m0/a7.folio) và [sổ A8](measurements/m0/a8.folio), mỗi sổ hai trang. Tham chiếu trang đầu do QPainter dựng ở [A7](measurements/m0/a7.png) và [A8](measurements/m0/a8.png). [Cách tạo lại mẫu](PLAN.md#tạo-lại-dữ-liệu-m0) cũng sao chép tệp tương thích schema 1.
- Bài thử đọc lại thứ tự trang, giấy, đối tượng, lực và bán kính nét, ảnh, chữ và metadata. Gỡ nét che trên bản sao để lộ ảnh chứa `M0-HIDDEN`. Kiểm tra cả phần tô đục và trang sau khi gỡ. `M0-METADATA` nằm trong khối `sINK` thử. `M0-DELETED` được ghi rồi xóa ở trang thứ hai.
- Trên bản giải nén từ AppImage v0.3.1 đã cài và bản dựng M0, mở từng bản sao với hồ sơ riêng trong Sway. Dùng con trỏ Wayland mô phỏng để viết, đóng, mở lại, tẩy nét vừa thêm và mở lần nữa. Cả bốn lượt giữ đúng hình ảnh trang sau mỗi lần mở lại. Sau khi tẩy, các bảng `pages`, `objects`, `assets` khớp bản gốc và SQLite báo toàn vẹn.
- CTest ở chế độ ngoài màn hình đạt 21/21 bộ. Trong phiên đồ họa, `ink-tests` đạt 21/21 trên cả hai bản. M0 còn đạt `input-tests` 23/23, `editing-tests` 16/16 và `documents-tests` 22/22. Số QtTest gồm khởi tạo và kết thúc. Không dùng các ca mô phỏng này thay bằng chứng bút vật lý ở V30.

### V33 · Thiết bị và phương pháp

Ryzen 7 8840HS, nguồn AC, chế độ Balanced, Linux 7.3.11, GCC 16.2.1, Qt 6.12.1, Mesa 26.3.1, OpenGL 4.6, MSAA 4×. Sway 1.12 chạy với đầu ra Wayland ảo 60 Hz, DPR 1. Qt báo Radeon 780M qua `radeonsi`. Kiểm tra `drm-driver=amdgpu`, PCI `0000:03:00.0` và mức tăng `drm-engine-gfx` trong `/proc/<pid>/fdinfo` của từng tiến trình, chỉ đếm một lần mỗi `drm-client-id`.

Để lặp lại, dùng hai thư mục build Release riêng. Chép [bộ đo](../../app/benchmarks/ink_benchmark.cpp) và [phần phản hồi trình chiếu](../../app/benchmarks/presentation.h) vào bản sao tag trước khi dựng đối chứng. Theo [hướng dẫn cách ly phiên](../AUTOMATION.md#testing-a-staged-installation), dùng Sway với `WLR_BACKENDS=headless`, `WLR_RENDERER=gles2`, `WLR_RENDER_DRM_DEVICE=/dev/dri/renderD128`, tắt viền cửa sổ. Đặt lần lượt 1180 × 800 và 3840 × 2160. Kiểm tra kích thước, DPR và tần số Qt thực nhận.

Mỗi kịch bản chính chạy năm cặp xen kẽ, đối chứng trước rồi M0. Dùng bộ đệm riêng cho từng bản, kịch bản và kích thước. Lượt 1 bắt đầu với thư mục cache trống, lượt 2–5 dùng lại cache. Bộ đo có phần làm nóng trước khi lấy mẫu kể cả trong lượt 1. Ngưỡng áp dụng từng ca đến lúc Qt gửi khung hình. Phản hồi Wayland chỉ dùng chẩn đoán và không bao gồm độ trễ bút hoặc quét màn hình vật lý.

Trong phiên thử, đặt `build` trỏ đến thư mục Release cần đo. Chạy riêng từng lệnh với hồ sơ thử, lưu cả stdout, stderr và mã thoát. Lấy mẫu bộ đếm của tiến trình mỗi 230 ms. Khi nhiều mô tả tệp cùng trỏ đến một ID, chỉ ghi một giá trị cho ID đó tại mỗi thời điểm.

```sh
export QT_QPA_PLATFORM=wayland QT_SCALE_FACTOR=1 QT_FORCE_STDERR_LOGGING=1 QSG_INFO=1
"$build/ink-benchmark" --stress --presentation
"$build/ink-benchmark" --settings --presentation
"$build/ink-benchmark" --settings --presentation -qwindowgeometry 3840x2160
```

Chạy `--stress` ở cả hai độ phân giải. Với `--settings` chọn đúng một lệnh cho từng đầu ra. Cửa sổ mặc định 1180 × 800 không cần đối số kích thước. Ở 4K, lần đầu Sway cấp 3840 × 2160 nhưng Qt vẫn báo 1180 × 800. Bật toàn màn hình riêng ở Sway cũng cho kết quả này. Dùng `-qwindowgeometry 3840x2160` rồi xác minh cả hai kích thước trước khi lấy đủ năm cặp. Lưu riêng lượt sai kích thước và hai lượt chẩn đoán trong nhật ký.

Đầu ra ảo của Sway có cảnh báo `Failed to get backend DRM FD` từ wlroots. Bằng chứng sử dụng GPU được lấy từ chính tiến trình Qt. Thời gian phản hồi của đầu ra ảo không chứng minh thời gian hiển thị trên màn hình thật.

### Nét trên trang dày

`ink-benchmark --stress --presentation` tạo 1.000 nét, mỗi nét 200 điểm. Mỗi lượt gồm một nét dài, 40 nét ngắn và 10 nét sau khi dùng tẩy đoạn. `after-cut` đo viết sau tẩy đoạn, khác với lệnh Cut vùng chọn dự kiến ở M1. Các cột thời gian là giá trị cao nhất của từng chỉ số qua 15 ca, đơn vị ms.

| Kích thước | Bản | Đạt | P99 Qt | Chạm bút chậm nhất | Khoảng cập nhật lớn nhất | P99 Wayland |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 1180 × 800 | v0.3.1 | 12/15 | 17,456 | 35,703 | 35,703 | 32,512 |
| 1180 × 800 | M0 | 12/15 | 17,555 | 40,259 | 40,259 | 32,132 |
| 3840 × 2160 | v0.3.1 | 15/15 | 17,914 | 16,191 | 21,230 | 32,067 |
| 3840 × 2160 | M0 | 15/15 | 17,456 | 16,551 | 19,037 | 32,237 |

**P1 tại M0 theo Q42.** Ở 1180 × 800, `dense-long` trượt lần chạm đầu tiên trong các lượt 2, 3 và 5 của cả hai bản. Sáu lần chạm kéo dài 34,093–40,259 ms, vượt 33,3 ms dù P99 từng ca đạt. Từ lúc nhận mẫu đầu tới `UpdateRequest` đã mất 32,448–38,990 ms. Giữ cả sáu lượt trượt trong kết quả. Xem [kiểm tra lại trong M1](#m1--sao-chép-cắt-và-phục-hồi).

### Ba bút trong cửa sổ viết

`ink-benchmark --settings --presentation` đo lần lượt bút thư pháp, bút thường và bút tô sáng trong cửa sổ chính. Với mỗi bút, bộ đo viết thử 50 điểm và lưu, sau đó đo một nét 400 điểm ở 200 Hz. Mỗi lượt còn mở và đóng Cài đặt 10 lần để thử viết và tẩy trong vùng thử bút. Bảng chỉ tính ba nét trong cửa sổ chính, dùng giá trị cao nhất của từng chỉ số qua 15 ca, đơn vị ms.

| Kích thước | Bản | Đạt | P99 Qt | Chạm bút chậm nhất | Khoảng cập nhật lớn nhất | P99 Wayland |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 1180 × 800 | v0.3.1 | 15/15 | 16,672 | 2,203 | 20,157 | 31,830 |
| 1180 × 800 | M0 | 15/15 | 16,703 | 2,188 | 20,004 | 31,882 |
| 3840 × 2160 | v0.3.1 | 15/15 | 16,828 | 2,330 | 19,949 | 31,811 |
| 3840 × 2160 | M0 | 15/15 | 16,673 | 2,129 | 18,596 | 31,852 |

**Tổng hai kịch bản đạt 114/120 ca.** Cả 40 tiến trình đều tăng bộ đếm GPU. Bộ đo ghi nhận đủ 58.000 mẫu đầu vào. Wayland trả đủ phản hồi cho 20.636 khung hình, gồm 18.156 khung được trình chiếu và 2.480 khung bị loại. Hai bản dùng cùng mã ứng dụng nên chênh lệch thời gian giữa chúng chỉ cho biết mức dao động trong đợt đo này.

## M1 · Sao chép, cắt và phục hồi

**Ngày 30/12/2026.** Bản Release trong thư mục thử riêng vẫn báo 0.3.1. Xem [nhật ký và mã băm](measurements/m1/linux.txt). CTest đạt 21/21 bộ. Trong phiên Wayland dùng OpenGL trên Radeon 780M, `ink-tests` đạt 22/22, `input-tests` đạt 23/23, `editing-tests` đạt 17/17. Tổng QtTest gồm khởi tạo và kết thúc.

### V02–V07 · Kiểm tra vùng chọn ở nguồn

- **Copy.** [Kiểm thử clipboard](../../app/tests/sheet/sheet_tests.cpp) đối chiếu thứ tự, màu, lực, bán kính, chữ Việt và ảnh chữ trong RAM. Chuyển tab vẫn còn bản sao. Thay clipboard bằng PNG giống từng byte, bằng chữ hoặc dùng Copy page as picture đều bỏ liên kết với nhóm cũ. Đã thử dán lại PNG bên ngoài dưới dạng ảnh.
- **Chia sẻ.** Dùng con trỏ Wayland mô phỏng trên bản sao sổ A7. Lần đầu chỉ chọn ảnh bằng cách chạm vào mép trên. Lần sau dùng Box chọn cả ảnh và nét che. Cả hai lần `wl-paste --list-types` chỉ trả `image/png`. Đọc bằng `wl-paste -n -t image/png`. Khi bỏ nét che khỏi nhóm, toàn bộ 256 × 96 điểm ảnh đều có RGBA bằng 0. Khi chọn cả hai, mẫu 304 × 96 chỉ có nét che trên nền trong suốt. Vùng 224 × 32 chứa dấu thử được phủ đục. Cả hai PNG chỉ có `IHDR`, `pHYs`, `IDAT` và `IEND`. [Bài thử xuất ảnh](../../app/tests/sharing/export_tests.cpp) thay nội dung phía dưới rồi đối chiếu kết quả từng điểm ảnh.
- **Cut.** Sau khi cắt hai đối tượng và tự lưu, trang đầu còn sáu đối tượng. Undo một lần trả đủ tám đối tượng. Bảng trang, đối tượng và ba tài nguyên của trang đầu khớp dữ liệu gốc trên cả sổ sau Undo và mốc phục hồi. SQLite báo toàn vẹn. Đã thử từ chối ghi Undo, thay clipboard và xóa vùng chọn ngay trong lúc sao chép. Các ca này giữ nguyên nội dung nguồn. [Bài thử giao diện](../../app/tests/qml/ui_tests.cpp) kiểm tra nút Copy, `Ctrl+X`, Undo và Redo.
- **Chỉ đọc.** [Kiểm thử thao tác](../../app/tests/canvas/editing_tests.cpp) bao phủ Box bằng chuột, Lasso bằng bút mô phỏng, đầu tẩy, kéo, đổi cỡ, xóa và mất quyền giữa lúc kéo. Mở cùng tệp lần thứ hai để kiểm tra Copy, chặn Cut, xóa và dán ảnh. Lịch sử và trang nguồn không đổi.

### V28 · Khôi phục sau Cut

[Bốn ca ngắt tiến trình](../../app/tests/sheet/documents_tests.cpp) dùng sổ đã lưu và bản nháp. Từng loại được thử khi vừa áp dụng Cut và khi đã tự lưu kèm sửa đổi mới. Tiến trình mới phục hồi trang thành sổ riêng, lấy lại cả nét chưa kịp lưu trước Cut. Sổ nguồn vẫn giữ bản đã lưu gần nhất. Khi chặn ghi mốc, Cut giữ nguyên trang và dung lượng Undo.

Mốc nằm trong `History/Cuts`, tách khỏi bản sao lưu định kỳ. Mốc có thể chứa nội dung bị che và dữ liệu cũ. [Bài thử lưu trữ](../../app/tests/workspace/workspace_tests.cpp) kiểm tra giới hạn dung lượng, quyền thư mục trên Linux, việc giữ lịch sử sổ và dọn mốc cũ. Ghi và đọc lại mốc diễn ra đồng bộ. Đã đo [thời gian Cut trên trang lớn](PERFORMANCE.md#thời-gian-cut-và-kiểm-tra-bản-phục-hồi).

### V33 · Kiểm tra lại lần chạm đầu

Ở M1, [lớp nền](../../app/src/canvas/render/scene.cpp) chỉ yêu cầu vẽ sớm khi chia ô. Mở rộng điều kiện sang trang có một texture có thể dùng mất yêu cầu này trong loạt nét tạo bộ đệm. Bài thử gửi liên tiếp 130 nét, chờ đồng bộ rồi đếm `UpdateRequest` qua hai lần chạm tiếp theo. Lần đầu nhận 0 thay vì 1 dù 15/15 ca đo thời gian đạt. Sau khi chờ đồng bộ, ba lần thử độc lập và lần chạy cả bộ đều nhận đúng một yêu cầu. Ở [M7](PERFORMANCE.md#lần-chạm-ngay-sau-khi-tạo-bộ-đệm), đã đo chi phí của yêu cầu này và bỏ nó. [Bài thử Wayland](../../app/tests/canvas/ink_tests.cpp) hiện kiểm tra cả hai nét đều được gửi mà không cần yêu cầu thêm.

Đo lại bằng `ink-benchmark --stress --presentation` theo [quy trình M0](#v33--thiết-bị-và-phương-pháp). Dùng đúng tệp thực thi đối chứng M0. Mỗi kích thước có năm cặp xen kẽ. Tách riêng năm cặp thăm dò ở 1180 × 800 trước khi sửa lần cuối. Lượt đối chứng đầu trong loạt thăm dò trùng khoảng năm giây với kiểm thử ngoài màn hình. Loạt chính chạy sau khi các bộ kiểm thử kết thúc.

Hai cột đầu sau số ca là trung vị và số lớn nhất của lần chạm đầu trong năm lượt `dense-long`. Bốn cột cuối lấy giá trị cao nhất của từng chỉ số qua 15 ca gồm cả nét ngắn và nét sau khi tẩy. Đơn vị ms.

| Kích thước | Bản | Đạt | Nét dài, trung vị | Nét dài, lớn nhất | P99 Qt | Chạm bút chậm nhất | Khoảng cập nhật lớn nhất | P99 Wayland |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1180 × 800 | v0.3.1 | 15/15 | 9,927 | 10,389 | 18,126 | 16,861 | 18,103 | 32,900 |
| 1180 × 800 | M1 | 15/15 | 1,083 | 1,640 | 18,647 | 17,093 | 17,977 | 33,196 |
| 3840 × 2160 | v0.3.1 | 15/15 | 1,444 | 1,994 | 18,638 | 16,697 | 19,404 | 32,670 |
| 3840 × 2160 | M1 | 15/15 | 1,355 | 2,098 | 18,149 | 16,875 | 19,070 | 32,275 |

**Đã sửa đường cập nhật gây rủi ro P1 và đạt 30/30 ca trên M1.** Cả 20 tiến trình đều tăng bộ đếm GPU. Có đủ 34.000 mẫu, 10.569 phản hồi trình chiếu và 1.373 phản hồi loại khung. Không thiếu phản hồi. Bản đối chứng cũng đạt 30/30 ở đợt này nên chưa tái hiện được mức trượt của M0 trong cùng phiên. Ở 1180 × 800, cả năm lần chạm đầu nét dài của M1 đều nhanh hơn từng lượt đối chứng, trong khi P99 Qt cao nhất qua 15 ca tăng 0,521 ms. Chưa có cơ sở kết luận mọi thao tác đều nhanh hơn.

## M2 · Dán nhóm giữa trang và tab

**Ngày 30/12/2026.** Dùng Release trên cùng cấu hình [M0](#v33--thiết-bị-và-phương-pháp), tách clipboard, dữ liệu và phiên Sway. [Nhật ký M2](measurements/m2/linux.txt) ghi kết quả, mã băm bản dựng và bộ đếm GPU. Đầu ra Wayland ảo và sự kiện bút mô phỏng chưa xác minh được độ trễ bút thật.

### V02–V12 · Đặt và sửa bản dán

**CTest đạt 21/21 bộ.** Trong phiên Wayland dùng OpenGL trên Radeon 780M, QtTest ghi nhận 22/22 cho nét vẽ, 23/23 cho đầu vào, 17/17 cho chỉnh sửa, 30/30 cho tài liệu, 3/3 cho nhóm dán và 5/5 cho giao diện. Hai bộ cuối chạy các ca liên quan tới M2. Các số này gồm bước khởi tạo và dọn dẹp. Tiến trình con thử ngắt khi ghi dùng `offscreen`.

**Thử trực tiếp với bản sao [a7.folio](measurements/m0/a7.folio).** Dùng con trỏ ảo bấm Copy trong Folio. Cả khi chọn riêng ảnh lẫn khi chọn kèm nét che, `wl-paste` chỉ thấy `image/png`. Từng điểm ảnh RGBA khớp với M1. Bản sao ảnh riêng trong suốt hoàn toàn. Bản có nét che giữ kín vùng 224 × 32 ở giữa. Bấm Paste, chạm trang thứ hai, chờ tự lưu rồi đóng ứng dụng. SQLite kiểm tra toàn vẹn thành công. Tám đối tượng và dữ liệu kèm theo ở trang nguồn giữ nguyên từng byte. Trang đích có hai đối tượng riêng, ảnh 1.734 byte giữ nguyên và nét dịch đúng vị trí, giữ bán kính và lực nhấn.

- [Thử với hai sổ](../../app/tests/sheet/sheet_tests.cpp) cùng nhóm ảnh, thư pháp có lực nhấn, tô sáng, hình và chữ Việt. Box sao chép trong trang, Lasso sao chép sang tab. Sổ đích A8 đã có nét riêng. Kiểm tra ID mới, thứ tự vẽ, màu, lực, tỷ lệ và bước Undo. Tẩy riêng một nét và sửa chữ ở đích rồi đọc lại. Bản gốc A7 và nhóm trong RAM giữ nguyên.
- Dán ở góc khi nhóm còn vừa chỉ dịch vị trí. Qua giấy nhỏ hơn, cả nhóm thu cùng tỷ lệ và giao diện báo mức thu. [Kiểm thử hình học](../../app/tests/page/selection_tests.cpp) kiểm tra giới hạn ảnh thứ 41, ảnh quá nhỏ và tọa độ lỗi. [Kiểm thử lưu](../../app/tests/document/document_tests.cpp) kiểm tra 100.000 đối tượng, giới hạn ID và 64 MiB dữ liệu nét. Lỗi Undo hoặc giới hạn lưu giữ nguyên đích. PNG bên ngoài có cùng nội dung vẫn dán thành ảnh.
- [Kiểm thử giao diện](../../app/tests/qml/ui_tests.cpp) kiểm tra `Ctrl+V` sau zoom và cuộn, Insert → Paste, nút ở mép, chạm bút mô phỏng, dán vào trang liền kề, kéo ngay sau khi dán, Delete, Backspace và Esc. Kiểm tra bốn góc trong Standard, Minimal và Focus, kể cả khi ẩn Writing. Ô tìm kiếm, ô số và ô sửa chữ nhận phím clipboard. Phần xoay của V06–V07 và V10–V12 thuộc M3.
- **Lỗi phát hiện khi chạy trên Wayland.** Sau khi nhấn Paste, Qt có thể báo lại clipboard do Folio sở hữu. Bản thử đầu hủy chế độ đặt ngay lúc đó. [PageView](../../app/qml/PageView.qml) giữ chế độ này khi bản sao nội bộ vẫn còn. Đã phát lại tín hiệu lặp trong kiểm thử tự động và chạy lại chuỗi giao diện năm lần liên tiếp trên GPU.
- [Kiểm tra PNG](../../app/tests/sharing/export_tests.cpp) đối chiếu toàn bộ điểm ảnh khi tách dải dựng song song, kể cả nét che đi qua ranh giới. Đọc lại PNG và so kích thước vật lý, độ trong suốt, màu. [Kiểm tra đường biên](../../app/tests/ink/stroke_tests.cpp) đối chiếu với từng đoạn vẽ rời khi có góc nhọn, nét chồng và thay đổi độ dày.

### V05, V06, V28 · Giữ dữ liệu sau Cut

Cắt ở trang đầu, dán sang trang khác rồi Undo hai lần trả lại nguồn. Redo hai lần đưa nhóm về đích. Khi đích từ chối Paste sau Cut, nút **Return to source page** theo đúng lần cắt và ID trang kể cả sau khi đổi thứ tự trang. Nút chỉ chuyển trang. Nếu đã sửa tiếp, **Settings → Storage & Recovery → Pages before Cut** phục hồi riêng bản trước khi cắt.

[Tám ca ngắt tiến trình](../../app/tests/sheet/documents_tests.cpp) gồm sổ đã lưu và nháp ở bốn thời điểm. Ngoài hai thời điểm của M1, tiến trình dừng khi vừa áp dụng Paste và khi SQLite ghi đích trước cập nhật phiên bản. Ca ghi đích kiểm tra còn tệp `-journal` trước khi mở lại. Cả hai ca mới giữ nội dung cũ của đích, chỉnh sửa mới ở nguồn và lấy lại được nét chưa lưu từ mốc trước Cut.

### V34 · Đo thử chọn, Copy và Paste

Dùng cửa sổ 1180 × 800, zoom 0,5 và mẫu của `Benchmark::dense` trong [bộ đo](../../app/benchmarks/ink_benchmark.cpp), 200 điểm mỗi nét. Chạy năm vòng theo thứ tự 1.000, 5.000 rồi 10.000 nét. Mỗi lượt dùng tiến trình riêng, cache theo cỡ nhóm, trang trắng cùng khổ ở trang thứ hai. Đây là tính năng mới nên không có đối chứng dán nhóm ở v0.3.1 và M1.

Đo từ lúc thả Box hoặc gọi Paste tới `frameSwapped` sau đồng bộ và kiểm tra nhóm có thể sửa cùng thanh nổi. Copy tính tới lúc có đủ nhóm trong RAM và PNG trên clipboard do Folio sở hữu. Mỗi ô dưới ghi **trung vị / lớn nhất** bằng ms, kèm số lần vượt mục tiêu trong năm lượt. Với năm lượt, P95 và P99 theo hạng gần nhất bằng giá trị lớn nhất.

**Đợt 1**

| Số nét | Chọn | Copy | Paste tới khung hình |
| ---: | ---: | ---: | ---: |
| 1.000 | 4,121 / 17,544 · 0 | 130,180 / 246,481 · 4 | 29,342 / 59,026 · 0 |
| 5.000 | 4,348 / 26,887 · 0 | 219,907 / 469,233 · 2 | 214,348 / 667,473 · 2 |
| 10.000 | 4,074 / 17,198 · 0 | 470,882 / 771,369 · 1 | 605,085 / 865,810 · 4 |

**Đợt 2 với hồ sơ mới, cùng bản dựng**

| Số nét | Chọn | Copy | Paste tới khung hình |
| ---: | ---: | ---: | ---: |
| 1.000 | 3,438 / 4,393 · 0 | 102,847 / 113,175 · 3 | 29,579 / 37,840 · 0 |
| 5.000 | 4,035 / 5,370 · 0 | 200,113 / 235,732 · 0 | 142,743 / 178,899 · 0 |
| 10.000 | 4,772 / 6,340 · 0 | 292,060 / 309,395 · 0 | 350,823 / 382,474 · 0 |

**Đủ dữ liệu cả 30 lượt, chưa đạt ngưỡng thời gian.** Sau khi lưu và mở lại, đã đối chiếu 32 triệu điểm về vị trí sau dịch, bán kính, lực nhấn và màu. Cả mười lượt dán nhân đôi lên trang 10.000 nét đều bị từ chối, không thay đổi trang và lịch sử. Trung vị từ chối là 48,550 ms và 33,211 ms theo từng đợt, tách khỏi Paste thành công.

Chọn đạt 30/30 lượt, Copy đạt 20/30 và Paste đạt 24/30. Ở đợt 2, Copy 1.000 nét vẫn trượt ba lượt so với ngưỡng 100 ms. Với 10.000 nét, trung vị riêng lời gọi Paste là 53,766 ms và 33,687 ms. Phần lớn độ trễ còn lại nằm từ lúc trả về đến khi Qt gửi khung hình.

Lượt thăm dò đầu mất 5,602 giây để Copy 10.000 nét. Sau đó đã bỏ các cạnh chung giữa hai đoạn liền nhau, chia ảnh thành dải vẫn giữ đủ các lớp che và nén PNG từng hàng. Các lượt thăm dò trước và sau thay đổi không chạy xen kẽ. Giữ cả lượt chậm trong bảng chính. Chưa đo đủ ảnh lớn, chữ, kéo, xoay và thời gian nhả bút theo V34.

### V33 · Viết trên trang dày sau M2

Chạy `ink-benchmark --stress --presentation` lần lượt trên v0.3.1 kèm bộ đo M0, M1 và M2. Mỗi kích thước có năm vòng với cùng ngưỡng [M0](#v33--thiết-bị-và-phương-pháp). Mỗi lượt gồm nét dài, nét ngắn và viết sau khi tẩy đoạn. Bài này không đo thao tác Cut trên clipboard.

Thời gian tính bằng ms. Cột chạm đầu là trung vị năm lần bắt đầu nét dài. Các cột còn lại lấy giá trị lớn nhất qua 15 ca ở từng cấu hình.

| Cửa sổ | Bản | Đạt | Chạm đầu | Chạm chậm nhất | P99 Qt | Khoảng cập nhật | P99 Wayland |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1180 × 800 | v0.3.1 | 11/15 | 43,050 | 83,321 | 25,521 | 83,321 | 38,384 |
| 1180 × 800 | M1 | 11/15 | 69,831 | 124,143 | 69,405 | 124,143 | 83,202 |
| 1180 × 800 | M2 | 11/15 | 71,042 | 143,859 | 90,327 | 143,859 | 104,863 |
| 3840 × 2160 | v0.3.1 | 14/15 | 17,515 | 45,132 | 39,976 | 49,091 | 51,672 |
| 3840 × 2160 | M1 | 13/15 | 24,106 | 96,150 | 51,444 | 96,150 | 66,360 |
| 3840 × 2160 | M2 | 12/15 | 8,695 | 47,662 | 42,199 | 49,477 | 52,533 |

**M2 đạt 23/30 ca.** Bốn lượt trượt ở 1180 × 800 đều bắt đầu ngay sau khi nạp nét. Ở lượt M2 chậm nhất, Qt nhận yêu cầu cập nhật sau 0,124 ms và bắt đầu khung sau 141,502 ms. Ở 4K, một ca nét dài và hai ca nét ngắn trượt. Một lần đổi bộ đệm mất 49,410 ms ở ca nét ngắn lượt 4. Lượt 5 có một lần chạm mất 33,505 ms. Cả mười ca viết sau tẩy đoạn của M2 đều đạt.

Có đủ 51.000 mẫu đầu vào, 15.870 phản hồi trình chiếu và 2.273 phản hồi loại khung trên ba bản. Không thiếu phản hồi. Cả 30 tiến trình đều có `drm-engine-gfx` tăng. Chạy trên máy đang sử dụng. Áp lực CPU và I/O của toàn máy thay đổi trong loạt đo. Cùng phiên này, M1 trượt sáu ca dù từng đạt 30/30 trước đó. Chưa đủ bằng chứng quy chênh lệch cho thay đổi của M2. Giữ toàn bộ lượt đo. Cần xử lý độ trễ trước khi nghiệm thu M7.

## M3–M6 · Chỉnh sửa và tích hợp trên Linux

Ngày 30/12/2026. Xem [tên các ca kiểm thử, kết quả đọc lại và mã băm ảnh đối chiếu](measurements/m3-m6/linux.txt). Các lần chạy QtTest có phần trùng nhau. Tổng của mỗi bộ gồm khởi tạo và kết thúc.

### M3 · Xoay và xem trước

**V12–V15.** Trên Radeon 780M, bộ chỉnh sửa đạt 19/19, phần điều khiển QML đạt 6/6. Đã kiểm tra kéo tự do, Shift và nút 15°, xoay nhanh ±90°, Esc, dịch sát biên, góc không vừa trang và khóa xoay khi có ảnh hoặc chữ. Sau khi thả, nhóm vẫn sửa được từng nét. Undo trả về đúng mẫu, lực nhấn và bán kính ban đầu.

Bộ ảnh OpenGL đạt 24/24 sau tối ưu. Kiểm tra kéo và xoay qua ranh giới ô khi phóng lớn, so ảnh xem trước, ảnh khi thả, sau Undo, Redo và nạp lại. Kiểm tra riêng nền giấy đỏ và mực xanh đứng yên bên ngoài nhóm vừa dán. [Kiểm thử hình học](../../app/tests/canvas/ink_tests.cpp) so từng đỉnh của tam giác sau khi đọc chỉ số với nét dựng trong lúc viết, gồm cả góc gấp và nét mảnh cong.

### M4 · Hai nút hông

**V16–V20, V30.** Bộ đầu vào đạt 27/27 trên GPU, phần giao diện thử bút đạt 5/5, chuyển cấu hình đạt 4/4. Đã kiểm tra giữ, bật/tắt, tẩy, Lasso, kéo giấy, chuyển giữa hai bút, Undo/Redo, tắt chức năng, thả giữa nét, mất thiết bị và phân biệt chuột. Lasso tạm giữ vùng chọn sau khi nhả nút. Nhập Settings mặc định bỏ chọn nhóm Pen buttons.

Bút thật GAOMON GM156 HD 16K qua OpenTabletDriver 0.6.8.1, Linux Artist Mode, Wayland. Folio nhận nút 1 qua mã 332 và `Qt::RightButton`, nút 2 qua mã 331 và `Qt::MiddleButton`. Có một lần nhả nút 1 trùng lúc nhấc đầu bút, Qt chỉ báo thay đổi ở đầu bút. Đã bổ sung đối chiếu trạng thái hai nút trong sự kiện đầu bút. Phát lại 113 sự kiện mô phỏng từ trạng thái nút đã quan sát cho kết quả khớp 40/40 chuyển trạng thái, gồm 12 cặp nhấn/nhả nút 1 và 8 cặp nút 2. **Chưa xác minh trên phần cứng** toàn bộ tổ hợp gán, bật/tắt, rút bút và chuyển cửa sổ khi giữ nút sau khi sửa.

### M5 · Chữ trên trang và bộ gõ

**V21–V24.** Đã kiểm tra chạm để gõ, kéo đặt chiều rộng, dàn dòng, đổi màu, cỡ và định dạng, phóng cả nhóm, giữ ngắt dòng thủ công, tràn trang và giới hạn 20.000 đơn vị UTF-16 sau dàn dòng. Hồ sơ thử riêng dùng Fcitx5 và Lotus. Gõ Telex “Tiếng Việt”, chèn “nói” giữa câu, dán Unicode nhiều dòng, xác nhận bằng Ctrl+Enter và thử Undo/Redo.

Bộ gõ có thể vừa chốt từ vừa chuyển tiếp cùng phím Esc. Bản trước làm mất bản nháp. Sau khi sửa, 30 lần ghép “bút” rồi nhấn Esc đều giữ chữ trong khung. Lần Esc riêng tiếp theo mới hủy nhập. Đã thử cuộn, zoom và đổi tỷ lệ đầu ra Wayland từ 1 lên 1,25, 1,5 rồi 2 trong lúc nhập. **Chưa xác minh** chuyển giữa hai màn hình vật lý khác DPI và bộ gõ Windows.

### M6 · Tương thích, phục hồi và trợ năng

**V25–V27.** Dùng AppImage phát hành v0.3.1 đã đối chiếu SHA-256 với tệp kèm gói, cùng bản v0.4.0 trong hồ sơ riêng. Trên bản sao A7, bản cũ thêm nét, bản mới xoay 90°, dán một bản nữa và thêm khung chữ tiếng Việt. Bản cũ mở ba bản sao để sửa nét khác, xóa một dòng chữ hoặc tạo bản chia sẻ. Khi đọc lại trong bản mới, khung còn khớp giữ các chỗ tự xuống dòng. Khung đã sửa giữ nội dung hiện tại kể cả khi v0.3.1 để lại thông tin dàn dòng cũ.

Cả sáu tệp thử qua `integrity_check` và `foreign_key_check`. Đã đối chiếu thứ tự, mẫu, áp lực, bán kính và chữ. Bản chia sẻ mới của tệp đã sửa không còn từ đã xóa, thông tin khung cũ hay `sINK`. Với **cả hai trang**, JPEG và PNG từ hai phiên bản giống nhau từng byte. Ảnh raster hóa PDF ở 120 dpi cũng trùng nhau. **Chưa xác minh** trao đổi tệp với Windows.

**V28–V29.** Đã kết thúc đột ngột tiến trình thử ở bốn thời điểm cho sổ đã lưu và bản nháp, tổng cộng tám ca. Có thể mở lại và phục hồi từ trang trước Cut kể cả sau khi nguồn tự lưu. Thử giới hạn số trang SQLite để gây lỗi đầy ổ, thu hồi quyền ghi trên bản sao, làm mất đường dẫn và sửa tệp từ tiến trình khác. Thử ném `std::bad_alloc` khi ghi lịch sử dán. Bộ lỗi lưu và phục hồi đạt 13/13, bộ lỗi cấp phát và dán đạt 4/4. Mất đường dẫn được mô phỏng trong thư mục tạm. Chưa thử rút ổ thật hay làm cạn RAM toàn máy.

**V31–V32.** Kiểm tra ngoài màn hình bao phủ 10.368 tổ hợp, 632.448 phép kiểm tra vị trí, kích cỡ, va chạm và tên trợ năng. Có ba kích thước 750 × 480, 1180 × 800, 3840 × 2160, bốn mức DPI, sáu mức tỷ lệ ứng dụng, ba bố cục, năm theme tích hợp và Forest tự tạo, bốn góc ở zoom mặc định và 4×. Bật Reduce Motion, thay đổi mật độ và High Contrast trên các tập con. Không phát hiện sai hình học hoặc thiếu tên sau khi sửa vị trí Paste, tay cầm và thanh lệnh.

Đã kiểm tra riêng điều hướng bàn phím trong cửa sổ thật qua AT-SPI, gồm thứ tự Tab, tên, trạng thái và tiêu điểm. Bổ sung tên ô cỡ chữ, sửa đường Tab trong khung chữ. Ca xuất PDF ở kích thước nhỏ nay kiểm tra cả kích thước thực của cửa sổ sau khi trình quản lý cửa sổ xếp ô. **Chưa xác minh** lời đọc thực tế bằng trình đọc màn hình.

Khi so nút Done giữa General và Writing ở 750 × 480 trên OpenGL, 5/10 cặp ảnh giống hệt. Năm cặp còn lại khác đúng một điểm ảnh ở cạnh chữ trong 2.664 điểm ảnh, tối đa một mức trên thang 0–255. [Bài thử](../../app/tests/qml/ui_tests.cpp) vẫn kiểm tra đúng kích thước và độ trong suốt của từng điểm ảnh. Chỉ trên OpenGL mới cho phép mỗi kênh RGB sai lệch một mức. Bản dựng phần mềm vẫn so toàn bộ ảnh chính xác.

### Kiểm tra bổ sung sau thử tải

**Khóa đọc SQLite.** Mở tệp hợp lệ khi kết nối khác đang giữ khóa độc quyền. Sau 3.014 ms, RC9 báo sai định dạng. Khi nhả khóa, tệp mở lại được và giữ nguyên UUID, phiên bản và SHA-256. [Lớp lưu trữ](../../app/src/document/database.h) nay giữ lỗi đọc đầu tiên và hướng dẫn thử lại nếu tài liệu bị khóa. [Kiểm thử](../../app/tests/document/document_tests.cpp) kiểm tra cả khóa thật, khả năng chụp dữ liệu đã lưu trong khi còn thay đổi chưa ghi và trường hợp mã định dạng thực sự sai.

**Khóa ghi SQLite.** Trong hồ sơ thử riêng, tạo sổ hai trang, giữ `BEGIN IMMEDIATE` ở kết nối thứ hai rồi sửa chữ Việt và lưu. Folio báo tệp gốc chưa được ghi và hướng dẫn lưu trang riêng. Sau khi nhả khóa, đọc lại thấy trang gốc chưa đổi và bản phục hồi chứa chính xác nội dung mới. Lưu lại thành công, còn đủ hai trang và trang thứ hai không đổi.

**Thử lại khi xuất.** Trong bài xuất PDF đồng thời với tự lưu, bộ xuất nhận biết tệp nguồn đã đổi và dừng trước khi xuất nhầm phiên bản. [Ca hồi quy](../../app/tests/sharing/exporter_tests.cpp) dùng một tệp ngoài tab đang mở, đổi nền từ đỏ sang xanh giữa lúc xem trước và lúc chụp dữ liệu. RC8 từ chối đúng ở lần đầu nhưng lệnh **Retry failed** đọc lại phiên bản mới và thay ảnh đích bằng ảnh xanh. Đây là lỗi P0 do có thể chia sẻ nội dung chưa được xác nhận.

Đã sửa [lệnh thử lại](../../app/src/sheet/output/exporter.cpp) để giữ phiên bản nguồn đã xác nhận, chỉ mở lại đầu vào chưa đọc được. Khi không thể chụp bản đã chọn, [bộ xuất](../../app/src/sharing/output/batch.cpp) hướng dẫn mở lại Export để xác nhận bản mới. Bài thử hiện giữ nguyên ảnh đỏ sau cả hai lần, báo chưa ghi tệp nào, rồi xuất ảnh xanh sau khi lập lại danh sách và xác nhận. Đã kiểm tra thêm tệp hỏng được sửa, PDF gộp, hủy và xác nhận trong lúc tự lưu.

## M7 · Kết quả đo trên Radeon 780M

**V33–V36.** Dùng bản Release `62a2f90` và đối chứng v0.3.1, cùng Qt 6.12.1, Mesa 26.3.1 và OpenGL 4.6. Có 472 tiến trình hoàn chỉnh với 541.920 mẫu ở 1180 × 800 và 3840 × 2160. [Báo cáo hiệu năng](PERFORMANCE.md) tách 11 kịch bản chung, chín kịch bản chỉ có ở bản mới, [những lượt dở dang](PERFORMANCE.md#các-lượt-chưa-hoàn-tất-khi-đo-rc11) và các lần thử trước RC11.

- RC11 đạt 3.952 phép kiểm tra chung và 876 phép kiểm tra riêng. Mở lại sổ sau khi dán và đối chiếu 103.200.000 mẫu, tính cả các lần lặp. Đã từ chối đúng 24 lần dán vượt giới hạn.
- Chạm đầu chậm nhất 26,339 ms, P99 viết cao nhất 24,215 ms, khoảng cập nhật dài nhất 28,284 ms tại Qt. Mọi mẫu đều có phản hồi trình chiếu Wayland. Đây là sự kiện bút mô phỏng ở 200 Hz trên GPU vật lý.
- Trung vị thay đổi tổng thời gian CPU khi viết với Natural giảm 5,987% ở 1180 × 800 và 9,417% ở 4K. Cả hai ngân sách bộ nhớ độc lập đều trong giới hạn 256 MiB ở các lượt chuẩn.

**V37.** Hai [lượt 30 phút trên nguồn AC](PERFORMANCE.md#rc11-trên-nguồn-ac) đạt 1.433/1.433 vòng ở 1180 × 800 và 1.412/1.412 vòng ở 4K. Đã kiểm tra 182.080 mẫu và đối chiếu đủ 10 sổ sau mỗi lượt. P99 cao nhất trong một chuỗi viết là 24,527 ms. Sau khi đóng các sổ, bộ đếm bộ nhớ đệm và lịch sử đều về 0. RSS còn ở mức 571–573 MiB. Bốn vòng vượt hai giây khi tính cả chỉnh sửa, lưu và xuất. Thời gian viết của bốn vòng đều đạt.

Giữ riêng [lượt chuyển từ AC sang pin](PERFORMANCE.md#rc11-khi-đổi-nguồn-điện) có một chuỗi trượt. Lượt 4K chuyển ngược từ pin sang AC được dừng ở 118 vòng. Tất cả số liệu dùng mã RC11 và cùng tệp thực thi bộ đo.

## M8 · AppImage Linux x86-64

**V38 · Ứng viên cục bộ.** Dựng từ `62a2f909101fe81e7d67bfdee931d49de333b41a`, cây `app` là `ade7c43920108ff9d75d1e46e0612144d468f7be`. Tách nguồn bằng `git archive` trên máy. Bản thử dùng số phiên bản 0.4.0 của ứng dụng. Tên RC11 chỉ lần dựng trong hồ sơ kiểm tra.

| Kiểm tra | Kết quả |
| --- | --- |
| Máy Linux, Qt 6.12.1, GCC 16.2.1, Release | `ink_qmllint` đạt, CTest ngoài màn hình 21/21. OpenGL trên Radeon 780M đạt 29 ca nét, 27 đầu vào, 19 chỉnh sửa, 33 giao diện, 10 xuất và 3 cho clipboard. Số QtTest tính cả khởi tạo và kết thúc. |
| Cài vào thư mục trống | Đúng phiên bản, nhận MIME `application/x-folio`, qua `--smoke-test` bằng phần mềm. Dùng GIO và mục `Exec=folio %f` mở bản sao cũ có tên tiếng Việt và dấu cách. Sau khi đóng, tệp giống bản nguồn từng byte. |
| Dựng AppImage | Ubuntu 24.04 x86-64, Qt 6.12.1, GCC 14.2, Release. RC11 hoàn tất 304/304 bước và đạt CTest 21/21. |
| Kiểm tra gói bằng phần mềm | `--version` trả `Folio 0.4.0`. Qua `--smoke-test` trên Ubuntu 24.04 tách khỏi môi trường dựng và khi chạy AppImage trên máy. Đã kiểm tra thư viện Qt kèm gói, trình cắm JPEG, Wayland, offscreen, MIME, giấy phép và danh mục phần mềm Qt. |
| Thử trong phiên đồ họa riêng | Dùng OpenGL trên GPU thật với con trỏ mô phỏng. Ảnh vùng trang thứ nhất khi chạy AppImage trực tiếp qua `APPIMAGE_EXTRACT_AND_RUN=1` khớp từng điểm ảnh với bản giải nén. |

Gói `Folio-0.4.0-x86_64.AppImage` có 53.004.792 byte. SHA-256 là `4df365fabe622fbe10535cde8f4d20667a5973ac847e55720444e77647d591fe`. Đã đối chiếu lại với tệp `.sha256` sau kiểm thử. Gói chưa ký. Tệp thử và tệp kiểm tra nằm trong `out/editing-next/pack-<commit>/dist/`. Lần dựng RC5 trước đây từng dừng vì SIGTERM tại bước 58/304 và đã hoàn tất khi dựng lại.

**Cách dựng.** Dùng các lớp Ubuntu và Qt sẵn có trong Docker cục bộ, gồm cả gói phát triển GIF cũ. Folio không liên kết thêm libgif. Dùng bản lưu của linuxdeploy, plugin Qt, runtime và giấy phép ICU. Kiểm tra cả bốn SHA-256 theo [Dockerfile](../../packaging/linux/Dockerfile). Các bước biên dịch, thử, đóng gói và chạy gói đều tắt mạng, giới hạn hai công việc biên dịch đồng thời. CMake cảnh báo về GuiPrivate dùng để đo trình chiếu Wayland trong `ink-benchmark`. Gói ứng dụng mang đúng bản Qt đã dùng để dựng.

**Đọc chéo.** Dùng hai bản sao riêng, một của v0.3.1 với 9 đối tượng và một của v0.4.0 với 11 đối tượng. Mỗi bản có hai trang. Viết một nét ngang, lưu và đóng. Mở lại, chọn riêng nét mới, xoay 90°, lưu, đóng, mở bằng AppImage v0.3.1 rồi mở lại trong RC11. Sau cả bốn bước trên mỗi bản, kiểm tra SQLite, khóa ngoại, số đối tượng và schema 1 đều đạt. 20 đối tượng gốc giữ nguyên dữ liệu, ba mẫu mỗi nét mới giữ lực và bán kính sau khi xoay. Vùng trang 296 × 420 px khi mở lại trong RC11 trùng với lúc vừa sửa.

So với v0.3.1, trang cũ trùng từng điểm ảnh. Trang có khung chữ v0.4.0 khác 2.652 điểm ảnh trong vùng chữ, tối đa 3 mức trên thang 0–255 mỗi kênh. Đã thấy đúng sai khác này ở RC5. Dữ liệu gốc và vị trí xuống dòng giữ nguyên.

### V38 · Gói Linux và Windows trên GitHub Actions

[Lượt kiểm tra trên `main` tại `d9e2e67`](https://github.com/DamPhuQuy/Folio/actions/runs/52981025847) dùng cùng mã ứng dụng và mã đóng gói với RC11. Mỗi môi trường đều đạt 21/21 bộ CTest.

- **Linux x86-64.** Hai bản GCC 14 và GCC 16 đều đạt. AppImage qua `--smoke-test` trong Ubuntu 24.04. Sau khi tải gói về và kiểm tra SHA-256, đã chạy trực tiếp trên Radeon 780M, mở bản sao sổ có tên tiếng Việt rồi đóng. Tệp giữ nguyên từng byte và ảnh vùng trang trùng với RC11.
- **Windows x64.** Trên Windows Server 2025, [bước đóng gói](../../packaging/windows.sh) giải nén ZIP, kiểm tra thư viện MSVC rồi chạy `folio.exe --smoke-test` khi thư mục Qt SDK đã được loại khỏi `PATH`. Đã nạp QML, kiểm tra biểu tượng và hỗ trợ JPEG, tạo, lưu và đọc lại trang đầu trong sổ tạm. Phép thử gói dùng kết xuất phần mềm. Đã tải lại ZIP, đối chiếu SHA-256, kiểm tra CRC của 135 tệp và xác nhận `folio.exe` là bản x64.

### V39 · Lỗi và giới hạn còn lại

| Mức | Kết quả và quyết định |
| --- | --- |
| P0 · Xuất sai phiên bản | Đã sửa từ RC9. [Kiểm thử Retry failed](#kiểm-tra-bổ-sung-sau-thử-tải) xác nhận không ghi đè đích bằng dữ liệu chưa được duyệt. Giữ kiểm tra phiên bản nguồn ở mọi lần thử lại. |
| P1 · Tô sáng tại 4K | Hai chuỗi sau Paste trượt ngưỡng ở RC10. [Đo lại ở RC11](PERFORMANCE.md#v34--chỉnh-sửa-và-viết-tiếp-sau-khi-dán) đạt cả 108 chuỗi và 644 khung ảnh đối chiếu trùng nhau. |
| P1 · Chuyển nguồn điện | Một trong 1.412 chuỗi trượt với P99 41,271 ms gần thời điểm chuyển sang pin. [Thử lại](PERFORMANCE.md#rc11-khi-đổi-nguồn-điện) trên cùng bản dựng với ba lần rút và ba lần cắm sạc, P99 cao nhất tại Qt là 27,760 ms. Chưa tái hiện lần trượt và chưa xác định nguyên nhân. |
| P2 · Tệp đổi khi xuất | Có thể phải lập lại danh sách xuất nếu tự lưu cập nhật tệp trong lúc chụp dữ liệu. Giữ quyết định dừng an toàn và lời nhắc mở lại Export để xác nhận bản mới. Xem [các lượt bị gián đoạn](PERFORMANCE.md#lượt-bị-gián-đoạn). |
| P2 · Tài liệu đang bị khóa | Đã sửa thông báo sai định dạng từ RC10. Khi một tiến trình khác giữ khóa, thử lại sau khi nhả khóa. Nếu không ghi được tệp gốc, kiểm tra bản phục hồi trước khi đóng sổ. |
| P3 · Sai khác khi hiển thị | Hoãn xử lý sai khác nhỏ ở cạnh chữ trên nút Done và trong khung chữ khi đọc chéo. Đã kiểm tra nội dung lưu và vị trí xuống dòng. |
| P3 · Trình đơn Linux | `desktop-file-validate` lưu ý ứng dụng có thể hiện ở cả Office và Education. Giữ phân loại hiện tại. Đã thử mở tệp qua mục ứng dụng. |

**Chưa xác minh.** Còn thử trực tiếp toàn bộ tổ hợp [nút hông sau sửa](#m4--hai-nút-hông) và nghe trình đọc màn hình thật. Trên Windows còn thử bút, GPU vật lý, bộ gõ Việt, sửa sổ cũ trong bản ZIP và trao đổi sổ với Linux. Thử lỗi ổ đĩa và bộ nhớ dùng dữ liệu mô phỏng trên bản sao.

### V40 · Quyết định phát hành

**Chốt phát hành [Folio v0.4.0](https://github.com/DamPhuQuy/Folio/releases/tag/v0.4.0).** Ứng dụng và mã đóng gói giữ nguyên từ `62a2f90`. Áp dụng ngưỡng P1 cho các lượt đối chứng giữ nguyên chế độ nguồn theo Q38. Không có lần trượt trong 4.828 phép kiểm tra chuẩn và 2.845 vòng trên AC. Giữ lần trượt khi đổi nguồn ở V39 để theo dõi riêng vì điều kiện nguồn đã thay đổi. Ba lần thử lại chưa đủ để kết luận đã khắc phục.

[Quy trình phát hành](../AUTOMATION.md#publishing-a-release) dựng lại gói từ thẻ `v0.4.0`. Dùng tệp `.sha256` đi kèm từng gói trên trang phát hành để kiểm tra bản tải về. Mã băm của bản dựng cục bộ ở V38 chỉ dùng cho lần thử đó.

## Ma trận V01–V40

| Ca | Q | Thao tác | Điều kiện đạt |
| --- | --- | --- | --- |
| V01 | Q01, Q02, Q03 | Mở bản ổn định v0.3.1 và bản thử v0.4.0 trong hai hồ sơ riêng. Viết, lưu, đóng, mở lại và sửa nét. | Có bản gốc đối chứng, tệp thử độc lập và kết quả đọc lại. Thử nghiệm giới hạn ở đợt chỉnh sửa v0.4.0. |

- Dùng thư mục tạm riêng cho cấu hình, dữ liệu, phục hồi và đầu ra. Chỉ gây lỗi trên bản sao và ổ thử. Giữ tệp gốc cùng mã băm, phiên bản, commit và mã băm từng gói.
- Sao chép [tệp schema 1](../../app/tests/document/portable-v1.folio) có [dữ liệu cũ `sINK`](../FORMAT.md#legacy-page-metadata). Tạo hai sổ khác khổ giấy, mỗi sổ nhiều trang, có nét thư pháp biến thiên lực, chấm nhỏ, hai lượt tô sáng, hình học, ảnh trong suốt và chữ Việt. Thêm nội dung đánh dấu dễ tìm ở vùng bị che, phần đã xóa và metadata.
- Đối chiếu thứ tự trang, thứ tự vẽ, hình học, bán kính, lực, màu, độ trong suốt, chữ, ảnh và giấy trước và sau từng thao tác. Dùng ảnh đối chiếu cho phần nhìn thấy, đọc lại đối tượng để bắt lỗi mất khả năng chỉnh sửa.

## M1–M3 · Vùng chọn, clipboard và xoay

| Ca | Q | Thao tác | Điều kiện đạt |
| --- | --- | --- | --- |
| V02 | Q04, Q05 | Dùng Box và Lasso sao chép nhóm hỗn hợp trong trang, sang trang khác rồi sang tab khác. Sửa riêng một nét và một chữ ở đích. | Giữ từng đối tượng, thứ tự, vị trí tương đối và đặc tính nét. Sửa bản dán không ảnh hưởng nguồn. |
| V03 | Q05, Q15 | Che chữ trong ảnh bằng nét mực đục. Dán sang ứng dụng khác khi nét che được chọn rồi khi chỉ chọn ảnh. Đọc mọi kiểu MIME, kênh RGB dưới điểm ảnh trong suốt và metadata PNG. | Chỉ chia sẻ ảnh phần nhìn thấy của vùng chọn trên nền trong suốt. Không lộ chữ bị che, dữ liệu sửa được, lịch sử hoặc `sINK`. Bản sửa được chỉ ở RAM trong phiên Folio. |
| V04 | Q05, Q34 | Bắt đầu mỗi lượt bằng Copy vùng chọn. Thử riêng lệnh Copy page as picture, thay clipboard từ bên ngoài bằng PNG giống hệt, ảnh khác, chữ hoặc dữ liệu hỏng, và khởi động lại Folio. | Lệnh cả trang cho ảnh cả trang. Dán đúng ảnh mới nếu hợp lệ. PNG giống hệt vẫn là ảnh, không khôi phục nhóm cũ hoặc nhận dữ liệu ngoài làm đối tượng nội bộ. |
| V05 | Q12, Q13, Q34 | Gây lỗi tạo bản sao, ghi clipboard hoặc lưu bước Undo trước Cut. Sau Cut thành công, gây lỗi Paste ở tab đích. Thử lại khi có chỉnh sửa xen giữa ở nguồn. | Cut chỉ xóa nguồn sau khi có bản sao hợp lệ và có thể Undo. Lỗi Paste giữ đích nguyên vẹn và cho quay về nguồn để khôi phục. Nút quay lại không hoàn tác nhầm sửa đổi mới hơn. |
| V06 | Q13 | Copy, Cut, Paste, đổi cỡ và xoay một nhóm. Undo rồi Redo xuyên trang và ở hai tab. | Copy không thêm bước. Mỗi lần chỉnh hoàn tất có một bước. Undo ở đích gỡ bản dán, Undo ở nguồn phục hồi nội dung cắt. Hai sổ có lịch sử độc lập. |
| V07 | Q14 | Mở sổ chỉ đọc. Khoanh, sao chép, rồi thử kéo, Cut, Paste, Delete, đổi cỡ và xoay bằng bút lẫn phím. | Chọn và Copy được. Mọi lệnh sửa bị chặn. Tệp và trạng thái đã lưu giữ nguyên. |
| V08 | Q06, Q24 | Sau Copy và Cut, chuyển trang. Thử `Ctrl+V`, nút Paste tạm ở mép trang và lệnh trong Insert. | Phím dán giữa khung nhìn. Lệnh bằng bút chờ chạm để đặt. Nhóm mới vẫn được chọn. |
| V09 | Q16 | Dán gần mép, dán sang giấy nhỏ hơn rồi thử vượt giới hạn đối tượng hoặc ảnh. | Giữ kích thước nếu vừa. Khi cần, thu đồng tỷ lệ và báo mức thu. Vượt giới hạn thì hủy cả nhóm, không để lại một phần. |
| V10 | Q23, Q24 | Chọn ở bốn góc trong Standard, Minimal và Focus. Ẩn nhóm Writing, để thanh chính tự ẩn, kéo và xoay. | Lệnh nổi vẫn dùng được, tránh mép và tay cầm, tạm ẩn khi kéo hoặc xoay. Vẫn có đường dán bằng bút khi chưa chọn gì. |
| V11 | Q26 | Thử toàn bộ bảng phím Q26 trên trang, trong ô tìm kiếm, ô số và khi sửa chữ. | `Ctrl+C/X/V` đúng nơi nhận. `Ctrl+R` và `Ctrl+Shift+R` xoay phải và trái 90°. `R` vẫn chọn hình chữ nhật. Delete, Backspace, Esc và Ctrl+Enter đúng ngữ cảnh. |
| V12 | Q06, Q13, Q17, Q26 | Nhấn Esc khi chờ đặt, đang kéo hoặc xoay. Thử lại khi có menu và đang ở Focus. | Hủy từng thao tác tạm trước khi thoát Focus. Không đổi nội dung, không thêm bước Undo. |
| V13 | Q07, Q08, Q25 | Xoay nét, tô sáng và hình quanh tâm nhóm. Thử góc tự do, Shift, căn 15° bằng bút và hai nút ±90°. | Hiện góc khi kéo, xoay đủ vòng. Tay cầm có vùng chạm ổn định theo zoom. Nhóm có chữ hoặc ảnh bị khóa xoay toàn bộ. |
| V14 | Q17, Q25 | Xoay sát mép và xoay nhóm quá dài để vừa giấy. | Tự dịch vào trong, giữ nguyên kích thước. Nếu không vừa, báo góc không hợp lệ và cho về góc cũ. Tay cầm vẫn trong tầm chạm. |
| V15 | Q22, Q39 | Kéo và xoay qua biên các ô dựng hình trên GPU. So ảnh khi nhả, sau Undo/Redo và sau mở lại. | Chỉ hình xem trước được phép giảm chi tiết. Khung hoàn chỉnh đủ nét và đúng vị trí, không bóng cũ, mất chấm, mảnh nét hoặc thay đổi độ đậm tô sáng. |

## M4–M5 · Bút và chữ trên trang

| Ca | Q | Thao tác | Điều kiện đạt |
| --- | --- | --- | --- |
| V16 | Q09, Q10, Q29 | Dùng cấu hình mới, gán từng chức năng cho hai nút. Thử giữ, bật/tắt và vô hiệu hóa. | Mặc định giữ nút 1 để tẩy, nút 2 để Lasso nếu có. Thử được cả kéo trang, Undo, Redo và chuyển bút. Cấu hình chung cho các bút của tài khoản trên máy. |
| V17 | Q10, Q18, Q19 | Nhấn và thả giữa nét. Giữ Undo hoặc Redo trong lúc viết và qua lúc nhấc bút, sau đó nhả rồi nhấn lại. Khi đang dùng Box, khoanh bằng nút Lasso và thả nút. | Không đổi công cụ giữa nét. Lệnh nhấn giữa nét bị bỏ qua hoàn toàn. Lần nhấn mới sau khi nhấc bút thực hiện đúng một bước. Vùng chọn còn để sửa, chạm ngoài trở về bút trước, tùy chọn Box vẫn còn. |
| V18 | Q29, Q30 | Trong Writing → Pen buttons, thử nút nhận được, nút thiếu tín hiệu và chuột phải. Đặt lại riêng nút bút. | Hiện đúng nút, trạng thái nhấn/thả hoặc báo chưa nhận. Chuột phải vẫn là chuột. Vùng thử không sửa sổ. Reset giữ hiệu chỉnh lực và độ dày. |
| V19 | Q31 | Xen kẽ ba bút có màu, cỡ và thiết lập khác nhau, rồi dùng nút chuyển bút nhiều lần. | Đổi qua lại đúng hai bút vừa dùng, giữ đặc tính riêng của từng bút. |
| V20 | Q29, Q32 | Khởi động lại, xuất Settings rồi nhập ở hồ sơ khác hai lần, lần sau chọn nhóm nút. | Cấu hình tồn tại cục bộ, không theo tệp ghi chú. Nhập mặc định giữ gán nút ở đích. Chọn nhập mới thay đổi. |
| V21 | Q11, Q27, Q28 | Chạm để gõ, kéo tạo khung, sửa trực tiếp, đổi cỡ, màu và định dạng. Kéo cạnh rồi dùng ± trên nhóm. | Chạm mở rộng tới mép phải, kéo đặt chiều rộng. Chữ xuống dòng và tăng chiều cao. Kéo cạnh giữ cỡ chữ, ± đổi cả nhóm. Thanh định dạng và con trỏ bám khung. |
| V22 | Q20, Q21 | Nhập đoạn quá cao và chuỗi sát giới hạn 20.000 đơn vị UTF-16, tính cả dấu xuống dòng lưu cho bản cũ. | Báo lỗi trước khi áp dụng nếu vượt giới hạn. Giữ nguyên phần nhập để sửa, không cắt chữ, co phông hay tự thêm trang. |
| V23 | Q26, Q27, Q35 | Gõ Telex bằng Fcitx/Lotus trên Linux và bộ gõ Việt thực trên Windows. Gõ “Tiếng Việt”, sửa giữa câu, dán Unicode, nhấn Esc khi ghép dấu, xác nhận bằng Ctrl+Enter rồi Undo/Redo. | Bộ gõ xử lý phần đang ghép trước. Không mất hoặc lặp chữ, nhảy con trỏ, kích hoạt công cụ hay sinh bước Undo từ chữ chưa xác nhận. |
| V24 | Q27, Q35, Q37 | Cuộn, zoom, đổi màn hình khác DPI và chuyển cửa sổ trong lúc nhập. | Vị trí nhập, vùng chọn chữ và khung dàn dòng khớp với trang. Không lưu chữ đang ghép thành nội dung trùng hoặc làm mất phần đã xác nhận. |

## M6 · Kiểm chứng tích hợp

| Ca | Q | Thao tác | Điều kiện đạt |
| --- | --- | --- | --- |
| V25 | Q03, Q33 | Mở tệp 0.3.1 bằng 0.4.0. Xoay nét, dán nhóm, thêm khung chữ, lưu rồi mở và sửa bằng ứng dụng 0.3.1 thật. | Bản cũ đọc được schema 1, sửa được từng đối tượng. Đúng vị trí nét xoay, đủ chữ và ngắt dòng. Tệp thường giữ `sINK` cũ nếu có. |
| V26 | Q03, Q21, Q33 | Trên ba bản sao, dùng 0.3.1 lần lượt sửa nét khác, sửa và xóa một phần đoạn chữ, tạo Share editable copy. Mở lại mỗi bản trong 0.4.0. | Ưu tiên chữ hiện hành, không hồi sinh chữ đã xóa do thông tin dàn dòng cũ. Cho phép mất tự ngắt ở khung đã sửa nếu chỉ còn ngắt thủ công. Bản chia sẻ giữ đối tượng hiện tại, loại lịch sử và dữ liệu cũ. |
| V27 | Q15, Q33 | Đổi tệp giữa Linux và Windows. Xuất PDF, PNG và JPEG. So trang sau khi mở lại với ảnh đối chiếu, thử trích chữ bị che trong PDF. | Bố cục, ngắt dòng và phần hiển thị đúng. Đầu ra để xem không lộ dữ liệu bị che. Bản chỉnh sửa ở V26 vẫn cho di chuyển vật che. |
| V28 | Q12, Q34 | Thử với sổ đã lưu và bản nháp, cắt cả nét mới chưa kịp lưu. Ngắt tiến trình khi Cut, sau khi nguồn tự lưu trước Paste, trong lúc Paste và khi ghi đích. Mở lại cả hai sổ cùng nhật ký SQLite nếu có. | Mỗi lần ghi để lại trạng thái nhất quán. Chứng minh lấy lại được nội dung cắt khi đích chưa nhận đủ, kể cả sau khi mất clipboard và Undo. Mất bản cuối của nội dung là P0. |
| V29 | Q34 | Giả lập đầy ổ, mất quyền ghi, tháo ổ, sửa tệp từ ngoài và lỗi cấp phát khi dán. | Không ghi đè thay đổi bên ngoài, không báo đã lưu sai. Giữ bản sửa có thể cứu. Mở lại và kiểm tra nội dung sau phục hồi. |
| V30 | Q10, Q18, Q19, Q30, Q36 | Lặp ca nút bằng sự kiện mô phỏng rồi bút thật. Đổi nhanh, rút thiết bị hoặc đổi cửa sổ khi đang giữ nút. | Không kẹt tẩy, nối nét hay thêm Undo. Mất thiết bị kết thúc ở điểm hợp lệ cuối, mất tiêu điểm hủy thao tác dở. Ghi riêng từng thiết bị và trình điều khiển. |
| V31 | Q23, Q24, Q25, Q37 | Đặt thanh nổi, nút Paste, tay cầm và Text box ở bốn góc. Thử các tổ hợp hiển thị bên dưới. | Dùng được kể cả khi thu hẹp, không cắt nút, chiếm nét bút hoặc đổi zoom tài liệu. |
| V32 | Q26, Q37 | Thử bằng chuột, stylus, chỉ bàn phím và trình đọc màn hình. Bật High Contrast, Reduce Motion. | Đi được bằng Tab, Shift+Tab, Enter, Space, Esc. Đọc đúng tên, trạng thái và lỗi. Viền tiêu điểm ≥ 2 px, vùng chạm ≥ 36 × 36 px hoặc 32 × 32 px ở Compact. |

V30 dùng [GAOMON GM156 HD và OpenTabletDriver](../adr/0001-native-desktop-migration.md) làm tham chiếu Linux. Thiết bị chưa được thử ghi **Chưa xác minh**. V31–V32 theo [ma trận giao diện](../settings/VERIFICATION.md), từ 750 × 480 đến 3840 × 2160, DPI 100%, 125%, 150%, 200%, tỷ lệ Folio 85%, 90%, 100%, 110%, 125%, 150%. Bao phủ Standard, Minimal, Focus, các theme tích hợp và theme cá nhân. Ghi tổ hợp đã chạy và phần còn thiếu.

## M7 · Đo trên GPU vật lý

| Ca | Q | Thao tác | Điều kiện đạt |
| --- | --- | --- | --- |
| V33 | Q38 | Dựng Release, chạy ở 60 Hz với cửa sổ 1180 × 800 và 4K. Xác nhận trình dựng OpenGL cùng hoạt động GPU của tiến trình. | Có dữ liệu từng lượt và thông số môi trường. Tách dựng phần mềm, GPU vật lý, kích thước cửa sổ và đầu ra thực tế. |
| V34 | Q22, Q38, Q39 | Trên trang chuẩn, đo từng bước chọn, Copy, Paste, di chuyển và xoay. Đối chiếu khung cuối với V15. | Đạt ngưỡng từng cỡ nhóm trong bảng dưới. Ghi riêng ca ảnh lớn, chữ và nhiều nét chồng nhau. |
| V35 | Q38, Q40 | Khởi động tới khi viết được. Đo ba bút, cả khi viết ngay sau Paste, sau nghỉ 1, 2, 5 giây, khi xử lý clipboard, tự lưu, xuất PDF và sao lưu riêng lẻ hoặc đồng thời. | Khởi động ≤ 1 giây. P99 và từng lần chạm đầu ≤ 33,3 ms, khoảng cập nhật lớn nhất ≤ 50 ms. Không mất mẫu, mất nét, trượt khung bắt buộc hay sai nét. |
| V36 | Q40 | Dùng Natural với cùng số nét và mẫu. Đo CPU và các bộ đếm bộ nhớ qua nhiều tab. | Thời gian CPU tăng tối đa 5% so với đối chứng. Trang và ảnh thu nhỏ cộng lại ≤ 256 MiB. Undo và Redo cộng lại ≤ 256 MiB riêng. |
| V37 | Q41 | Chạy 30 phút liên tục trên 10 tab, lặp viết, tẩy, đổi bút, sửa chữ, Cut/Copy/Paste giữa sổ, xoay, đổi cỡ, Undo/Redo, tự lưu và xuất nền. | Không treo, lỗi dựng hình hay tăng bộ nhớ kéo dài sau khi giải phóng và ổn định. Kiểm tra lại dữ liệu sau đóng và mở từng sổ. |

### V34 · Tải chuẩn 200 điểm mẫu mỗi nét

| Chỉ số | 1.000 nét | 5.000 nét | 10.000 nét |
| --- | --- | --- | --- |
| Hoàn tất chọn vùng | ≤ 50 ms | ≤ 150 ms | ≤ 300 ms |
| Copy | ≤ 100 ms | ≤ 250 ms | ≤ 500 ms |
| Paste | ≤ 100 ms | ≤ 250 ms | ≤ 500 ms |
| P99 trong lúc di chuyển hoặc xoay | ≤ 33,3 ms | ≤ 33,3 ms | ≤ 33,3 ms |
| Nhả bút đến khung hoàn chỉnh | ≤ 100 ms | ≤ 250 ms | ≤ 500 ms |

- Dán sang trang trắng mới cùng khổ mỗi lượt. Kiểm tra đủ nét cả sau khi lưu và mở lại. Với 10.000 nét, 200 mẫu mỗi nét và 32 byte mỗi mẫu, riêng mẫu đã chiếm 64.000.000 byte, gần [giới hạn 64 MiB mỗi trang](../FORMAT.md#standalone-document). Dán nhân đôi lên trang nguồn phải bị từ chối an toàn ở V09. Tách thời gian từ chối khỏi kết quả Paste thành công.
- Đo chọn từ lúc khép vùng tới khi khung và lệnh hoạt động. Đo Copy từ lệnh tới khi cả bản nội bộ và ảnh cho ứng dụng nhận đều dùng được. Đo Paste từ lệnh hoặc lần chạm đặt tới khung đúng có thể sửa. Ghi riêng thời gian nhả bút đến khung đầy đủ sau khi bỏ hình xem trước.
- Giữ nguyên máy, chế độ nguồn, GPU, driver, Qt, trình biên dịch, DPI và bộ dữ liệu cho mỗi cặp. Dùng `QSG_INFO=1` và bộ đếm GPU của tiến trình. Tách lượt nguội và đã làm nóng. Mỗi kịch bản chính có ít nhất 5 lượt mỗi bản, xen kẽ v0.3.1 và v0.4.0. Chức năng mới chỉ đo v0.4.0, ghi **Không có đối chứng** ở bản cũ.
- Theo [quy trình đo](../NATIVE.md#verify-the-build), dùng mẫu có lịch định trước ở 200 Hz tới `frameSwapped` chứa cập nhật đó. Khoảng lớn nhất tính cả chờ khung đầu, trừ khoảng nghỉ chủ ý. Ghi phản hồi trình chiếu Wayland riêng khi có. Hai mốc đều chưa đo từ tiếp xúc vật lý tới ánh sáng màn hình.
- Lưu mẫu thô, trung vị, P95, P99, giá trị xấu nhất và số lượt trượt theo ca. Đánh giá từng lượt, không dùng trung vị để che lượt trượt. Chỉ loại khi có bằng chứng nhiễu ngoài ứng dụng, lưu cả lượt gốc và lý do. Với V37, ghi chuỗi thời gian RAM tiến trình, bộ nhớ GPU, CPU, độ trễ và lỗi trước tải, trong tải và sau giải phóng.

## M8 · Gói cài đặt và phát hành

| Ca | Q | Thao tác | Điều kiện đạt |
| --- | --- | --- | --- |
| V38 | Q37, Q43 | Theo [quy trình đóng gói](../AUTOMATION.md), chạy kiểm thử tự động, kiểm tra AppImage và ZIP Windows đã giải nén. Viết, lưu, mở lại và sửa trên từng gói. | Đúng phiên bản, đủ phụ thuộc, mở được tệp cũ. CTest ngoài màn hình và kiểm tra khởi động bằng phần mềm được ghi riêng với kiểm tra OpenGL trong phiên đồ họa. |
| V39 | Q42, Q43 | Tổng hợp lỗi và ca thiếu bằng chứng. Đối chiếu commit của gói thử với bản dự định gắn tag. | Không còn P0 hoặc P1. Mỗi P2 có quyết định riêng. Ghi rõ P3 hoãn và mọi hạng mục chưa xác minh. |
| V40 | Q43 | Giữ v0.3.1 ổn định trong lúc thử. Chỉ khi đã chốt phát hành mới đẩy tag `v0.4.0`. Kiểm tra gói được công bố. | [Workflow](../../.github/workflows/desktop.yml) tạo đúng AppImage Linux x86-64 và ZIP Windows x64 cùng hai tệp SHA-256. Xác minh mã băm từng gói tải lại. |

**Phân loại lỗi.** P0 gồm mất dữ liệu, hỏng tệp hoặc lộ thông tin. P1 gồm ứng dụng thoát bất thường, chức năng chính hỏng, nét sai hoặc trượt ngưỡng bắt buộc. P2 có cách xử lý thay thế. P3 là lỗi thẩm mỹ nhỏ.

**Nhật ký từng lượt.** Ghi mã V, commit, gói, hệ điều hành, phần cứng, cấu hình, dữ liệu, kết quả mong đợi và thực tế, trạng thái, liên kết log, ảnh hoặc tệp thử đã loại thông tin riêng. Ca bỏ qua, thiếu thiết bị hay thiếu bằng chứng vẫn là **Chưa xác minh**.
