# Folio · Kế hoạch triển khai tài liệu độc lập

**Trạng thái** — Đã tích hợp M0–M7 trên nhánh phát triển sau [v0.1.3](https://github.com/DamPhuQuy/Folio/releases/tag/v0.1.3). M8 còn các bước nghiệm thu phần cứng và kiểm thử trên hệ điều hành khác. [Báo cáo kiểm chứng](VERIFICATION.md) ghi kết quả và các giới hạn đã biết. [Đặc tả](SPEC.md) ghi 45 quyết định đã chốt.

**Kết quả đầu tiên cần chứng minh** — Viết hai trang, sửa một nét trên trang 2, lưu, ngắt tiến trình ở các thời điểm khác nhau rồi mở lại bằng một bản Folio khác. Trang 1 phải còn nguyên. Trang 2 phải ở trạng thái hoàn chỉnh trước hoặc sau giao dịch. Sau khi đóng bình thường, chép riêng tệp sang thư mục trống vẫn sửa được.

## Thứ tự và phụ thuộc

| Mốc | Cần có | Kết quả bàn giao | Quyết định nghiệm thu chính |
| --- | --- | --- | --- |
| M0 | v0.1.3 | Bộ dữ liệu đối chứng, phép đo và thử nghiệm rủi ro | Q45 |
| M1 | M0 | Đọc và ghi một tệp độc lập, cập nhật từng phần | Q01, Q06, Q16, Q17 |
| M2 | M1 | Viết, lưu, nháp, phục hồi sự cố và xung đột | Q03, Q10, Q11, Q19, Q20, Q21, Q37 |
| M3 | M1, M2 | Chuyển đổi thư viện, cứu tệp và xử lý tên | Q07, Q36, Q42 |
| M4 | M2 | Lịch sử cục bộ, sao lưu và khôi phục | Q23, Q24, Q40, Q41 |
| M5 | M2, quy tắc tên M3 | Mở từ hệ điều hành và quản lý thư mục | Q02, Q08, Q09, Q26, Q27, Q28, Q29, Q38 |
| M6 | M2, M5 | Tab độc lập, cuộn nhiều trang, Undo và chuyển trang | Q18, Q22, Q30, Q31, Q32, Q33, Q39, Q44 |
| M7 | M1, M2 cho bộ xuất. M5, M6 cho giao diện | Xuất theo phạm vi, chia sẻ sạch, hủy và thử lại | Q04, Q05, Q12, Q13, Q14, Q15, Q25, Q34, Q35, Q43 |
| M8 | M0–M7 | Kiểm chứng tích hợp, gói thử và báo cáo đạt/chưa đạt | Q45 và hồi quy toàn bộ |

Sau M2 có thể làm song song chuyển đổi, lịch sử và bộ xuất. Chốt quy tắc đặt tên sớm trong M3 để dùng chung cho M5 và M7. Đo lại đường viết sau mỗi mốc liên quan đến ghi nền, dựng trang hoặc tài nguyên. Mỗi bước đánh số dưới đây là một thay đổi có thể kiểm tra riêng, kèm kiểm thử tương ứng.

## Phân chia trách nhiệm

Giữ hướng phụ thuộc của [kiến trúc hiện hành](../ARCHITECTURE.md) và [một mô hình nét viết](../adr/0002-single-ink-engine.md). Tách dần theo chức năng, tránh viết lại bộ nhận bút.

| Phần mã | Trách nhiệm và thay đổi |
| --- | --- |
| [ink](../../app/src/ink/), [page](../../app/src/page/) | Hình học, dữ liệu trang, chỉnh sửa và lịch sử. Giữ codec PNG để đọc dữ liệu cũ. Tách dữ liệu đối tượng khỏi ảnh dựng khi ghi định dạng mới. |
| [document](../../app/src/document/) | Định danh tài liệu và trang, thứ tự trang, đọc theo nhu cầu, giao dịch, ảnh chụp nhất quán, phiên bản lược đồ. Giới hạn mã SQLite ở đây. |
| [library](../../app/src/library/), [sharing](../../app/src/sharing/) | Giữ bộ đọc thư viện và `.wcanvas` ở biên chuyển đổi. Bộ xuất đọc dữ liệu tại phiên bản đã chọn. Mã lưu trữ không gọi giao diện hoặc bộ xuất. |
| [sheet](../../app/src/sheet/), [main.cpp](../../app/src/main.cpp) | Điều phối phiên tài liệu, các lệnh lưu và tác vụ nền. Tách quản lý tệp, lịch sử và sao lưu khỏi lớp `WritingSheet` khi đưa từng chức năng vào. |
| [canvas](../../app/src/canvas/), [QML](../../app/qml/) | Canvas nhận bút và dựng trang. QML hiển thị cây thư mục, tab, ảnh thu nhỏ và trạng thái tác vụ. Luồng nhập liệu không thực hiện truy vấn, quét thư mục hay nén ảnh. |

Khi thêm mô-đun, cập nhật [CMake](../../app/src/CMakeLists.txt) và [kiểm tra phụ thuộc](../../app/tests/dependencies.cmake) trong cùng thay đổi. Mỗi tệp mới đảm nhiệm một việc cụ thể. Chỉ tạo thành phần dùng chung khi đã có bên sử dụng thực tế.

## M0 · Đối chứng trước khi đổi cách lưu

1. **Ghi số liệu gốc.** Dựng Release từ tag `v0.1.3`. Chạy CTest, kiểm thử GPU và hai chế độ benchmark theo [hướng dẫn](../NATIVE.md#verify-the-build). Ghi máy, SSD, RAM, CPU, GPU và trình điều khiển, Qt, trình biên dịch, hệ cửa sổ, tần số quét, tỉ lệ hiển thị và kích thước cửa sổ. Tách các lượt khởi động nguội và nóng.
2. **Tạo dữ liệu thử có thể tái lập.** Dùng dữ liệu tổng hợp trong thư mục tạm. Có tài liệu hai trang, tài liệu 1.000 trang có mực ở đầu, giữa, cuối, 10 tài liệu mở đồng thời, trang dày 1.000 nét, A0, ảnh lớn, chữ Việt, nét đổi áp lực, tô sáng chồng, trang trắng, nền khóa và trang cũ chứa [khối `sINK`](../FORMAT.md#legacy-page-metadata). Ghi phân bố kích thước và số đối tượng để các lần chạy so sánh được.
3. **Chuẩn bị tình huống lỗi.** Lưu bản mẫu chỉ đọc của ba nguồn ở M3 cùng danh sách tệp, mã kiểm tra và kết quả mong đợi. Thêm điểm dừng có kiểm soát trong bản kiểm thử để ngắt tiến trình giữa các bước ghi. Đánh dấu riêng hai nhóm dữ liệu để thử M7. Nhóm A gồm trang đã xóa, ảnh dư, nội dung cũ và dữ liệu ẩn trong `sINK`. Nhóm B gồm chữ và ảnh hiện hành bị một lớp khác che kín.

**Qua mốc khi** có thể chạy lại đối chứng và phát hiện thay đổi nội dung, thứ tự trang hoặc dữ liệu nguồn. Chỉ tiêu chưa có ở v0.1.3 ghi là chưa hỗ trợ. Không dùng số liệu lịch sử của phiên bản khác thay cho lượt đo đối chứng.

## M1 · Đọc và ghi một tài liệu

1. **Đưa SQLite vào gói thử.** Thử liên kết SQLite trực tiếp cho mô-đun tài liệu. Kiểm tra [CMake ứng dụng](../../app/CMakeLists.txt), [Docker Linux](../../packaging/linux/Dockerfile), [gói Windows](../../packaging/windows.sh) và [CI](../../.github/workflows/desktop.yml). Chạy thử tạo, ghi, đóng và mở lại tệp tạm từ từng gói, gồm cả khi không có SDK trong đường dẫn.
2. **Định nghĩa định dạng đầu tiên.** Tách định danh trang ổn định khỏi số thứ tự hiển thị. Lưu phiên bản định dạng, thông tin tài liệu, thứ tự và giấy từng trang, đối tượng theo lớp, tài nguyên ảnh và ảnh thu nhỏ có thể bỏ. Giữ nguyên khối `sINK` nếu có trong trang cũ, không giải mã nội dung bên trong. Kiểm tra loại tệp, phiên bản, kích thước, tham chiếu và dữ liệu trước khi cấp phát. Phiên bản chưa hỗ trợ không được ghi đè.
3. **Ghi phần thay đổi.** Dùng giao dịch cho nội dung, tài nguyên liên quan và thứ tự trang. Tái sử dụng mô hình [Page](../../app/src/page/page.h) và [Stroke](../../app/src/ink/stroke.h). Mẫu cũ có vị trí và bán kính. Bảo toàn độ rộng thực, tránh suy ngược áp lực khi nguồn không có. Với nét mới, ghi áp lực khi thiết bị cung cấp. Kiểm tra bằng dữ liệu và ảnh dựng.
4. **Chứng minh tính độc lập.** Thử chế độ nhật ký hoàn tác của SQLite, đo thời gian ghi và số lần chặn khi đọc đồng thời. [Nhật ký tạm](https://www.sqlite.org/tempfiles.html) có thể cần cho phục hồi sau sự cố. Mở lại qua SQLite trước khi dọn tệp phụ. Với tệp đang mở, dùng [bản chụp nhất quán](https://www.sqlite.org/backup.html) cho bản sao đầy đủ. Đo riêng chi phí với tài liệu lớn.

**Qua mốc khi** bài thử hai trang ở đầu kế hoạch đạt, sửa một nét không mã hóa lại toàn bộ PNG hoặc các trang khác, thứ tự trang đổi không làm đổi định danh, bỏ ảnh thu nhỏ vẫn mở và dựng lại được. Đóng gói thử trên cả hai hệ điều hành trước khi phụ thuộc vào định dạng này.

## M2 · Lưu an toàn và xử lý gián đoạn

1. **Tách phiên khỏi trang đang vẽ.** Chuyển dần liên kết `book / row / number` trong [WritingSheet](../../app/src/sheet/writingsheet.h) sang tài liệu, ID trang và phiên bản thay đổi. Một phiên ghi cho mỗi tệp. Phân biệt đường dẫn khác trỏ đến cùng tệp với hai bản sao độc lập có cùng ID bên trong.
2. **Làm nháp và Save As.** Tạo bản phục hồi cho nháp có nét đầu tiên. Ghi tệp mới vào đích an toàn, kiểm tra có thể mở lại rồi mới đổi tệp đang chỉnh sửa và giải phóng bản nháp đã lưu. Thử hủy, hết dung lượng và đóng khi còn tác vụ.
3. **Điều phối [tự lưu](../../app/src/sheet/session/autosave.cpp).** Xếp ghi tuần tự theo tài liệu. Gắn ID tài liệu, ID trang và phiên bản sửa vào dữ liệu gửi cho tác vụ nền. Khi lần ghi cũ hoàn tất, chỉ xác nhận phần đã ghi. Giữ thay đổi mới hơn. Đo riêng lần ghi đầu, 700 ms nghỉ và khoảng 5 giây viết liền. Đảm bảo đổi trang không bỏ sót dữ liệu hoặc chuyển nét sang trang mới.
4. **Xử lý xung đột và phục hồi.** Kiểm tra lại tệp đích trước khi ghi, kể cả khi không nhận được thông báo từ hệ điều hành. Khi tệp bị thay thế, không tự tạo lại đường dẫn cũ. Mở phiên thứ hai chỉ đọc. Giữ cả hai bản khi xung đột và cho phép cứu sang vị trí khác.

**Qua mốc khi** có thể ngắt tiến trình trước, trong và sau giao dịch, phục hồi nháp sau khi khởi động lại, rút ổ đĩa và thử ghi lại. Nếu cả hai nơi đều hết chỗ, ứng dụng phải chỉ rõ chưa lưu, giữ dữ liệu trong RAM và cho chọn đích khác. Một tác vụ cũ không thể làm mất cảnh báo chưa lưu.

## M3 · Chuyển đổi và cứu dữ liệu

1. **Chuẩn hóa tên hiển thị thành tên tệp.** Thử dấu tiếng Việt, dấu phân cách, tên dành riêng, hoa thường, tên dài và trùng sau chuẩn hóa. Ghi bảng đường dẫn nguồn → đích. Đặt số khi trùng. Khi người dùng đặt tên mới không hợp lệ, giải thích nguyên nhân trước khi ghi.
2. **Đọc ba nguồn qua mã sẵn có.** Dùng [định dạng cũ](../FORMAT.md) và [quy tắc tạo bản sao](../adr/0004-copy-library-on-import.md).

   | Nguồn | Trường hợp phải kiểm tra |
   | --- | --- |
   | `native.json` và `Scribble/` | Đọc theo mảng `pages`. Trang trắng có thể thiếu PNG. Nếu có PNG, ưu tiên nội dung thật. Tránh đưa PNG của trang đã gỡ trở lại tài liệu. |
   | `index.json` và `Scribble/` | Dùng `index.json.bak` khi chỉ mục chính thiếu hoặc không đọc được. Bảo toàn ghi chú, thư mục và siêu dữ liệu tương thích. |
   | `.wcanvas` | Kiểm tra manifest v0/v1, thứ tự, ảnh, nền và siêu dữ liệu trang cũ. Giữ giới hạn kiểm tra đầu vào của bộ nhập, gồm mức 1 GiB cho gói trao đổi. Không suy ra trần dung lượng của `.folio` từ mức này. |

3. **Đối chiếu trước khi hoàn tất.** Đọc lại từng bản mới, so số trang, thứ tự, giấy, đối tượng, độ rộng và hình hiển thị. So từng byte của siêu dữ liệu trang, kể cả `sINK` nếu có. Giữ ảnh đọc được làm nền khóa khi không giải mã được mực. Nếu mất cả ảnh lẫn dữ liệu chỉnh sửa, đánh dấu vị trí lỗi. Lưu bản cứu riêng và báo nguyên nhân.

4. **Cứu tài liệu mới.** Kiểm tra riêng tệp `.folio` hỏng và tệp có phiên bản mới hơn trình đọc. Chỉ cứu những phần có thể xác định và kiểm tra an toàn. Nếu không đọc được cấu trúc, báo rõ lý do và giữ nguyên tệp.

**Qua mốc khi** cả ghi chú cũ và tệp `.folio` 100 trang bị lỗi cục bộ ở trang 52 vẫn cho cứu 99 trang còn lại nếu chúng đọc được. Không đổi số trang phía sau. Nguồn giữ nguyên mã kiểm tra sau thành công, hủy và lỗi. Không tự chuyển đổi khi người dùng chỉ mở ứng dụng.

## M4 · Lịch sử và sao lưu

1. **Tách ba loại dữ liệu.** Undo phục vụ phiên đang mở. Lịch sử phiên bản nằm trong vùng dữ liệu cục bộ của Folio. Sao lưu đi tới đích do người dùng bật và chọn. Hiển thị vị trí, dung lượng, trạng thái và mốc thành công gần nhất. Thử khôi phục ra một bản khác trước khi thay thế dữ liệu đang dùng.
2. **Dọn lịch sử bằng đồng hồ giả lập.** Kiểm tra mốc 15 phút có thay đổi, ranh giới ngày 7 và 30, hạn mức 2 GiB và cấu hình khác mặc định. Loại nháp có nội dung và bản phục hồi chưa xử lý khỏi danh sách được phép dọn ngay từ đầu.
3. **Tạo mốc sao lưu có thể phục hồi độc lập.** Đề xuất lưu danh sách đường dẫn và phiên bản của từng tệp, tái sử dụng dữ liệu bất biến của tệp chưa đổi. Xác minh mốc mới trước khi dọn mốc cũ. Chỉ dọn phần không còn mốc nào cần. Loại cây đích khỏi lượt quét nguồn để tránh sao lưu lặp.

**Qua mốc khi** có thể phục hồi một tài liệu và toàn bộ cây từ từng loại mốc ngày, tuần, tháng sau khi dọn các mốc khác. Kiểm tra cả tệp không đổi, tệp đổi tên, trang có `sINK`, lịch sử đi kèm bản đầy đủ và trường hợp rút USB giữa chừng. Mốc cũ vẫn dùng được nếu lần mới thất bại.

## M5 · Tệp thật và thanh bên

1. **Mở đúng đích.** Cập nhật [điểm khởi động](../../app/src/main.cpp) để nhận đường dẫn và sự kiện mở tệp, ưu tiên tệp được yêu cầu rồi mới đến phiên trước hoặc nháp trắng. Thử mở từ trình quản lý tệp qua [desktop entry Linux](../../packaging/linux/folio.desktop) và Open With trên Windows. Giữ quyền chọn ứng dụng mặc định của người dùng.
2. **Quản lý cây trên đĩa.** Liệt kê theo nhu cầu, đồng bộ thay đổi từ bên ngoài, nhận diện tệp di chuyển và đường dẫn trùng. Kiểm tra lại trước khi đổi tên, sao chép, di chuyển hoặc xóa. Tránh đi vòng qua liên kết thư mục. Thử tên tiếng Việt, ổ đĩa mất kết nối, đích trùng, thư mục có tệp ngoài Folio, thùng rác hỏng và bỏ ghim.
3. **Thay bộ chọn ghi chú trong [LibraryBar](../../app/qml/LibraryBar.qml).** Nối cây, danh sách ghim, nháp, yêu thích, gần đây và tìm nhanh với thao tác thật. Kiểm tra tạo tài liệu trong thư mục khác với tạo nháp toàn ứng dụng. Khi đóng lớp phủ bằng Esc, trả tiêu điểm về chỗ viết và giữ công cụ đang dùng.

**Qua mốc khi** mở lại cùng tệp sử dụng lại phiên đang mở, tệp khác vẫn ghi được. Kiểm tra ghim ở hai ổ khác nhau, đổi tên và xóa bên ngoài, tìm theo đường dẫn và nhấp đúp tệp sau khi chọn Folio làm ứng dụng mở. Kiểm tra ở 750 × 480 và 1180 × 800, tỉ lệ 100% và 125%.

## M6 · Phiên viết, tab và nhiều trang

1. **Tách lịch sử khỏi vòng đời canvas.** [Canvas](../../app/src/canvas/canvas.cpp) hiện đặt lại lịch sử khi nạp trang. Lưu thao tác theo tài liệu và ID trang, kể cả sửa thứ tự và xóa trang. Theo dõi tổng bộ nhớ Undo/Redo trên mọi tab. Thử đổi trang, hoàn tác rồi làm lại sau khi giải phóng ảnh.
2. **Gắn tab với phiên.** Giữ vị trí xem, zoom, công cụ và màu theo tài liệu. Trạng thái đọc trên máy không làm phát sinh sửa đổi nội dung. Mở cùng tệp đưa về đúng tab. Thử mở lại tab vừa đóng, đóng tab đang ghi, trùng tên khác đường dẫn và hai bản sao có cùng ID nội bộ.
3. **Dựng vùng trang đang thấy.** Tách vị trí trang khỏi [PageView](../../app/qml/PageView.qml) đơn hiện nay. Giữ đúng tọa độ bút qua khoảng cách giữa hai tờ, khi zoom và khi đổi chế độ cuộn. Khi cuộn qua biên trang, xếp ghi phần hoàn tất ở nền, giữ dữ liệu đến khi ghi xong. Lệnh chuyển trang chủ động hoàn tất lưu theo Q19. Tính chung bộ đệm trang và ảnh thu nhỏ giữa các tab.
4. **Quản lý trang tại [PageControls](../../app/qml/PageControls.qml).** Di chuyển trong cùng tài liệu bằng thứ tự ID. Khi chuyển giữa hai tệp, kiểm tra đích có đủ trang, giấy, tài nguyên và siêu dữ liệu từng trang trước khi gỡ nguồn. Thử lỗi ngay sau khi ghi đích, khi nguồn đổi trong lúc chuyển và khi Undo có nguy cơ xóa thay đổi mới ở đích.

**Qua mốc khi** 10 tài liệu giữ trạng thái độc lập, đổi tab không làm nét nhảy vị trí, lật qua trang rồi Undo đúng trang. Với đề xuất giữ quy tắc cũ là mỗi tài liệu có ít nhất một trang, chuyển hết trang sẽ để lại một trang trắng ở nguồn. Kiểm chứng cả việc Undo thao tác này.

## M7 · Xuất và chia sẻ

1. **Cố định nội dung.** Lấy danh sách tệp, thứ tự, ID trang và phiên bản tại thời điểm xác nhận, kể cả nét hoàn tất chưa tự lưu. Thử giữ bản chụp đọc nhất quán hoặc tạo bản tạm trên đĩa cho tài liệu lớn. Không dùng đường dẫn sống để đọc từng trang sau khi người dùng đã sửa. Nếu không thể bảo đảm đúng phiên bản, báo lỗi mục đó. Đo chi phí tạo bản chụp và tác động lên tự lưu.
2. **Tạo bản chỉnh sửa sạch.** Dựng tệp mới chỉ từ đối tượng hiện hành và tài nguyên được tham chiếu. Loại dữ liệu ẩn từ PNG cũ như `sINK`, `wcOl`, `wcRs`. Tránh sao chép cả cơ sở dữ liệu rồi xóa hàng vì bản sao có thể còn dữ liệu cũ. Kiểm tra cả tài nguyên nhúng để loại nhóm A của M0. Giữ khả năng chỉnh sửa nhóm B và cảnh báo rằng người nhận có thể di chuyển lớp che.
3. **Vẽ PDF từ mô hình.** [Bộ xuất PDF](../../app/src/sharing/output/pdf.cpp) hiện dùng ảnh toàn trang. Dùng hình học nét và dữ liệu chữ gốc thay cho [ảnh dựng chữ](../../app/src/page/objects/objects.cpp). Kiểm tra khổ giấy, hướng, trang trắng, chữ Việt chọn được, ảnh, nét tô sáng tự giao nhau. Kiểm tra trích xuất chữ và ảnh nằm dưới lớp che. Nếu không thể loại phần bị che an toàn bằng vector, chỉ kết xuất vùng liên quan thành ảnh.
4. **Điều phối hàng đợi.** Tách trạng thái xuất khỏi `busy` đang khóa bút và trì hoãn lưu trong [sheet](../../app/src/sheet/output/output.cpp), [cửa sổ](../../app/qml/Main.qml) và [tự lưu](../../app/src/sheet/session/autosave.cpp). Dùng tệp tạm cùng đích, kiểm tra lại trùng tên trước khi hoàn tất. Giữ bản cũ nếu Replace lỗi. Khi hủy, dọn phần đang làm và cho xem các mục đã hoàn tất.
5. **Nối hộp thoại và menu.** Dùng chung quy tắc chọn trang, cây đầu ra, tên và tùy chọn giấy cho bản xem trước và tệp thực. Hiện phạm vi cuối, thứ tự gộp, đích và số mục trước khi xác nhận. Giữ thao tác sao chép trang vào clipboard.

**Qua mốc khi** sửa trang cuối trong lúc xuất trang đầu không làm đổi bản xuất. Thử xuất nháp, dải không liên tiếp, nhiều thư mục trùng tên, một tệp lỗi, hết chỗ, hủy và thử lại. PDF gộp lỗi không được thay thế PDF cũ. Kiểm tra bằng trình đọc PDF thật, gồm so ảnh và trích xuất văn bản. [Qt PDF trong bộ thử](../../app/tests/CMakeLists.txt) hiện là tùy chọn.

## M8 · Nghiệm thu và quay lui

### Cách đo

- **Đo đến lúc viết được.** Tính từ lúc khởi chạy, lệnh mở tệp hoặc lệnh chuyển tab đến khung hình đúng trang đã có thể nhận bút. Dùng mốc 1 giây cho khởi động và mở tài liệu 1.000 trang trên SSD, 100 ms cho tab đã nạp. Ghi nhiều lượt, trung vị và cực đại, tách nguội/nóng. Ghi rõ lượt vượt ngưỡng.
- **Đo đường bút.** Mở rộng [benchmark](../../app/benchmarks/ink_benchmark.cpp) với khoảng nghỉ 5 giây, hoán đổi thứ tự 1, 2, 5 giây và ghi riêng từng lần đặt bút đầu. Kiểm tra Calligraphy, Pen và Highlighter ở 60 Hz với bút mô phỏng 200 Hz, lần lượt không có tác vụ phụ, đang xuất, đang sao lưu, rồi chạy cả hai. Giữ tự lưu. Kiểm tra từng lần chạm đầu và P99 ≤ 33,3 ms, khoảng ngắt lớn nhất ≤ 50 ms.
- **Đo tài nguyên.** Ghi số trang đã giải mã, số trang đang giữ, byte của từng bộ đệm, dung lượng Undo/Redo, CPU toàn tiến trình và RAM đỉnh. Mở 10 tài liệu, cuộn nhanh, đổi tab nhiều lần rồi đóng. Kiểm tra hai ngân sách 256 MiB độc lập và dấu hiệu tài nguyên không được giải phóng. Không loại bỏ dữ liệu chưa ghi để đạt mục tiêu.
- **Ghi bằng chứng.** Lưu phiên bản mã, cấu hình, tập dữ liệu, lệnh, log thô và bảng so sánh với M0. Đánh dấu từng mục đạt, không đạt hoặc chưa đo. Đo khi dùng GPU trong phiên hiển thị thật, tách riêng Wayland ảo và offscreen. Thử bút thật theo [mốc phần cứng](../adr/0001-native-desktop-migration.md) để đánh giá độ trễ nhìn thấy.

### Các bước kiểm tra

Từ thư mục gốc, dùng một thư mục build riêng cho mỗi phiên bản. Các lệnh sau minh họa lượt Linux. Chạy hai nhóm kiểm tra GPU và benchmark trong phiên đồ họa.

```sh
cmake -S app -B out/documents -DCMAKE_BUILD_TYPE=Release
cmake --build out/documents --parallel 4
cmake --build out/documents --target ink_qmllint
ctest --test-dir out/documents --output-on-failure --no-tests=error
./out/documents/ink-tests
./out/documents/ui-tests
./out/documents/ink-benchmark
./out/documents/ink-benchmark --resume-ui
```

CTest hiện dùng kết xuất phần mềm. Chạy bổ sung các phép thử GPU bên trên và kiểm thử lỗi M0–M7. Khi chuyển đổi giao diện, giữ kiểm tra thao tác với bút, chuột, bàn phím và kích thước cửa sổ trong [bộ thử giao diện](../../app/tests/qml/ui_tests.cpp).

| Phạm vi | Bằng chứng trước khi phát hành |
| --- | --- |
| Tương thích | Cùng tệp đi qua Linux x86-64 và Windows x64. Mỗi bước mở, sửa, lưu rồi đối chiếu thứ tự, nét, ảnh và siêu dữ liệu trang ở máy tiếp theo. |
| Khả năng phục hồi | Báo cáo ngắt ghi, lỗi ổ đĩa, hai phiên ghi, chuyển trang dở, phục hồi nháp, phục hồi backup sau khi dọn, chuyển đổi không đổi nguồn và tệp hỏng. |
| Quyền riêng tư | Bản chỉnh sửa sạch loại nhóm A và vẫn sửa được nhóm B. Không thể trích xuất nhóm A hoặc B từ PDF, ảnh xuất và clipboard. |
| Phân phối | Chạy [workflow desktop](../../.github/workflows/desktop.yml) trên bản thử. Mở, ghi, đọc và chạy thử từ chính AppImage và ZIP đã giải nén. Kiểm tra liên kết mở tệp ở mỗi hệ điều hành. |

### Chuyển sang định dạng mới

1. Trong quá trình phát triển, giữ trình đọc dữ liệu cũ và đối chiếu trên bản sao. Chỉ chuyển luồng ghi mặc định sau khi kiểm chứng lưu, phục hồi và chuyển đổi. Cập nhật [hướng dẫn](../NATIVE.md), [định dạng](../FORMAT.md), [kiến trúc](../ARCHITECTURE.md), [sản phẩm](../../PRODUCT.md), [thiết kế](../../DESIGN.md) và hướng dẫn đóng gói cùng tính năng thực tế.
2. Khi có lỗi mất dữ liệu, rò nội dung, sai kiến trúc gói hoặc chỉ tiêu chưa đạt, giữ bản cũ đang phân phối, ghi lại ca lỗi và xử lý trước khi phát hành. Lưu bản nguồn chưa đổi và bản sao của mọi `.folio` đã tạo.
3. **Giới hạn quay lui.** v0.1.3 đọc được thư viện gốc, chưa đọc được `.folio`. Hạ phiên bản không mang theo những sửa đổi mới. Muốn cứu các sửa đổi đó cần dùng bản có hỗ trợ `.folio` để mở bản sao hoặc phục hồi mốc sao lưu tương thích. Tránh chép đè dữ liệu mới lên nguồn cũ.

## Những điểm cần xác minh bằng thử nghiệm

| Điểm chưa chốt ở mức kỹ thuật | Mốc ra quyết định | Căn cứ lựa chọn |
| --- | --- | --- |
| Cách liên kết SQLite, lược đồ vật lý, chế độ nhật ký và giới hạn giải mã mới | M1 | Độ bền sau ngắt ghi, tính di động, chi phí cập nhật trang, gói chạy được trên mọi nền tảng. |
| Cách giữ bản chụp khi xuất, lưu mốc lịch sử và sao lưu | M4, M7 | Tệp 1.000 trang, chỉnh sửa đồng thời, không chặn bút, dung lượng tạm và khả năng phục hồi sau khi dọn. |
| Kích thước vùng dựng trước, số trang giữ lại và chi phí chuyển tab | M6, M8 | Đo theo Q44–Q45. Điều chỉnh cách cấp phát trước khi cân nhắc thay đổi mục tiêu đã thống nhất. |

**Mẫu kiểm chứng chung.** [portable-v1.folio](../../app/tests/document/portable-v1.folio) có hai trang, chữ Việt, nét đổi áp lực, ảnh và khối `sINK` từ phiên bản cũ. CTest sao chép mẫu vào thư mục tạm trước khi thử ghi.
