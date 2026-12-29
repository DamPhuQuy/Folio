# Folio 0.3.0 · Trải nghiệm của 5 người dùng mô phỏng

29/12/2026 · Linux x86-64 · [Mã nguồn 30847ed](https://github.com/DamPhuQuy/Folio/tree/30847edb0c8bdb003ce1aa2755a081ef6907482b)

**27 phát hiện, gồm 5 mục P1, 15 mục P2 và 7 mục P3.** Nên sửa lỗi chọn trang trước. Trong tài liệu ba trang, sau khi bỏ dấu chọn ở trang 3 rồi tích trang 1, PDF vẫn có trang 3 ở đầu. Cùng thao tác đó với **Delete** xóa cả hai trang. Người soạn đề có thể phát luôn đáp án dù ô trang đáp án đã trống.

| Việc cần làm ngay khi dùng 0.3.0 | Cách giảm rủi ro đã thử |
|---|---|
| Chỉ gửi hoặc xóa một số trang | Tích trang cần dùng trước, sau đó bỏ trang mặc định. Đối chiếu dấu tích, số trang đã chọn và bản xem trước. Nếu vừa xóa nhầm, đóng bảng Pages rồi bấm `Ctrl+Z`. |
| Phóng to khi đang tẩy | Nhả chuột trước khi bấm `Ctrl+=`. Nếu đã xóa nhầm, Undo một lần khôi phục cả hai nét trong ca thử. |
| Nhập đoạn văn | Bấm **Add** để đưa chữ lên trang trước khi bấm ra ngoài hoặc lưu tài liệu. |
| Kiểm tra bản phục hồi khi tệp gốc biến mất | Giữ cửa sổ đang viết, dùng **Save As** với tên mới rồi mở bản Recovery. Ca thử dùng tệp một trang. Với nhiều trang, [bản phục hồi có thể chỉ giữ trang đang sửa](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/docs/NATIVE.md#L58-L63). |
| Mở lại tài liệu đổi tên bên ngoài khi đang ở tab khác | Với tệp đã lưu, đóng tab mang tên cũ rồi mở đường dẫn mới. Cẩn thận với **Reload** trên tab đang hiện. |

## Cách kiểm tra

Năm agent thao tác trực tiếp trên giao diện Qt bằng chuột và bàn phím mô phỏng. Mỗi agent dùng một màn hình Xwayland và hồ sơ dữ liệu thử riêng. Các vai gồm sinh viên ghi bài bằng tiếng Việt, người quản lý tài liệu, giảng viên phát bài, người dùng laptop nhỏ cần chữ lớn và người sắp xếp sổ nhiều trang. Một phiên riêng kiểm tra chéo các ca chọn trang, tẩy, nhập chữ và trạng thái tài liệu. Đây là kiểm thử theo tình huống, chưa đo tần suất xảy ra trong cộng đồng người dùng.

Dùng `AppRun` từ AppImage Linux 0.3.0 đã đối chiếu SHA-256 và giải nén, cửa sổ mặc định 1180 × 800 và cửa sổ nhỏ 750 × 480. Ca liên quan đến nét mực được kiểm tra với OpenGL dựng bằng phần mềm. Đối chiếu ảnh chụp, tệp PDF bằng `pdfinfo` và `pdftoppm`, số trang và đối tượng trong SQLite bằng truy vấn chỉ đọc. Chưa thử Windows, bút vật lý, Telex, trình đọc màn hình hoặc hiệu năng trên GPU thật. Không gửi tệp ra ngoài.

Các mục 01–05 là nhóm cần xử lý trước. Các mục tiếp theo chia theo việc người dùng đang làm, gồm lưu và tìm kiếm (06–11), viết và sửa (12–15), xuất tệp (16–19), quản lý trang (20–23), giao diện và cài đặt (24–27).

Các liên kết trỏ tới mã hoặc đặc tả ở bản đã kiểm tra. Mã số cũng là tên thư mục trong gói bằng chứng cục bộ `Folio-0.3.0-UX.zip`. **P1** có thể đưa sai nội dung vào tệp, làm mất phần đang làm hoặc chặn mở và phục hồi. **P2** gây nhầm thao tác hoặc buộc người dùng phải tìm cách khác. **P3** là trường hợp biên hoặc phần hướng dẫn, phản hồi còn thiếu. Mức ưu tiên là đánh giá dựa trên hậu quả của từng tình huống.

## Năm vấn đề cần xử lý trước

### 01 · P1 · Bỏ dấu chọn nhưng trang vẫn được xuất và xóa

1. Tạo ba trang với ký hiệu khác nhau. Đứng ở trang 3, bấm bộ đếm trang để mở **Pages**. Bỏ dấu tích duy nhất ở trang 3, sau đó tích trang 1.
2. Chỉ trang 1 có dấu tích. Cả hai trang vẫn có viền và nhãn ghi **2 selected**. Chọn **Export → Selected pages → PDF**. Tệp `LectureShared.pdf` có hai trang, theo thứ tự 3 rồi 1.
3. Lặp lại trên bản sao và bấm **Delete**. Bảng `pages` trong SQLite giảm từ 3 dòng xuống 1, chỉ còn trang 2. Đóng Pages rồi Undo khôi phục đủ ba trang với đúng thứ tự và số đối tượng. Tích trang mới trước khi bỏ trang cũ thì PDF chỉ còn trang mong muốn.

**Tiêu chí đạt** — Ô chọn, viền, số đếm, PDF và thao tác xóa cùng dùng một danh sách. Nếu bắt buộc chọn ít nhất một trang, ô cuối phải giữ dấu tích. Thử cả hai thứ tự bấm và kiểm tra tệp xuất thật.

Khi chỉ còn một trang trong danh sách, Folio chặn thao tác bỏ chọn trang ấy. Ô chọn vẫn đổi trạng thái. [Cách chọn](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/PagesPanel.qml#L20-L40) · [Ô chọn và hành động](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/PagesPanel.qml#L128-L149) · [Phạm vi PDF](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/output/exporter.cpp#L141-L151) · [Xóa trang](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/pages/document_pages.cpp#L155-L170).

### 02 · P1 · Giữ tẩy đứng yên rồi phóng to làm biến mất hai nét

Ở 1180 × 800, zoom 100%, vẽ hai nét dọc tại x = 264 và 284, từ y = 190 đến 315. Tọa độ tính từ góc trên trái cửa sổ. Chọn **E → Whole stroke**, giữ chuột tại vùng trắng (238, 237), bấm `Ctrl+=` lên 125%, rồi nhả tại chỗ. Hai nét còn hiện trước lúc nhả và cùng biến mất sau đó. Thử lại ở (240, 225) cho cùng kết quả. Sau tự lưu, bảng `objects` còn 0 dòng. Undo một lượt đưa về 2. Bấm tại chỗ mà giữ nguyên mức zoom không xóa nét nào.

**Tiêu chí đạt** — Hoãn đổi zoom tới khi nhả hoặc kết thúc nét ở điểm cuối trước khi đổi hệ tọa độ. Chuột đứng yên trên vùng trống phải giữ nguyên hai nét cả trên màn hình và khi mở lại.

[Phím zoom](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/PageView.qml#L23-L25) · [Đổi tỷ lệ và vị trí](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/PageView.qml#L40-L48) · [Tọa độ khi nhả](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/canvas/input/input.cpp#L99-L104) · [Nối điểm cuối](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/canvas/input/gesture.cpp#L199-L201) · [Đường tẩy](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/canvas/input/gesture.cpp#L72-L83).

### 03 · P1 · Một lần bấm ra ngoài làm mất toàn bộ đoạn đang nhập

Nhấn `T`, bấm trang, gõ vài câu trong **Add text**. Bấm ngay ngoài cạnh hộp hoặc lên nút **Save** đang bị làm mờ. Hộp đóng mà không hỏi. Mở lại cùng vị trí, ô nhập trống và `Ctrl+Z` trong ô không lấy lại được chữ. Trạng thái **Saved locally** vẫn có thể hiện cho các nét trước đó. Phần mất là nội dung chưa bấm **Add**.

**Tiêu chí đạt** — Khi đã có thay đổi, bấm ra ngoài giữ nguyên hộp hoặc cho phép quay lại nội dung đang soạn. Chỉ bỏ phần nhập sau một thao tác hủy rõ ràng.

[Hộp thoại chung](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/FolioDialog.qml#L6-L18) · [Khởi tạo lại chữ và đưa lên trang](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/TextDialog.qml#L19-L34) · [Hai nút xác nhận](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/TextDialog.qml#L80-L90).

### 04 · P1 · Bấm Drafts theo lời nhắc phục hồi lại gặp đúng lỗi lưu ban đầu

Mở một tài liệu một trang, chuyển tệp ra ngoài thư mục đang theo dõi bằng trình quản lý tệp, viết thêm một nét và đợi hơn một giây. Folio báo đã giữ trang trong **Drafts**. Bấm **Drafts**, chọn **Recovery Renamed p1**. Ứng dụng cố lưu vào đường dẫn gốc trước khi chuyển tab, báo lỗi và quay về trang cũ. Sau **Save As** với tên khác, mở được bản phục hồi có cả hai nét.

**Tiêu chí đạt** — Cho xem bản phục hồi mà vẫn giữ nguyên trang chưa lưu, hoặc chỉ dẫn cụ thể cách lưu cứu hộ trước khi chuyển tài liệu. Duy trì chặn chuyển tab nếu còn nguy cơ mất nội dung.

[Tạo bản phục hồi](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/autosave.cpp#L86-L96) · [Cờ chưa lưu](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/autosave.cpp#L109-L115) · [Nút Drafts](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/Main.qml#L397-L406) · [Điều kiện chuyển tài liệu](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/documents.cpp#L172-L190) · [Kết thúc phiên](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/documents.cpp#L134-L140).

### 05 · P1 · Đổi tên tệp của tab nền khiến mở tên mới cũng thất bại

Mở A rồi B trong thư mục chưa ghim. Đóng thanh bên và giữ B trên màn hình. Đổi tên A trong cùng thư mục bằng công cụ bên ngoài. Bấm tab A, rồi thử riêng `Ctrl+O` với tên mới. Cả hai lần đều báo thiếu tệp. Tab B vẫn hiện cùng **Save As** và **Reload**, không nêu tên A. Đóng tab A cũ rồi mở tên mới thành công. Đổi tên khi A đang hiện thì tiêu đề tự cập nhật.

**Tiêu chí đạt** — Nếu người dùng mở đúng tệp qua đường dẫn mới, cập nhật đường dẫn của tab đã nhận diện rồi kích hoạt tab đó. Khi thất bại, nêu tên tệp cần tìm và gắn hành động khắc phục với đúng tab.

[Theo dõi tệp hiện hành](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/workspace/workspace.cpp#L103-L143) · [Nhận diện trùng tệp](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/documents.cpp#L176-L183) · [Kích hoạt bằng đường dẫn cũ](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/documents.cpp#L207-L224) · [Thanh cảnh báo](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/Main.qml#L373-L406) · [Yêu cầu Q02](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/docs/documents/SPEC.md#L31).

## Lưu, tìm kiếm và khôi phục

### 06 · P2 · Xác nhận bỏ nháp không cho biết đang xóa bản nào

Mở hai nháp có nét khác nhau. Hai tab đều ghi **Untitled**. Trong **Drafts & recovery**, bấm phải một hàng rồi chọn **Discard draft**. Hộp chỉ hỏi “Discard this saved draft?” với **OK** và **Cancel**. Sau **OK**, tệp thử biến mất khỏi thư mục Drafts. Lệnh này xóa trực tiếp, khác với thao tác chuyển tài liệu vào thùng rác.

**Đề xuất** — Hiện thời điểm sửa và ảnh thu nhỏ của nháp trong hộp xác nhận. Dùng nhãn **Xóa vĩnh viễn** nếu vẫn xóa trực tiếp. [Tên tab](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/documents.cpp#L98-L107) · [Nội dung xác nhận](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/Explorer.qml#L424-L431) · [Xóa nháp](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/documents.cpp#L260-L277) · [Thùng rác](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/workspace/workspace.cpp#L409-L415).

### 07 · P2 · Bỏ nháp cuối cùng khiến lần khởi động sau báo thiếu tệp

Dùng chế độ mặc định mở lại tài liệu gần nhất, viết và đợi lưu cục bộ. Bỏ nháp cuối đang mở, đóng cửa sổ bình thường mà không viết gì thêm, rồi khởi động lại. Danh sách tab lưu trong `session.json` trống nhưng `lastDocument` vẫn trỏ đến nháp đã bỏ. Trang trắng hiện “Choose an existing .folio file.” cùng **Save As**.

**Đề xuất** — Khi chủ động bỏ đúng tài liệu cuối, xóa tham chiếu đó hoặc giữ tài liệu hợp lệ đang mở. Lần khởi động sau phải vào trang viết được, không báo lỗi. [Ghi và đọc tài liệu cuối](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/session_store.cpp#L58-L62) · [Khôi phục khi mở](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/session_store.cpp#L132-L136) · [Bỏ nháp](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/documents.cpp#L260-L277) · [Kiểm tra đường dẫn](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/documents.cpp#L172-L178).

### 08 · P2 · Không có tab để mở lại nhưng Folio đề nghị tải lại tài liệu hiện tại

Ở phiên chưa đóng tab nào, vẽ thêm một nét, chờ lưu, bấm `Ctrl+Shift+T` và xác nhận **OK**. Cảnh báo “No recently closed document.” vẫn thay trạng thái lưu và kèm **Save As**, **Reload**. Bấm **Reload** rồi `Ctrl+Z` không còn hoàn tác được nét vừa vẽ. Nội dung đã lưu vẫn nguyên.

**Đề xuất** — Chỉ báo ngắn gọn rằng không còn tab đã đóng. Dành thao tác tải lại cho lỗi liên quan tới chính tệp. [Mở lại tab](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/documents.cpp#L250-L258) · [Thanh cảnh báo](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/Main.qml#L378-L406) · [Reload xóa lịch sử](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/documents.cpp#L377-L394).

### 09 · P2 · Hỏi ghi đè rồi báo nhầm thư mục nháp

Trong Documents có `Seminar 2026.folio`. Lưu một bản nháp với đúng tên đó, chọn **Yes** trong “Overwrite file?”. Folio báo “Choose a new name outside the managed drafts folder.” dù đang ở Documents. Tên chỉ khác hoa thường cũng bị từ chối. Mã SHA-256 của bản gốc giữ nguyên và nháp vẫn lưu được dưới tên mới.

**Đề xuất** — Giữ bảo vệ tệp gốc, bỏ lời mời ghi đè nếu thao tác luôn bị từ chối, báo trùng tên và gợi ý tên còn trống. [Hộp lưu](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/DocumentBar.qml#L190-L203) · [Hai lỗi chung một thông báo](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/documents.cpp#L295-L303) · [Xử lý tên trùng](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/document/names.cpp#L53-L83).

### 10 · P3 · Duplicate thành công nhưng khó tìm bản sao

Khi Documents chưa được ghim, chọn **Recent → Seminar 2027 → Duplicate**. Trên đĩa đã có `Seminar 2027 (1).folio` nhưng không thấy tên bản mới trong danh sách hoặc khi tìm “Seminar 2027”. Ghim Documents bằng **Open Folder** thì thấy cả hai. Tìm trong thư mục đã ghim còn trả đúng tệp thứ 36 trong bộ thử.

**Đề xuất** — Hiện tên và nút mở bản sao ngay khi tạo thành công. Phạm vi tìm kiếm hiện tại phù hợp [Q29](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/docs/documents/SPEC.md#L90). [Nguồn kết quả](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/workspace/workspace.cpp#L52-L84) · [Nhân bản](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/workspace/workspace.cpp#L342-L373).

### 11 · P3 · Nhấn Enter nhanh sau khi tìm tên bị bỏ qua

Trong tab nháp, bấm `Ctrl+K`, gõ tên duy nhất “Recheck” rồi nhấn Enter sau khoảng 40 ms. Kết quả hiện đúng nhưng thanh tìm kiếm vẫn mở. Nhấn Enter lần nữa hoặc chờ khoảng 350 ms trước khi nhấn thì mở được tài liệu. Mã bỏ qua Enter khi bộ hẹn giờ 120 ms còn chạy.

**Đề xuất** — Ghi nhận Enter và mở kết quả đầu tiên của đúng truy vấn khi danh sách đã cập nhật. Không dùng kết quả của từ khóa trước. [Xử lý phím và bộ hẹn giờ](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/Explorer.qml#L167-L175) · [Quét thư mục](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/workspace/workspace.cpp#L146-L162).

## Viết, chọn và chỉnh sửa

### 12 · P2 · Apply khi chữ chưa đổi làm mất Redo

Chèn chữ, vẽ nét gạch chân rồi `Ctrl+Z`. Dùng `T` mở chữ cũ, giữ nguyên mọi giá trị và bấm **Apply**. Nút Redo bị vô hiệu, `Ctrl+Y` không khôi phục nét. Thử lại với **Cancel** hoặc Esc thì nét trở lại sau Redo.

**Đề xuất** — Khi nội dung, vị trí và định dạng không đổi, đóng hộp và giữ lịch sử. [Tạo bản sửa](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/canvas/editing/objects.cpp#L16-L28) · [Áp dụng chữ](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/canvas/editing/objects.cpp#L37-L56) · [Xóa nhánh Redo](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/document_history.cpp#L98-L108).

### 13 · P2 · Hình chữ nhật tạo sát lề bị cắt và Box chọn hụt

Nhấn `R`, bấm cách mép trái giấy 5 px, sau đó bấm cách cùng mép 46 px ở dòng dưới. Cả hai hình mất cạnh trái. Dùng **S → Box** kéo từ sát mép giấy sang phải, bao trọn phần thấy được. Không hình nào được chọn. **Lasso** chọn được cả hai. Kéo chúng vào giữa trang thì thấy đủ bốn cạnh.

**Đề xuất** — Với hình mặc định tạo bằng một cú bấm, dịch toàn bộ hình cho vừa trang. Giữ quy tắc Box phải bao trọn vật thể. [Kích thước mặc định](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/canvas/input/gesture.cpp#L202-L208) · [Kiểm tra Box và Lasso](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/canvas/editing/selection.cpp#L95-L110).

### 14 · P3 · Tắt tẩy bằng E gọi bút vừa dùng ở tab khác

Ở tab A, nhấn `H`, tô sáng rồi nhấn `E`. Tạo tab B và chọn **Pen**. Quay lại A bằng `Ctrl+Tab`. Tẩy được khôi phục đúng, nhưng nhấn `E` lần nữa và vẽ thì được nét Pen mảnh thay vì nét Highlighter trước đó. Cả hai kiểu nét đều hiện trong cùng trang thử.

**Đề xuất** — Lưu cả bút gần nhất của mỗi tab. Hiện `lastPen` nằm trên thanh công cụ chung. [Phím E](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/WritingTools.qml#L27-L63) · [Thông số lưu theo tab](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/canvas/tools/tools.cpp#L99-L111) · [Chuyển tab](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/documents.cpp#L143-L154) · [Yêu cầu Q31](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/docs/documents/SPEC.md#L92).

### 15 · P3 · Ô nhập hiển thị ba dòng nhưng trang nhận một dòng quá dài

Ở cỡ 55, nhập liền “Nếu một hàm đồng biến trên khoảng (a,b) thì với mọi x thuộc khoảng ấy, đạo hàm tại x không âm khi đạo hàm này tồn tại.” Hộp tự ngắt thành ba dòng nhưng **Add** báo chữ quá dài. Folio giữ lại nội dung. Nhấn Enter sau “với” và “âm” thì chèn đủ ba dòng đúng dấu.

**Đề xuất** — Cho biết dòng nào vượt khổ trước khi bấm Add hoặc cho xem cách xuống dòng thực tế. [Hướng dẫn hiện tại](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/docs/NATIVE.md#L168-L170) đã yêu cầu ngắt dòng thủ công. [Ô nhập](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/TextDialog.qml#L63-L70) · [Đo dòng chữ](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/page/objects/objects.cpp#L42-L56) · [Kiểm tra khi thêm](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/canvas/editing/objects.cpp#L49-L55).

## Xem trước và xuất tài liệu

### 16 · P2 · Tự lưu khiến bản xem trước báo có thay đổi trên đĩa

Vẽ thêm một nét trên trang 1 của tài liệu ba trang rồi bấm ngay `Ctrl+E`. Giữ **Whole document**, đợi hơn một giây và lật bản xem trước sang trang 2. Trang trống và chú thích báo tài liệu đã thay đổi trên đĩa dù chỉ Folio ghi tệp. Gặp ở cả nháp và tài liệu đã lưu. PDF xuất ra vẫn đủ ba trang. Đóng rồi mở lại Export sau khi tự lưu xong thì xem được trang 2.

**Đề xuất** — Sau khi chính Folio lưu thành công, cập nhật phiên bản nguồn dùng cho xem trước. Giữ kiểm tra riêng với thay đổi bên ngoài. [Mốc 700 ms](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/session/autosave.cpp#L32-L41) · [Nguồn lúc mở](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/output/exporter.cpp#L108-L125) · [Đọc trang khác](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sharing/output/batch.cpp#L77-L88) · [So phiên bản](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/document/document.cpp#L136-L139) · [Cập nhật khi xuất](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/output/exporter.cpp#L237-L245).

### 17 · P2 · Keep both hiện tên bản cũ trước khi xuất bản rút gọn

Xuất PDF hai trang, rồi chỉ xuất trang hiện tại vào cùng đích với **Keep both**. Tên hiện trước khi xuất là `Untitled.pdf`. Tệp đó vẫn có hai trang. Bản một trang thực tế là `Untitled (1).pdf`, được ghi đúng trong **Results**. Tương tự, xuất lại PNG trang 1 và 3 vào thư mục đã có bộ 1–3 để lại năm ảnh, gồm cả trang 2 cũ. Chọn cả thư mục để gửi có thể kèm trang ngoài ý muốn.

**Đề xuất** — Báo sớm khi tên đã tồn tại và cho mở đúng nhóm tệp vừa tạo. Lần thử giữ nguyên bản cũ và xuất đúng phạm vi. [Tên dự kiến](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/ExportDialog.qml#L257-L268) · [Danh sách kết quả](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/ExportDialog.qml#L318-L336) · [Thời điểm chọn tên còn trống](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sharing/output/batch.cpp#L248-L256).

### 18 · P3 · Lỗi dải trang nằm ngoài vùng nhìn thấy

Ở 750 × 480, trong tài liệu ba trang chọn **Export → Page range**, nhập `1,4`. Bản xem trước hiện **0 / 0**, nút xuất bị khóa. Phải cuộn vùng tùy chọn xuống mới thấy thông báo giới hạn 1–3.

**Đề xuất** — Đặt thông báo sát ô nhập hoặc tự cuộn tới lỗi đầu tiên. [Vùng cuộn](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/ExportDialog.qml#L139-L148) · [Vị trí thông báo](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/ExportDialog.qml#L246-L253) · [Kiểm tra dải trang](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/output/exporter.cpp#L148-L151).

### 19 · P3 · Tên PNG hợp lệ ở ô nhập nhưng thất bại trên cả ba trang

Chọn PNG cho cả ba trang. Dùng 248 chữ A làm tên. Folio cho bấm **Export**, sau đó báo 0 thành công, 3 thất bại. **Retry failed** lặp lại lỗi với cùng tên. Dùng 247 chữ A xuất đủ ba ảnh. Hậu tố `-001.png` dài 8 byte khiến tên đầu tiên cần 256 byte, vượt giới hạn 255 byte.

**Đề xuất** — Kiểm tra từng tên sau khi thêm số trang và đuôi, báo số byte cần giảm ngay tại ô nhập. [Lập kế hoạch](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/output/exporter.cpp#L153-L169) · [Đánh số](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sharing/output/batch.cpp#L103-L108) · [Giới hạn UTF-8](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/document/names.cpp#L28-L29).

## Quản lý trang và khổ giấy

### 20 · P2 · Page paper sửa trang đang xem dù chỉ tích một trang khác

Trang 1 là Letter dọc có hình vuông xanh, trang 2 nằm ngang có tam giác đỏ. Đứng ở trang 2, mở **Pages**, tích thêm trang 1 rồi bỏ trang 2. Bảng báo **1 selected** và chỉ trang 1 sáng. Chọn **Page paper** vẫn thấy **Landscape**. Đổi từ Ruled sang Graph và bấm **Apply**. Lưới xuất hiện dưới tam giác ở trang 2. Đây là ca chọn đúng số trang, độc lập với mục 01.

**Đề xuất** — Hiện rõ số trang chịu tác động trước khi áp dụng. Nếu chỉ hỗ trợ trang đang mở, ghi rõ **Giấy của trang 2**. Cách tránh hiện tại là mở hẳn trang đích trước khi đổi giấy. [Tín hiệu không kèm lựa chọn](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/PagesPanel.qml#L56-L61) · [Trang đang mở](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/Main.qml#L467-L484) · [Áp dụng mẫu giấy](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/PaperDialog.qml#L87-L92) · [Thay đổi trang hiện tại](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/canvas/editing/objects.cpp#L83-L107).

### 21 · P2 · Từ A0 sang Letter chỉ thấy nền xám dù trang còn nguyên

Bật **Continuous**. Tạo trang 1 Letter dọc có nét, trang 2 A0 ngang. Đặt con trỏ sát mép trái trang A0, giữ Ctrl và cuộn lên 7 nấc trong cửa sổ thử, từ 23% tới 109%. Bấm **Previous page**. Bộ đếm về trang 1 nhưng giấy nằm ngoài màn hình. `Ctrl+0` đưa hình vuông xanh trở lại. Chọn trang hẹp từ bảng Pages cũng gặp tình trạng này trong tài liệu bốn trang.

**Đề xuất** — Khi chuyển trang chủ động, nếu trang đích nằm hẳn ngoài vùng nhìn theo chiều ngang, đưa trang vào khung. [Chiều rộng toàn bộ tài liệu](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/PageView.qml#L50-L67) · [Chỉ cập nhật trục dọc](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/PageView.qml#L82-L86) · [Đặt trang ở giữa](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/PageView.qml#L149-L157).

### 22 · P2 · Giữ Shift chọn ngược nhiều lần làm đổi trang mốc

Từ trang 4, mở **Pages**, giữ Shift và bấm ảnh thu nhỏ trang 2. Các trang 2–4 được chọn. Vẫn giữ Shift và bấm trang 1, danh sách chỉ còn 1–2. Mã dùng phần tử đầu trong danh sách đã sắp tăng dần làm mốc mới. Làm theo chiều xuôi 1 → 3 → 4 chọn đủ cả bốn trang. Khác mục 01, các ô và số đếm ở đây phản ánh đúng danh sách mà ứng dụng sẽ xử lý.

**Đề xuất** — Giữ trang 4 làm mốc tới khi người dùng chủ động đặt mốc khác. Hai lượt trên phải mở rộng từ 2–4 thành 1–4. [Cách tạo dải trang](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/PagesPanel.qml#L29-L39) · [Nhận phím Shift](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/PagesPanel.qml#L107-L114).

### 23 · P3 · Đổi chỗ trang ngang và dọc làm méo ảnh thu nhỏ

Mở **Pages**, kéo trang 2 ngang có tam giác đỏ lên trước trang 1 dọc có hình vuông xanh. Nội dung đã đổi chỗ nhưng khung ảnh giữ tỷ lệ của vị trí cũ, kéo hình vuông thành hình chữ nhật. Bấm **Done** rồi mở lại Pages thì tỷ lệ đúng.

**Đề xuất** — Cập nhật kích thước ảnh thu nhỏ theo trang mới ngay sau khi đổi thứ tự, kể cả khi tổng số trang giữ nguyên. [Tính tỷ lệ ở từng ô](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/PagesPanel.qml#L96-L105) · [Cập nhật ảnh](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/pages/preview.cpp#L105-L120) · [Vẽ vừa khung](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sheet/pages/preview.cpp#L182-L189).

## Cửa sổ nhỏ, phím tắt và cài đặt

### 24 · P2 · Phóng giao diện lên 150% làm mất đường vào Share editable copy

Với **Standard** ở 750 × 480 và 100%, menu tên tài liệu có **Share editable copy** và **Copy page as picture**. Chọn **Appearance → Interface scale → 150% → Keep changes → Done**. Menu tên tài liệu ẩn, cả hai lệnh cũng vắng trong menu ba chấm. `Ctrl+E` chỉ mở Export thông thường. Kéo rộng tới 1120 × 480 ở 150% thì cả hai lệnh xuất hiện lại.

**Đề xuất** — Giữ menu tài liệu trong menu thu gọn. Người cần gửi bản chỉnh sửa đã loại nội dung xóa vẫn phải tiếp cận được lệnh này. [Khác biệt giữa bản chia sẻ và Save As](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/docs/NATIVE.md#L218-L225) · [Điều kiện ẩn](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/Main.qml#L215-L217) · [Menu đầy đủ](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/DocumentBar.qml#L125-L139) · [Menu thu gọn](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/WritingTools.qml#L424-L453).

### 25 · P2 · Focus ẩn thanh công cụ ngay khi người dùng đang di chuyển bằng Tab

Ở 750 × 480, 100%, thứ tự công cụ mặc định, bấm `F11`, Tab đến tay nắm dưới trang và nhấn Space. Bấm Tab bốn lần cách nhau khoảng 0,6 giây tới nút chọn màu. Chưa đầy một giây sau lần Tab cuối, thanh biến mất. Space vẫn mở bảng màu từ nút vừa bị ẩn. Đã lặp lại hai lần.

**Đề xuất** — Tính cả việc di chuyển bằng phím vào thời gian tương tác. Nếu thanh ẩn, chuyển tiêu điểm về tay nắm còn nhìn thấy. [Yêu cầu 3 giây không tương tác](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/docs/settings/SPEC.md#L154) · [Theo dõi lần chạm](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/Main.qml#L192-L206) · [Hẹn giờ](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/FocusControls.qml#L28-L38) · [Nút màu](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/InkColorButton.qml#L71-L80).

### 26 · P2 · Tìm “tỷ lệ” đưa tiêu điểm tới ô ngoài màn hình

Ở 750 × 480, mở **Settings** từ General, nhập “tỷ lệ” rồi Enter. Chỉ thấy phần đầu **Appearance**, từ Theme đến Sidebar. Space lại mở danh sách 85–150% của ô đang khuất. Bấm Esc, `Ctrl+F`, tìm lại cùng cụm từ và Enter. Lúc này ứng dụng cuộn tới **Interface scale** và tô sáng đúng ô. Nhấp kết quả từ Writing cũng gặp lỗi ở lần đầu.

**Đề xuất** — Sau khi thay danh mục và cập nhật bố cục, cuộn ô nhận phím vào vùng nhìn thấy ngay lần đầu. [Yêu cầu Q41](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/docs/settings/SPEC.md#L138) · [Đưa vùng cuộn về đầu](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/settings/SettingsDialog.qml#L34-L40) · [Tìm và hiện ô](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/settings/SettingsDialog.qml#L53-L78).

### 27 · P2 · Changed only không giúp tìm lại nhóm bút đã ẩn

Từ cấu hình mặc định, vào **Appearance → Toolbar groups**, bỏ chọn **Writing** và bấm **Keep changes**. Bật **Changed only** khi ô tìm kiếm trống. Folio báo “No matching settings” dù nhóm bút và màu đã biến mất. Nếu chỉ đổi thứ tự nhóm thì danh sách có **Toolbar groups**. Có thể khôi phục thủ công bằng cách cuộn xuống cuối Appearance và bật lại Writing.

**Đề xuất** — Hiện Toolbar groups khi thứ tự hoặc trạng thái ẩn thay đổi. Chọn kết quả phải cuộn đến đúng nhóm. [Hai giá trị cấu hình](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/settings/profile/schema.cpp#L41-L42) · [Cách ẩn và đổi thứ tự](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/settings/ThemeTools.qml#L60-L82) · [Bộ lọc chỉ xét thứ tự](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/settings/SettingsDialog.qml#L176-L183).

## Những hành vi nên giữ khi sửa

- Thử thu nhỏ giấy Letter xuống A5 khi có nét ngoài khổ mới, Folio chặn thao tác cắt nội dung. [Quy tắc đổi giấy](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/docs/NATIVE.md#L154-L157).
- **Share editable copy** cảnh báo người nhận có thể di chuyển vật che. Bản sao thử mở lại đủ ba trang và cho chỉnh sửa, hoàn tác. Chưa kiểm toán toàn bộ siêu dữ liệu. [Nội dung cảnh báo](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/ExportDialog.qml#L206-L211) · [Tạo lại đối tượng](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/src/sharing/output/batch.cpp#L129-L166).
- Tìm “độ dày” có dấu trả đúng ba loại bút. Xem thử tỷ lệ khác rồi nhấn Esc khôi phục mức cũ. [Chuẩn hóa từ khóa](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/settings/SettingsDialog.qml#L50-L52) · [Hoàn nguyên giao diện](https://github.com/DamPhuQuy/Folio/blob/30847edb0c8bdb003ce1aa2755a081ef6907482b/app/qml/SettingsOverlay.qml#L50-L80).
