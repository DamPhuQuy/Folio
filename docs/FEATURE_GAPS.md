# Folio 0.3.1 còn thiếu tính năng gì?

Phạm vi khảo sát là bản ổn định v0.3.1. Bản thử v0.4.0 đã có sao chép và dán nhóm, xoay nét, gán nút bút và nhập chữ trên giấy. Xem [kết quả kiểm tra theo từng mốc](editing/VERIFICATION.md).

**Ưu tiên đề xuất là sao chép vùng chọn mà vẫn sửa được từng nét, rồi đến đánh dấu trang.** Cả hai đều giúp người viết dùng lại ghi chú viết tay mà không cần gõ thêm chữ. Nếu công việc chính là chữa bài trên đề có sẵn, nhập PDF đáng xếp đầu.

Đánh giá ngày 29/12/2026 dựa trên mã nguồn và tài liệu của [bản 0.3.1](https://github.com/DamPhuQuy/Folio/tree/219e9f316d12118eb3f6d3ebf92acaff2542f617). Thứ tự dưới đây là nhận định dựa trên [mục tiêu viết, tìm lại và sửa ghi chú trên máy cá nhân](../PRODUCT.md#L13-L33). Chưa khảo sát người dùng hay thử bút trên thiết bị thật.

## Những thao tác còn thiếu

### 1. Cắt, sao chép và dán vùng chọn giữa các trang · Có một phần

[Box và Lasso](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/docs/NATIVE.md#L190-L199) đã cho phép chọn, di chuyển, đổi kích thước và xóa. Có thể [nhân bản cả trang](../app/qml/PagesPanel.qml#L159-L174), nhưng [lệnh sao chép trang tạo ảnh](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/app/src/sheet/output/output.cpp#L12-L22) và [lệnh dán trên trang](../app/qml/Main.qml#L269) chỉ [nhận ảnh](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/app/src/canvas/editing/objects.cpp#L70-L90). [Các lệnh cho vùng chọn](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/app/src/canvas/canvas.h#L71-L85) chưa có cắt, sao chép hay xoay.

Ví dụ, người viết muốn lấy riêng sơ đồ từ trang trước, dán sang trang mới rồi tẩy một nét mà bản gốc vẫn nguyên vẹn. [Goodnotes](https://support.goodnotes.com/hc/en-us/articles/7353711532815-Copying-and-pasting-Goodnotes-content) cho dán vùng chọn sang trang hoặc sổ khác. [Xournal++](https://xournalpp.github.io/guide/tools/selecsnap/) cho phép sao chép, cắt và xoay nét đã chọn.

### 2. Đánh dấu trang và tạo mục lục · Chưa có

[Favorites](../app/qml/Explorer.qml#L410-L414) lưu đường dẫn tệp. [Bảng Pages](../app/qml/PagesPanel.qml#L46-L85) có ảnh thu nhỏ và ô nhập số trang. Khi muốn xem lại một công thức giữa cuốn sổ dài, người viết phải nhớ số trang hoặc nhận ra hình thu nhỏ. Goodnotes tách [đánh dấu từng trang](https://support.goodnotes.com/hc/en-us/articles/7353727934095-Use-Favorites-and-bookmarks-in-Goodnotes) và [đặt tên mục để nhảy tới trang](https://support.goodnotes.com/hc/en-us/articles/7353757101071-Create-and-manage-document-outlines).

### 3. Tìm chữ đã gõ trên trang · Có một phần

[`Ctrl+K` tìm theo tên và đường dẫn](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/docs/NATIVE.md#L72-L78). [Bộ lọc](../app/src/workspace/workspace.cpp#L24-L50) so khớp đường dẫn, chưa tìm trong [văn bản đã lưu trên trang](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/app/src/canvas/editing/objects.cpp#L42-L54). Vì thế, nếu chỉ gõ “Đạo hàm” làm tiêu đề trên trang 12 thì tìm cụm này chưa dẫn đến trang 12. [Goodnotes](https://support.goodnotes.com/hc/en-us/articles/7353743594127-How-to-Search-Your-Notes) cho tìm chữ gõ trong tài liệu đang mở hoặc toàn thư viện.

### 4. Nhập PDF nhiều trang để viết lên · Chưa có

Folio đã [xuất PDF theo dải trang và gộp PDF khi xuất](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/docs/NATIVE.md#L220-L229). Chiều ngược lại, [Open](../app/qml/DocumentBar.qml#L202-L208) nhận `.folio`, [menu nhập](../app/qml/Explorer.qml#L395-L401) hỗ trợ thư viện cũ và `.wcanvas`, còn [giấy nền tùy chỉnh](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/docs/NATIVE.md#L155-L167) nhận PNG hoặc JPEG. Chưa thể mở thẳng một đề thi PDF, viết lời giải lên từng trang rồi xuất bài. [Xournal++](https://xournalpp.github.io/guide/pdfs/) dùng các trang PDF làm nền và cho xuất kèm nét viết.

## Những giới hạn khác

| Thao tác | Folio 0.3.1 | Ví dụ đối chiếu |
| --- | --- | --- |
| Giữ nút bên thân bút để tẩy | [Folio nhận áp lực và đầu tẩy](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/app/src/canvas/input/input.cpp#L39-L81). [Cài đặt bút](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/app/src/settings/profile/schema.cpp#L50-L90) chưa cho gán chức năng cho nút bên. | [Rnote](https://rnote.flxzt.net/) cho gán lại nút bút. |
| Dán một đoạn chữ dài vào khung hẹp | [Ô nhập tự xuống dòng](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/app/qml/TextDialog.qml#L61-L79), nhưng [trên trang phải tự ngắt dòng hoặc giảm cỡ chữ](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/app/src/page/objects/objects.cpp#L94-L103) nếu dòng quá rộng. | [Goodnotes](https://support.goodnotes.com/hc/en-us/articles/7353727615375-Type-text-with-the-Text-Tool) cho kéo đổi kích thước khung chữ. |
| Tạm ẩn lời giải để tự làm lại bài | [Thứ tự hiển thị](../app/src/ink/stroke.h#L36-L41) cố định theo loại đối tượng. [Ảnh ở dưới nét vẽ, chữ ở trên](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/docs/NATIVE.md#L196-L201). Chưa có lớp riêng do người viết đặt và ẩn. | Tiện ích [LayerActions của Xournal++](https://xournalpp.github.io/guide/plugins/notable/) có thể ẩn các lớp trừ nền và chân trang. |

## Hai tình huống cần lưu ý khi chia sẻ và lưu tệp

- **Gửi riêng trang 1 và 3 cho người khác sửa.** [Share editable copy](../app/src/sheet/output/exporter.cpp#L141-L154) luôn tạo bản của cả sổ, đúng theo [đặc tả](documents/SPEC.md#L13). Còn thiếu cách tạo trực tiếp một tệp `.folio` chỉ gồm các trang đã chọn. Dù đã bỏ lịch sử và dữ liệu cũ, [người nhận vẫn có thể di chuyển vật che để xem nội dung bên dưới](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/docs/FORMAT.md#L49-L54).
- **Tiếp tục làm việc khi ổ lưu sổ bị ngắt kết nối.** Nếu không đọc được các trang còn lại, [bản phục hồi](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/app/src/sheet/session/autosave.cpp#L87-L96) và [Save page](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/app/tests/sheet/documents_tests.cpp#L317-L345) chỉ giữ trang đang sửa. Muốn mở lại cả sổ khi ổ vẫn ngắt kết nối, người viết cần một bản sao có sẵn. Nên cân nhắc tùy chọn giữ bản sao cục bộ của cả sổ nếu thường xuyên làm việc trên ổ rời.

## Những quyết định đã có

- **Nhận dạng chữ viết tay** nằm ngoài phạm vi [đặc tả tài liệu Q29](documents/SPEC.md#L90). Tìm nội dung gõ bằng bàn phím có thể xét riêng.
- **Phím tắt bàn phím** được giữ cố định trong phiên bản đầu theo [đặc tả Settings Q42](settings/SPEC.md#L140). Quyết định này chỉ nói về bàn phím.
- **Ghi và phát lại thao tác** [đã được gỡ bỏ](https://github.com/DamPhuQuy/Folio/commit/edd027c33d1d47858cc0a217365793a17fc8cd29). Folio [vẫn bảo toàn dữ liệu `sINK` cũ](https://github.com/DamPhuQuy/Folio/blob/219e9f316d12118eb3f6d3ebf92acaff2542f617/docs/FORMAT.md#L36-L54), có thể chứa nội dung đã xóa.

## Câu hỏi cần chốt khi chọn tính năng

- Người viết cần dùng lại một phần ghi chú, tìm lại một trang cũ hay viết lên tài liệu được gửi đến thường xuyên hơn?
- Dấu trang nên đi cùng tệp khi chia sẻ hay chỉ hiện trên máy của người đánh dấu?
- Khi nhập PDF, có cần giữ khả năng chọn và tìm văn bản gốc, hay chỉ cần nền để viết lên?
