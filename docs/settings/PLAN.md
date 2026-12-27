# Folio · Kế hoạch triển khai Settings

**Trạng thái ngày 27/12/2026 · Đã chốt Q01–Q50. Kết quả thực tế được ghi trong [hồ sơ nghiệm thu](VERIFICATION.md).**

Mục tiêu đầu tiên là mở được Settings từ cả hai lối hiện có và bàn phím, thay đổi một tùy chọn, đóng rồi mở lại Folio mà vẫn giữ nơi lưu, lịch sao lưu và nét viết. Làm xong đường đi này trước khi mở rộng tới các nhóm còn lại.

[Đặc tả](SPEC.md) quy định hành vi. [Kiến trúc](ARCHITECTURE.md) đề xuất cách tích hợp vào mã ở `b243162`. [Kế hoạch đo](PERFORMANCE.md) và [ma trận nghiệm thu](VERIFICATION.md) quy định bằng chứng cần thu. Các mã Q và M dưới đây thuộc Settings.

## Thứ tự và trách nhiệm chính

| Mốc | Cần hoàn tất | Kết quả kiểm tra được | Quyết định chính |
| --- | --- | --- | --- |
| M0 | Mã trước Settings | Đối chứng Release và dữ liệu thử cô lập | Q30 |
| M1 | M0 | Đọc, ghi, nâng cấp cấu hình và khởi động an toàn | Q02, Q31, Q32, Q33, Q34, Q40 |
| M2 | M1 | Một cửa sổ Settings, tìm kiếm, bàn phím, lưu trữ và lỗi nền | Q01, Q10, Q11, Q12, Q41, Q42, Q43, Q47, Q48 |
| M3 | M2 | Bút, cursor và vùng thử độc lập | Q05, Q06, Q07, Q16, Q17, Q18, Q21, Q22, Q23, Q24, Q25, Q36, Q46 |
| M4 | M2, tích hợp với M3 | Theme, giấy, màu xem và màu xuất | Q03, Q04, Q08, Q14, Q15, Q19, Q26, Q35, Q49 |
| M5 | M2, quy tắc giữa nét M3 | Tùy chỉnh bố cục và Focus, luôn có đường hoàn nguyên | Q09, Q20, Q27, Q44, Q45 |
| M6 | M1, M2, trạng thái tab M3 và cửa sổ M5 | Khởi động, phiên chính và nhiều cửa sổ | Q13, Q28, Q37, Q38 |
| M7 | M1–M6 | Nhập, xuất, hoàn tác và reset từng nhóm | Q29, Q39 |
| M8 | M0–M7 | Hồ sơ nghiệm thu đúng mã ứng viên trên cả hai hệ điều hành | Q50 |

Mỗi bước đánh số là một commit dự kiến, kèm kiểm thử cho hành vi trong bước đó. Khi sửa đường viết, bộ dựng hình hoặc tác vụ nền, đo lại ca liên quan của Q30 trước khi chuyển mốc. Giữ dự án dựng và chạy được sau mỗi commit. Chỉ hiện điều khiển đã có chức năng.

## M0 · Đo trước khi thay đổi

1. **Chốt đối chứng.** Dựng Release từ `b243162` trong thư mục riêng. Nếu mã ứng dụng đã thay đổi trước lúc bắt đầu, ghi thêm commit ngay trước M1 và đo lại. Lưu môi trường, kết quả CTest, `ink_qmllint`, khởi động, GPU, CPU, RAM, nét đầu sau nghỉ và tô sáng dài theo [quy trình](PERFORMANCE.md).
2. **Chuẩn bị bộ ca lặp lại.** Dùng hồ sơ nâng cấp và hồ sơ trắng, dữ liệu nháp, hai đích sao lưu, ảnh nền, mực, replay và tệp thiếu hoặc chỉ đọc theo [M0 kiểm chứng](VERIFICATION.md). Bổ sung phép đo chênh lệch RAM, CPU riêng lúc viết và dấu vết sự kiện nếu bộ đo hiện tại còn thiếu. Chạy cùng phép đo trên cả hai bản.

**Qua mốc khi** có thể lặp lại cùng chuỗi nét và so sánh dữ liệu trước/sau. Ghi lỗi có sẵn riêng. Chênh lệch hiệu năng chưa có đối chứng cùng máy phải để trống.

## M1 · Cấu hình có thể phục hồi

1. **Giá trị và giới hạn.** Thêm phần C++ đầu tiên dưới `app/src/settings/`, kiểm tra kiểu, mặc định, trường thiếu và giá trị ngoài biên trong `app/tests/settings/`. Đăng ký [thư viện](../../app/src/CMakeLists.txt), [kiểm thử](../../app/tests/CMakeLists.txt) và mở rộng [kiểm tra phụ thuộc](../../app/tests/dependencies.cmake) tới thư mục con. Thử một include bị cấm để chứng minh có quét.
2. **Lưu và nâng cấp.** Tách cấu hình cá nhân khỏi QSettings đang giữ dữ liệu máy. Đọc lại dưới khóa, ghép trường thay đổi, ghi thay thế an toàn, giữ bản hợp lệ. Thử hồ sơ cũ, phiên bản tương lai, hai lần nâng cấp, ngắt ghi và hết chỗ. Giữ nguyên dữ liệu cũ khi lỗi.
3. **Khởi động an toàn.** Chọn chế độ trong [main.cpp](../../app/src/main.cpp) trước khi nạp QML. Thử `--safe-mode` khi tệp hỏng và bảo đảm `--smoke-test` chỉ dùng hồ sơ thử. Nối lệnh phục hồi vào Settings ở M2, hoàn tất reset ở M7.

**Qua mốc khi** đọc được hồ sơ mới và cũ, không nhầm System với Light trên hồ sơ nhận diện được, không ghi đè cấu hình mới hơn và luôn có cách mở Folio để cứu cấu hình.

## M2 · Settings dùng được từ đầu đến cuối

1. **Một cửa sổ.** Đăng ký QML trong [app/CMakeLists.txt](../../app/CMakeLists.txt). Nối [DocumentBar](../../app/qml/DocumentBar.qml), [Explorer](../../app/qml/Explorer.qml) và phím tắt vào cùng hộp thoại. Chuyển nội dung [Storage & Recovery](../../app/qml/BackupDialog.qml) sang một trang, giữ xem lịch sử, phục hồi bản sao và sao lưu thủ công. Dùng tùy chọn Reduce motion cho ca lưu và mở lại đầu tiên.
2. **Điều hướng và nhập liệu.** Cuộn độc lập, nhớ danh mục, tìm theo từ khóa, lọc giá trị đã đổi, tự hiện mục nhận tiêu điểm. Dùng lại [ActionButton](../../app/qml/ActionButton.qml). Kiểm tra phím chữ trong ô tìm kiếm khi ghim sidebar, `Ctrl+B`, `Ctrl+K`, thứ tự `Esc`, trả tiêu điểm và chạm ra ngoài. Thêm từ khóa và ca kiểm thử cùng từng trang mới.
3. **Tách lỗi nền khỏi lỗi tài liệu.** Sửa [Workspace](../../app/src/workspace/jobs.cpp) để lưu đúng trường và gắn kết quả sao lưu với lượt và đích thực tế. Tái hiện A đang chạy rồi chuyển sang B. Tách thông báo nền khỏi hộp thoại lỗi ở [Main.qml](../../app/qml/Main.qml). Thử mất ổ ngoài, Retry và phục hồi bản hợp lệ. Giữ đường lưu cứu hộ của [WritingSheet](../../app/src/sheet/session/autosave.cpp).

**Qua mốc khi** ca đầu tiên ở đầu kế hoạch đạt ở 750 × 480, các thao tác lưu trữ cũ còn đầy đủ, lỗi sao lưu không ngắt nét và B không nhận kết quả xác minh của A.

## M3 · Bút, cursor và vùng thử

1. **Giữ một thiết lập cho mỗi nét.** Ghi ca hồi quy cho Q36 trước khi sửa [Canvas](../../app/src/canvas/input/gesture.cpp). [Bài kiểm thử hiện tại](../../app/tests/canvas/input_tests.cpp) `calligraphyRespectsWidthChangedAfterContact` cho phép đổi độ dày giữa nét. Thay kỳ vọng này bằng kiểm tra nét hiện tại giữ cỡ cũ và nét kế nhận cỡ mới. Vẫn kiểm tra lực thay đổi trong nét, mất thiết bị, mất focus và một bước Undo.
2. **Thiết lập công cụ.** Dùng cùng giới hạn ở [tools.cpp](../../app/src/canvas/tools/tools.cpp), [WritingTools.qml](../../app/qml/WritingTools.qml) và Settings. Kiểm tra màu nhanh, giá trị số, độ đậm, tẩy theo đường kính, Box/Lasso, tab mới và lệnh áp dụng mặc định. Giữ quan hệ hiện có giữa Pen, hình và chữ.
3. **Độ mượt và độ bám.** Truyền tham số cho [stroke.cpp](../../app/src/ink/stroke.cpp). So Natural với mẫu M0 trước khi thêm Responsive, Smooth và Custom theo Q22. Đo lại độ trễ, chấm đơn, nét ngắn và đường cong với cả ba bút.
4. **Lực nhấn và độ thuôn.** Áp dụng Q23 khi tạo nét. Lưu hình học cuối cùng. So nét cũ khi mở lại, tẩy, Undo và xuất. Đo ở hai đầu khoảng điều chỉnh trước khi mở rộng giới hạn cho người dùng.
5. **Cursor theo thiết bị.** Phân biệt chuột, rê bút, chạm, nhấc và đầu tẩy. Tái dùng ảnh cursor Qt. Thử zoom, DPI, độ tương phản trên ảnh và vị trí tâm. Xác nhận cỡ hiển thị không làm lệch vùng tẩy.
6. **Vùng thử.** Chỉ nạp Canvas thử khi cần, nối cùng tham số và bộ dựng. Kiểm tra viết, tẩy, Clear và đóng mở mười lần. Đối chiếu số lần lưu, Undo, Replay của tài liệu và RAM sau đóng.

**Qua mốc khi** Natural bảo toàn nét và độ trễ theo Q30, các preset mới đã đo, ba bút nhớ thiết lập độc lập và thử bút không tạo dữ liệu trong ghi chú.

## M4 · Theme, giấy và đầu ra

1. **Màu khung.** Tách bảng màu đang cố định trong Main.qml. Dùng chung cho thanh công cụ, sidebar, tab, menu, hộp thoại và trạng thái lỗi. Thêm năm theme, màu nhấn, High contrast và kiểm tra tương phản. Thay màu khi đổi theme mà vẫn giữ nguyên vị trí trang, nét và lịch sử.
2. **Theme cá nhân.** Tạo, nhân bản, đổi tên, chỉnh HEX, xem trước, khôi phục, xóa và trao đổi JSON. Kiểm tra tên trùng, tệp lỗi và bảo vệ theme gốc. Tái sử dụng bộ kiểm tra khi nhập cấu hình tổng ở M7.
3. **Giấy mặc định và kế thừa.** Kiểm tra mọi nơi tạo giấy trong [sheet](../../app/src/sheet/) và [workspace](../../app/src/workspace/). Truyền cấu hình lúc tạo. Giữ quy tắc đọc trang cũ của [paper.cpp](../../app/src/page/paper/paper.cpp). Thử thêm, nhân bản, chuyển trang, thay trang cuối, nền khóa và ảnh nhúng. Đối chiếu danh sách trường được giữ trong [bản chia sẻ sạch](../../app/src/sharing/output/batch.cpp).
4. **Adaptive Paper.** Thống nhất màu xem giữa [scene.cpp](../../app/src/canvas/render/scene.cpp), [stroke_node.cpp](../../app/src/canvas/render/stroke_node.cpp), [preview.cpp](../../app/src/sheet/pages/preview.cpp), vùng thử và [Replay](../../app/src/playback/replay.cpp). Kiểm tra chuyển theme khi tác vụ dựng ảnh cũ chưa trả kết quả. So từng đầu ra Q49 với bản màu gốc.

**Qua mốc khi** bản sao chỉnh sửa mở trên máy khác còn đúng mực và giấy, ảnh nhập không đổi màu, xuất đúng xem trước. Chỉ cho ghi kiểu khoảng cách mới sau khi chứng minh cách đọc tương thích hoặc mở bảo vệ.

## M5 · Bố cục và Focus

1. **Không gian và cỡ điều khiển.** Phối hợp [Main](../../app/qml/Main.qml), [PageView](../../app/qml/PageView.qml) và [PageControls](../../app/qml/PageControls.qml). Tách tỷ lệ giao diện khỏi zoom giấy. Thử lề trái và phải, chữ lớn, đổi màn hình, nhiều tab, sidebar ghim và cảnh báo lưu. Thêm Keep changes, Revert, gia hạn và tự hoàn nguyên trước khi cho lưu bố cục có nguy cơ tràn.
2. **Sắp xếp thanh công cụ.** Dùng lại các lệnh hiện có cho Standard, Minimal và menu mở rộng. Tách nhóm do người dùng ẩn khỏi nhóm tự thu gọn. Điều chỉnh vùng chạm của [nút màu nhanh](../../app/qml/InkColorButton.qml) từ 32 × 36 px lên ít nhất 36 × 36 px ở mật độ thường. Cập nhật [kiểm thử hình học](../../app/tests/qml/ui_tests.cpp) theo cả hai mức Q43. Thử trước và sau ngưỡng hiện ba màu nhanh. Giữ vị trí bút và tẩy khi thay công cụ cùng bố cục.
3. **Focus.** Thêm điểm gọi ngoài giấy và thanh tạm. Thử đủ ba vị trí, hẹn giờ, `F11`, `Esc`, di chuột qua, kéo nét qua và chuyển chế độ khi bút đang chạm. Không phát sinh nét hoặc Undo ngoài ý muốn.

**Qua mốc khi** ở kích thước nhỏ nhất vẫn có thể viết, mở Settings và hoàn nguyên bằng bút hoặc bàn phím. Chuyển DPI và chế độ không làm nhảy nét hay mất mức zoom đã chọn.

## M6 · Phiên và nhiều cửa sổ

1. **Chọn phiên khởi động.** Tách yêu cầu mở trực tiếp, cửa sổ chính và cửa sổ phụ tại [main.cpp](../../app/src/main.cpp). Đối chiếu các nơi ghi `lastDocument` trong [documents.cpp](../../app/src/sheet/session/documents.cpp) và [autosave.cpp](../../app/src/sheet/session/autosave.cpp). Thử đóng cửa sổ phụ sau cùng và tự lưu nháp ở hai cửa sổ.
2. **Phục hồi theo nhu cầu.** Khôi phục thứ tự và tab hiện hành, dùng định danh trang trước tọa độ cũ. Chỉ mở tài liệu nền khi chọn. Thử tệp bị khóa, tệp mất, tài liệu gây lỗi lặp, nháp cần cứu và tệp trắng. Tránh gọi đường ghi Recent khi chỉ lập lại danh sách tab nền.
3. **Đồng bộ cấu hình.** Dùng cơ chế ghép trường M1 và xử lý thay đổi từ cửa sổ khác tại điểm an toàn theo Q36–Q37. Thử hai tiến trình sửa cùng trường, khác trường và sửa trong khi một bên đang viết. Kiểm tra tab, Focus và zoom riêng từng cửa sổ.

**Qua mốc khi** mười tab khôi phục đúng thứ tự mà không nạp hết nội dung ngay, tệp được yêu cầu luôn mở trước, một tab lỗi không cản mở ứng dụng và danh sách nguồn sao lưu không đổi ngoài ý muốn.

## M7 · Chuyển cấu hình và hoàn nguyên

1. **Xuất và xem trước nhập.** Lập danh sách cho phép theo Q29. Kiểm tra phiên bản, kiểu, giới hạn, dữ liệu màu, hiệu chỉnh thiết bị và liên kết theme trước khi hiển thị lựa chọn. Dò đường dẫn và nội dung đánh dấu của M0 trong tệp xuất. Thử nhập sang máy khác.
2. **Áp dụng theo nhóm.** Kiểm tra ba cách xử lý trùng, mặc định tạo bản sao theme. Mô phỏng hết đĩa và ngắt tiến trình giữa lúc ghi theme và công bố cấu hình. Sau mở lại chỉ chấp nhận bộ cũ đầy đủ hoặc bộ mới đầy đủ. Thử hoàn tác lần nhập gần nhất sau khi đã sửa một trường khác.
3. **Reset và phục hồi.** Hoàn thiện khôi phục từng nhóm, toàn bộ cá nhân hóa, bản tốt gần nhất và lối phục hồi từ Safe Mode. So với hồ sơ M0 để chứng minh nháp, lịch sử, cấu hình lưu trữ, phiên và tệp bên ngoài không bị xóa.

**Qua mốc khi** nhập lỗi không để lại một cấu hình dùng dở, hoàn tác đúng phạm vi và mọi lối reset bảo toàn dữ liệu người dùng.

## M8 · Nghiệm thu tích hợp

1. **Tự động.** Dựng sạch, chạy CTest, kiểm tra phụ thuộc, QML và khởi động bản đã cài. Dùng [workflow hiện có](../../.github/workflows/desktop.yml) cho Linux x86-64 và Windows x64. So cùng tệp mẫu và cấu hình đã lọc trên cả hai hệ điều hành.
2. **Đồ họa và thiết bị.** Trên đúng mã ứng viên, thu bằng chứng cho từng ca còn lại trong [ma trận](VERIFICATION.md). Chạy đo Q30 trên cùng máy với đối chứng từng nền tảng. Tách lỗi có sẵn, hồi quy mới, ca chưa đo và kiểm thử thiết bị thật.
3. **Tài liệu bàn giao.** Đồng bộ [hướng dẫn sử dụng](../NATIVE.md), [kiến trúc ứng dụng](../ARCHITECTURE.md), [quy ước giao diện](../../DESIGN.md) và [định dạng](../FORMAT.md) nếu hành vi tương ứng đã thay đổi. Ghi commit, điều kiện chạy, kết quả và khiếm khuyết còn mở vào hai hồ sơ đo và nghiệm thu.

**Qua mốc khi** cả tám nhóm Q50 có bằng chứng đạt. Nếu một ngưỡng trượt, tái hiện trên cùng dữ liệu và so với commit trước mốc liên quan. Cô lập hoặc hoàn nguyên thay đổi gây lỗi, giữ nguyên hồ sơ và tệp người dùng. Kiểm tra lại cả ca lỗi lẫn đường viết chuẩn. Kế hoạch kết thúc ở hồ sơ nghiệm thu, chưa bao gồm phát hành.

## Cách chia việc

Sau M2 có thể làm song song phần bút M3, màu khung và giấy M4, bố cục M5. Chốt quy tắc trì hoãn giữa nét ở M3 trước khi ghép phần thích ứng màu và Focus. Giao một đầu mối tích hợp các thay đổi chung ở Main.qml, PageView.qml và danh sách tệp CMake. Chạy lại ca chạm đầu và kiểm tra vị trí bút sau mỗi lần ghép. M7 dùng các nhóm đã hoàn chỉnh để kiểm tra nhập và hoàn tác toàn bộ.
