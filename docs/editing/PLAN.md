# Folio v0.4.0 · Kế hoạch triển khai chỉnh sửa ghi chú

**RC11 cục bộ trên Linux, ngày 31/12/2026.** Đã triển khai M0–M6 từ v0.3.1 (`219e9f3`), hoàn tất [đối chứng M7](PERFORMANCE.md) và thử [AppImage ở M8](VERIFICATION.md#m8--appimage-linux-x86-64) trên mã `62a2f90`. Chưa chốt phát hành. Còn một lần trượt gần thời điểm đổi nguồn, kiểm tra bút thật và trình đọc màn hình, cùng toàn bộ phần Windows. Xem [giới hạn và quyết định](VERIFICATION.md#v39--lỗi-và-giới-hạn-còn-lại) và [ngưỡng nghiệm thu](SPEC.md). v0.3.1 vẫn là bản ổn định.

Đầu tiên, khoanh một sơ đồ có chữ, sao chép sang sổ khác, tẩy riêng một nét rồi mở lại cả hai sổ. Sơ đồ nguồn phải nguyên vẹn. Dùng tình huống này để kiểm tra từ dữ liệu đến giao diện trước khi mở rộng sang xoay, nút bút và nhập chữ.

## Thứ tự triển khai

| Mốc | Cần hoàn tất | Kết quả kiểm tra được | Quyết định chính | Ca liên quan |
| --- | --- | --- | --- | --- |
| M0 | v0.3.1 | Phạm vi, dữ liệu mẫu và đối chứng OpenGL | Q01, Q02, Q03, Q38 | V01, V33 |
| M1 | M0 | Sao chép, cắt và khôi phục ở nguồn | Q04, Q05, Q12, Q13, Q14, Q15 | V02–V07, V28 |
| M2 | M1 | Dán và thao tác bằng bút hoặc bàn phím | Q06, Q16, Q23, Q24, Q26 | V08–V12 |
| M3 | M2 | Xoay, xem trước và hoàn tác | Q07, Q08, Q17, Q22, Q25 | V12–V15 |
| M4 | M2 | Nút bút, vùng thử và cấu hình | Q09, Q10, Q18, Q19, Q29, Q30, Q31, Q32 | V16–V20 |
| M5 | M2 | Nhập chữ trực tiếp và đọc lại bằng bản cũ | Q11, Q20, Q21, Q27, Q28, Q35 | V21–V26 |
| M6 | M3–M5 | Tương thích, phục hồi, bút thật và giao diện | Q33, Q34, Q36, Q37 | V25–V32 |
| M7 | M6 | Đối chứng hiệu năng và thử tải kéo dài | Q39, Q40, Q41 | V33–V37 |
| M8 | M6–M7 | Gói cài đặt, hồ sơ lỗi và quyết định phát hành | Q42, Q43 | V38–V40 |

Mỗi thay đổi đi kèm kiểm thử hồi quy. Các ca có nhiều thao tác được kiểm tra từng phần rồi chạy trọn vẹn khi đã tích hợp đủ công cụ. Đo lại phần bị ảnh hưởng ngay khi thay đổi đường nhận bút, dựng hình hoặc lưu nền. M7 tập hợp số liệu của cùng một bản ứng viên.

## M0 · Giữ đối chứng có thể lặp lại

1. Giữ v0.3.1 là bản ổn định. Tập trung vào chỉnh sửa ghi chú viết tay theo phạm vi v0.4.0 trong đặc tả.
2. Dựng Release trong thư mục riêng, tách hồ sơ, nháp, đích sao lưu và bản sao của [tệp schema 1](../../app/tests/document/portable-v1.folio). Chuẩn bị hai sổ nhiều trang có chữ Việt, ảnh, nét thư pháp, tô sáng, hình học và nội dung bị che. Giữ mẫu gốc để đối chiếu.
3. Ghi cấu hình máy, chạy [bộ đo hiện có](../NATIVE.md#verify-the-build) và lưu số liệu thô. Đo các hành vi chung trên cả hai bản. Ghi rõ ca chỉ có ở v0.4.0.

### Tạo lại dữ liệu M0

Từ thư mục gốc, dùng thư mục build riêng và một thư mục đích chưa tồn tại. Nếu bỏ biến `FOLIO_TEST_EDITING_DIR`, bài thử tạo rồi tự dọn tệp tạm.

```sh
cmake -S app -B out/m0 -DCMAKE_BUILD_TYPE=Release
cmake --build out/m0 --target document-tests ink-tests ink-benchmark folio --parallel 4
QT_QPA_PLATFORM=offscreen FOLIO_TEST_EDITING_DIR="$PWD/out/m0/books" \
  ./out/m0/document-tests portableV1 editingBooks
```

[Bài thử](../../app/tests/document/document_tests.cpp) tạo hai sổ A7 và A8, ảnh tham chiếu trang đầu bằng QPainter và một bản sao `portable-v1.folio`. Bài thử mở lại từng sổ, gỡ nét che trên bản sao rồi đối chiếu với trang trước khi che. Mỗi sổ mới có UUID riêng. Dùng bản sao của [bộ mẫu gốc](measurements/m0) khi cần cùng dữ liệu từng byte.

## M1 · Bảo toàn vùng chọn và nguồn khi cắt

1. Tách quyền chọn và sao chép khỏi quyền sửa trong [xử lý thao tác](../../app/src/canvas/input/gesture.cpp). Cho phép Box và Lasso trên sổ chỉ đọc. Kiểm tra quyền sửa lại trước mọi thay đổi.
2. Giữ bản sao chỉnh sửa được trong RAM của phiên Folio, gồm thứ tự đối tượng, vị trí tương đối, mẫu nét, áp lực và tài nguyên cần thiết. Khi clipboard hệ thống bị thay thế, tránh dán nhầm bản nội bộ cũ. Mở rộng [đường sao chép ảnh](../../app/src/sheet/output/output.cpp) để xuất PNG nền trong suốt của phần nhìn thấy. Tính cả vật che ngoài vùng chọn, loại dữ liệu ẩn khỏi cả điểm ảnh trong suốt và metadata. Không gửi đối tượng gốc ra clipboard hệ thống.
3. Trước khi xóa, kiểm tra kết quả sao chép, vùng chọn còn đúng phiên bản và khả năng ghi một bước [Undo ở nguồn](../../app/src/sheet/session/document_history.cpp). Nếu bất kỳ bước nào lỗi, giữ nguyên nguồn. Copy không ghi lịch sử. Cut và Paste có bước hoàn tác riêng ở từng tài liệu.
4. **Phòng sự cố giữa Cut và Paste.** [Tự lưu](../../app/src/sheet/session/autosave.cpp) có thể ghi nguồn đã cắt trước khi đích được lưu. Vì [lịch sử định kỳ](../../app/src/workspace/recovery/backup.cpp) có thể bỏ qua mốc gần nhất trong 15 phút, mỗi lần Cut lưu riêng trang nguồn vào `History/Cuts`, kể cả nét chưa kịp lưu. Đọc lại mốc trước khi xóa. Sau sự cố, vào **Settings → Storage & Recovery → Pages before Cut → Restore a copy…** để khôi phục trang thành sổ riêng và giữ nguyên các sửa đổi mới hơn.

**Qua mốc khi** [kiểm thử tài liệu](../../app/tests/sheet/documents_tests.cpp) tái hiện được tự lưu sau Cut, ngắt tiến trình rồi lấy lại dữ liệu nguồn khi RAM và Undo của phiên cũ đã mất. Kiểm tra thêm với bản nháp và lỗi ghi mốc.

## M2 · Dán và điều khiển vùng chọn

1. Dùng [quy tắc đổi cỡ nhóm](../../app/src/page/editing/selection.cpp) để đặt nhóm lên trang đích. Cấp ID mới theo thứ tự vẽ, giữ tỷ lệ, dịch vào trang trước khi thu nhỏ. Kiểm tra toàn nhóm rồi áp dụng một `PageEdit`. Khi lỗi, giữ nguyên đích và cho quay về nguồn nếu vừa Cut.
2. Nối [thanh công cụ](../../app/qml/WritingTools.qml) và [trang viết](../../app/qml/PageView.qml) với hai cách đặt nội dung. Phím tắt dán ở giữa vùng nhìn thấy. Nút Paste chờ chạm bút. Giữ đường dán ảnh ngoài Folio. Chọn nhóm vừa dán và báo nếu đã thu nhỏ.
3. Đặt [thanh lệnh](../../app/qml/SelectionTools.qml) cạnh vùng chọn, nút Paste tạm ở mép và lệnh thường trực trong Insert. Giữ thao tác được khi thanh chính ẩn. Kiểm tra phím tắt trong [kiểm thử QML](../../app/tests/qml/ui_tests.cpp), nhất là khi ô nhập, tìm kiếm hoặc hộp thoại đang nhận phím.

## M3 · Xoay và xem trước

1. Trong [vùng chọn](../../app/src/canvas/editing/selection.cpp), xoay các điểm gốc quanh tâm chung, giữ bán kính và lực nhấn. Tính lại biên kể cả bề dày nét. Dịch nhóm vào trang nếu vừa, hủy góc không hợp lệ. Khóa xoay khi có ảnh hoặc chữ.
2. Thêm tay cầm, số đo góc, căn 15° và xoay nhanh ±90°. Khi cần, giảm chi tiết riêng phần xem trước. Lúc nhấc bút, dựng lại từ mẫu gốc và ghi một bước Undo. `Esc` khôi phục trạng thái trước khi kéo.

**Qua mốc khi** [kiểm thử OpenGL](../../app/tests/canvas/ink_tests.cpp) đối chiếu được ảnh lúc kéo qua ranh giới ô dựng hình, sau khi thả, sau Undo và khi mở lại. Đo riêng thời gian tạo vùng chọn, kéo và hoàn tất.

## M4 · Nút bút và Settings

1. Phân biệt nút hông, đầu tẩy và chuột trong [đường nhận bút](../../app/src/canvas/input/input.cpp). Xử lý giữ hoặc bật/tắt, đổi giữa hai bút gần nhất, giữ vùng chọn sau khi thả Lasso. Hoãn đổi công cụ đến nét tiếp theo. Bỏ qua Undo/Redo giữa nét và ngăn lặp khi giữ nút. Xóa trạng thái giữ khi mất tiêu điểm hoặc mất thiết bị.
2. Thêm Pen buttons trong [Writing](../../app/qml/settings/SettingsCatalog.qml), nhận diện nút và thử trong [vùng thử](../../app/qml/settings/WritingTrial.qml). Lưu chung theo tài khoản trên máy, reset riêng. Mở rộng [nhập và xuất Settings](../../app/src/settings/transfer.cpp) để bỏ chọn nhóm nút theo mặc định khi nhập.

**Qua mốc khi** [kiểm thử đầu vào](../../app/tests/canvas/input_tests.cpp) bao phủ nhấn, nhả và gián đoạn. Vùng thử giữ nguyên sổ, lịch sử và lựa chọn công cụ của từng tab.

## M5 · Nhập chữ trực tiếp

1. Dùng [khung chữ trên trang](../../app/qml/TextEditor.qml). Dùng chung cách [dàn chữ](../../app/src/page/objects/objects.cpp) khi nhập, vẽ và xuất. Tách kéo cạnh đổi chiều rộng khỏi đổi cỡ nhóm. Khi tràn trang, giữ nguyên chữ để sửa.
2. Tách phần đang ghép dấu khỏi chữ đã xác nhận. Ưu tiên bộ gõ khi xử lý phím. Kiểm tra vị trí con trỏ khi cuộn và zoom. Thử gõ trực tiếp bằng Fcitx/Lotus trên Linux và bộ gõ Việt trên Windows.
3. Giữ `txt` có xuống dòng cho v0.3.1, kèm [chiều rộng và vị trí ngắt tự động](../FORMAT.md#text-wrapping-in-schema-1) cho bản mới. Tính cả dấu xuống dòng khi kiểm tra giới hạn. Nếu bản cũ sửa chữ, ưu tiên nội dung mới và giữ ngắt dòng thủ công khi thông tin dàn trang không còn khớp. Kiểm tra [bộ đọc ghi](../../app/src/document/objects.cpp), [lọc bản chia sẻ](../../app/src/sharing/output/batch.cpp) và [xuất PDF](../../app/src/sharing/output/pdf.cpp). Chỉ giữ trường đã xác thực.

## M6 · Kiểm tra tích hợp

1. Dùng hai ứng dụng thật trên bản sao thử. Đi từ v0.3.1 sang v0.4.0 rồi thử chiều ngược lại. Ở bản cũ, tách ba ca sửa nét khác, sửa chính đoạn chữ và tạo bản chia sẻ. Mở lại ở bản mới, đối chiếu nét, chữ, ngắt dòng, ảnh và các bản xuất. Kiểm tra chữ đã xóa không xuất hiện lại.
2. Thử lỗi ghi, ngắt tiến trình, mất ổ và thay clipboard theo ma trận. Sao chép lại cùng một PNG từ ứng dụng khác để phát hiện Folio dán nhầm bản sửa được. Dùng ảnh có nội dung riêng tư bị nét mực đục che. Kiểm tra PNG bằng ứng dụng nhận độc lập, kể cả khi chỉ chọn ảnh.
3. Thử nút bút thật, giao diện, DPI, Focus, bàn phím và trình đọc màn hình trên Linux và Windows. Ghi thiết bị, driver, cách tái hiện và phần chưa kiểm chứng riêng cho từng nền tảng.

## M7 · Đo hiệu năng và thử tải

Mở rộng [bộ đo](../../app/benchmarks/ink_benchmark.cpp) với dữ liệu 1.000, 5.000 và 10.000 nét. Riêng 10.000 nét × 200 mẫu × 32 byte đã chiếm 64.000.000 byte, sát [giới hạn 64 MiB mỗi trang](../FORMAT.md#standalone-document). Đo Paste lên trang trống và tách ca từ chối vượt giới hạn khi dán lặp.

Đo từ thao tác đến khung hình đúng, gồm cả lúc bỏ bản xem trước. Chạy xen kẽ đối chứng, tách nguội và nóng, ghi riêng thời gian Qt gửi khung hình và phản hồi Wayland. Xác minh GPU vật lý. Đối chiếu giới hạn đã chốt trong đặc tả, giữ mọi lượt trượt cùng nguyên nhân nếu đã biết.

Chạy thử tải 30 phút, kiểm tra bộ nhớ sau khi giải phóng tài nguyên và mở lại các tài liệu đã lưu. Lưu nhật ký, số liệu và bằng chứng theo từng commit.

## M8 · Đóng gói và quyết định phát hành

1. Chạy [quy trình đóng gói](../AUTOMATION.md) cho commit ứng viên. Thử AppImage Linux và ZIP Windows đã giải nén, kiểm tra phiên bản, viết, lưu và mở lại. Tách kết quả smoke test bằng phần mềm khỏi kiểm tra OpenGL.
2. Tổng hợp hồ sơ nghiệm thu. Chặn phát hành khi còn P0 hoặc P1, đánh giá riêng từng P2, ghi rõ P3 hoãn và ca chưa kiểm chứng. Khi sửa ứng viên, chạy lại các ca bị ảnh hưởng và cập nhật bằng chứng.
3. **Chỉ sau quyết định phát hành** mới đẩy tag `v0.4.0` trên commit đã duyệt. [Workflow](../../.github/workflows/desktop.yml) dựng lại gói và tự xuất bản khi các kiểm tra đạt. Kiểm tra đúng commit, tên, phiên bản và SHA-256 của cả hai gói công bố.
