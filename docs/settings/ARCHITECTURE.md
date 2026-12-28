# Folio · Kiến trúc Settings

[Đặc tả Q01–Q50](SPEC.md) · [Kế hoạch M0–M8](PLAN.md) · [Hiệu năng](PERFORMANCE.md) · [Kiểm chứng](VERIFICATION.md)

Tài liệu này mô tả cách tích hợp Settings vào [ứng dụng Qt Quick](../ARCHITECTURE.md) trong bản thử trên Linux. Xem [phạm vi kiểm chứng](VERIFICATION.md) trước khi phát hành. Nguyên tắc xuyên suốt là người khác mở tệp vẫn thấy đúng bài viết dù máy của họ dùng theme, bút và con trỏ khác.

## Phân chia trách nhiệm · Q01, Q31–Q32

| Thành phần | Sở hữu | Giao tiếp |
| --- | --- | --- |
| `app/src/settings/` | Giá trị có kiểu, mặc định, giới hạn, kiểm tra và chuyển đổi cấu hình | C++ thông báo khi bản cấu hình thay đổi. Canvas chỉ nạp lại nhóm thông số bị ảnh hưởng. Tách phần đọc ghi khỏi xử lý giá trị. |
| `app/qml/settings/` | `SettingsDialog.qml`, tìm kiếm, điều hướng, xem trước và các trang General, Appearance, Writing, Cursor, Paper, Storage | Dùng lại [FolioDialog](../../app/qml/FolioDialog.qml) và điều khiển hiện có. Hai lối mở từ tên tài liệu và sidebar cùng trỏ đến một hộp thoại. |
| [Workspace](../../app/src/workspace/jobs.cpp) và [BackupDialog](../../app/qml/BackupDialog.qml) | Nơi lưu, lịch sử, sao lưu và phục hồi | Đưa phần nội dung hiện có vào trang Storage. Giữ một nơi kiểm tra và ghi chính sách sao lưu. |
| [WritingSheet](../../app/src/sheet/session/documents.cpp) và [Session](../../app/src/sheet/session/session.h) | Lựa chọn của tab, trạng thái cửa sổ và lệnh áp dụng mặc định | Nhận giá trị từ lớp giao diện khi tạo hoặc kích hoạt tab. |
| [Canvas](../../app/src/canvas/), [ink](../../app/src/ink/) và [page](../../app/src/page/) | Lấy mẫu, hình học, con trỏ, giấy và dựng hình | Nhận đúng thông số cần dùng qua giá trị. Không mở tệp cấu hình, gọi QML hay phụ thuộc kho Settings. |

[schema.cpp](../../app/src/settings/profile/schema.cpp) kiểm tra giá trị. [store.cpp](../../app/src/settings/profile/store.cpp) xử lý JSON, [themes.cpp](../../app/src/settings/themes.cpp) quản lý theme và [transfer.cpp](../../app/src/settings/transfer.cpp) nhập xuất. [session_store.cpp](../../app/src/sheet/session/session_store.cpp) thuộc miền tài liệu. Giữ kiểu dữ liệu thuật toán ở miền dùng nó. Tái sử dụng [một bộ máy viết](../adr/0002-single-ink-engine.md). Khu thử bút dùng một Canvas tạm, độc lập với tài liệu, lịch sử Undo và cơ chế tự lưu.

Đăng ký kiểu giao diện và QML trong [app/CMakeLists.txt](../../app/CMakeLists.txt). Danh sách hiện dùng tên tệp làm bí danh tài nguyên, cần tránh trùng tên. Khai báo phần C++ độc lập trong [src/CMakeLists.txt](../../app/src/CMakeLists.txt) và kiểm tra cả thư mục con trong [dependencies.cmake](../../app/tests/dependencies.cmake). Kiểm thử cấu hình đặt dưới `app/tests/settings/`.

Qt parent quản lý đối tượng giao diện, `Loader` tạo phần nặng theo nhu cầu và giải phóng khi đóng. Dùng giá trị hoặc RAII cho tài nguyên C++, `std::unique_ptr` khi có một chủ sở hữu động. Tác vụ nền nhận bản chụp dữ liệu, trả kết quả về luồng giao diện, không giữ con trỏ đến trang Settings đã đóng.

Trên GPU, [thanh công cụ](../../app/qml/Main.qml) rộng tối đa 4.096 điểm ảnh vật lý dùng lớp riêng để tái sử dụng khi chỉ có nét mực thay đổi. Các nút đặt lại màu và di chuyển nhóm dùng đường vẽ của `ActionButton` để tránh nạp thêm font biểu tượng. Trên bộ dựng hình phần mềm, [khung cuộn Settings](../../app/qml/settings/SettingsDialog.qml) giới hạn biểu tượng trong vùng cuộn để giữ nút Done luôn đọc được.

## Dữ liệu trên máy · Q02, Q28–Q35

Folio dùng thư mục `Settings/` dưới `QStandardPaths::AppLocalDataLocation` của Folio. Giữ định danh ứng dụng hiện có để tìm đúng dữ liệu cũ.

| Nơi lưu | Phạm vi |
| --- | --- |
| `settings.json` | Cấu hình cá nhân có phiên bản, mặc định công cụ, bố cục và danh sách ID theme cá nhân. |
| `themes/<id>.json` | Mỗi bản theme có ID nội bộ riêng. Tên người dùng đặt chỉ để hiển thị. Năm theme tích hợp nằm trong ứng dụng. |
| `session.json` | Cửa sổ chính, thứ tự tab, tệp, trang, vị trí, công cụ, bố cục phiên khi đóng cửa sổ. Dấu hiệu phục hồi dở dang nằm trong QSettings. Chỉ dùng tại máy. Không lưu lịch sử Undo. |
| `QSettings` hiện có | `workspace/*`, `view/<path>`, `lastDocument`, `export`. Giữ lựa chọn thư mục và sao lưu tách biệt với cá nhân hóa. |
| Tệp `.folio` | Giấy, ảnh, mực và đối tượng. Khi lưu trang cũ, Folio giữ nguyên dữ liệu [`sINK`](../FORMAT.md#legacy-page-metadata) nếu có. Cấu hình cá nhân không đi theo tệp. |

Ví dụ rút gọn cho cấu hình cá nhân ở Q34. `schemaVersion` độc lập với phiên bản Folio và lược đồ tài liệu.

```json
{
  "schemaVersion": 1,
  "values": {
    "theme": "Dark",
    "penPreset": "smooth",
    "mousePenStyle": "ring"
  },
  "themes": {}
}
```

## Đọc, ghi và phục hồi · Q12, Q33–Q34, Q37, Q39–Q40, Q45, Q47

1. **Khởi động.** Xử lý `--safe-mode` và `--smoke-test` trước khi [main.cpp](../../app/src/main.cpp) nạp QML. Smoke test dùng vùng tạm riêng. Safe Mode bỏ qua cấu hình cá nhân và phiên trước, dùng mặc định an toàn. Chỉ ghi cấu hình người dùng khi có lệnh phục hồi rõ ràng.
2. **Lần đầu.** Nếu chưa có tệp cấu hình, nhận diện dữ liệu cũ qua khóa Folio đã có hoặc nháp, lịch sử hiện hữu. Bản nâng cấp dùng Light gần giao diện cũ nhất, bản mới theo System. Cả hai giữ Standard, Natural, Original paper và mức 100%. Khi không có dấu vết để phân biệt, xử lý như cài mới.
3. **Kiểm tra.** Bổ sung trường thiếu từ mặc định. Với dữ liệu cục bộ, cô lập giá trị sai, bỏ qua trường lạ nhưng giữ lại khi ghi cùng phiên bản. Chuyển phiên bản cũ trong bộ nhớ rồi xác minh. Nếu phiên bản mới hơn khả năng đọc, giữ nguyên tệp, báo cho người dùng và chặn tự ghi đè.
4. **Áp dụng.** Phản hồi giao diện ngay, gộp các thay đổi cùng thuộc tính trong lúc kéo. Với bố cục cần xác nhận, chỉ ghi sau Keep changes. Revert hoặc hết hạn trả về giá trị trước khi xem thử. Khi đóng bình thường, hoàn tất các thay đổi đã nhận và báo lỗi nếu có.
5. **Ghi.** Ngoài luồng xử lý bút, giữ `QLockFile` trong thời gian đọc lại bản mới nhất, ghép riêng các trường đã sửa và ghi. Cùng trường lấy lần ghi thành công sau cùng. Lưu bản hợp lệ trước đó rồi dùng `QSaveFile`, kiểm tra số byte và `commit()` như [storage.cpp](../../app/src/library/storage/storage.cpp). Không ghi trực tiếp lên tệp đích khi thao tác thay thế thất bại.
6. **Đồng bộ.** Theo dõi tệp cấu hình, đăng ký lại sau khi thay tệp. Đọc lại khi cửa sổ hoạt động trở lại. Chỉ phát tín hiệu cho giá trị thay đổi, giữ các sửa đổi cục bộ đang chờ và tránh ghi ngược thông báo nhận được. Không thăm dò liên tục.
7. **Lỗi.** Nếu không ghi được, giữ lựa chọn trong RAM, hiện trạng thái chưa lưu và cho phép thử lại hoặc phục hồi. Nếu tệp hỏng, giữ nguyên để cứu, thử bản hợp lệ gần nhất rồi mới dùng mặc định. Không dùng tệp hỏng làm bản dự phòng. Reset cá nhân không xóa phiên, nháp, lịch sử, danh sách tệp hoặc cấu hình sao lưu.

### Nhập và xuất cấu hình · Q26, Q29, Q39

Chỉ xuất các nhóm được phép. Đóng gói theme dưới dạng dữ liệu màu. Không chuyển đường dẫn, phiên, nội dung tài liệu, ảnh riêng, khóa thiết bị, cấu hình sao lưu hoặc lịch sử. Hiệu chỉnh thiết bị là nhóm tùy chọn, mặc định bỏ chọn khi nhập.

Đọc có giới hạn dung lượng, độ sâu và số phần tử. Kiểm tra phiên bản, kiểu, số hữu hạn, miền giá trị, mã màu, đường cong và liên kết theme trước khi áp dụng. Chặn script, đường dẫn từ gói và tham chiếu tài nguyên ngoài. Lỗi nhập làm dừng cả lần nhập. Cho xem trước từng nhóm và giải quyết xung đột trước khi ghi, mặc định tạo bản sao theme trùng tên.

Ghi theme mới dưới ID mới rồi thay `settings.json` **sau cùng** để công bố toàn bộ tập lựa chọn. Chỉ liệt kê các ID được cấu hình tham chiếu. Nếu có lỗi giữa chừng, cấu hình cũ vẫn đầy đủ. Lưu riêng dữ liệu cần hoàn tác lần nhập gần nhất, kiểm tra xung đột nếu sau đó cùng trường đã đổi. Chỉ dọn theme hết tham chiếu sau khi xét cả bản dự phòng và bản hoàn tác.

## Nét viết và màu hiển thị · Q05–Q10, Q14–Q18, Q21–Q25, Q36, Q46, Q49

- **Khởi tạo bút.** Tab mới lấy thông số gần nhất hoặc giá trị đặt sẵn theo Q16. Tab khôi phục giữ công cụ và lựa chọn riêng. Ưu tiên nét đang viết, toolbar, tab, cấu hình cá nhân rồi mặc định Folio. Chỉ thay đồng loạt khi người dùng chọn Apply defaults to open tabs.
- **Đầu vào.** Khi chạm bút, [Canvas::begin](../../app/src/canvas/input/gesture.cpp) chốt công cụ, màu thật, độ đậm và thông số xử lý. Áp lực và vị trí tiếp tục thay đổi theo mẫu. Dùng chung phép kiểm tra giới hạn giữa Settings, toolbar và C++. Không đọc cấu hình từ đĩa trong luồng nhận bút.
- **Hình học.** Khi bút đứng yên và bán kính giữ nguyên, [Stroke::follow](../../app/src/ink/stroke.cpp) cập nhật áp lực cuối mà không yêu cầu dựng lại nét. Khi bút di chuyển, [walkPiece](../../app/src/ink/path.h) dùng chung pháp tuyến tại chỗ nối của hai đoạn liên tiếp. Đường xuất và màn hình dùng cùng cách tính.
- **Chạm sang trang khác.** [Canvas::loadPage](../../app/src/canvas/canvas.cpp) thay lớp nền đã chứa nhiều nét khi người viết chạm sang trang khác. Lớp cũ ẩn ngay và nằm ngoài đường cập nhật trang mới. Canvas giữ tối đa một lớp ẩn, hẹn giải phóng sau 200 ms nghỉ bút hoặc khi nạp trang tiếp theo. [Kiểm thử GPU](../../app/tests/canvas/ink_tests.cpp) đối chiếu màu nền và mực mới trước và sau khi giải phóng, kể cả khi giữ bút lâu và hoàn tác.
- **Trong nét.** Hoãn thay đổi công cụ, con trỏ, theme, tỉ lệ, bố cục và mở Settings đến khi kết thúc thao tác. [Bài kiểm thử độ dày hiện tại](../../app/tests/canvas/input_tests.cpp) cho phép đổi giữa nét, cần cập nhật kỳ vọng theo Q36. Giữ riêng hai trường hợp mất thiết bị và mất focus ở Q46. Không phát sinh bước Undo phụ.
- **Con trỏ.** [tools.cpp](../../app/src/canvas/tools/tools.cpp) tái sử dụng con trỏ theo thiết bị, công cụ, trạng thái, màu và kích thước hiệu dụng. Cập nhật theo zoom và DPI khi cần. Giữ điểm ngắm trùng vị trí bút. Không tạo pixmap hoặc đọc ngược khung hình mỗi lần di chuyển.
- **Hiển thị.** Tính màu mực tự động theo giấy thật. Áp dụng Adaptive Paper khi dựng từng loại nội dung. Giữ nguyên ảnh và nền nhập được bảo vệ. Dùng cùng quy tắc cho nét đang viết, nét đã ổn định, trang liền kề, ảnh thu nhỏ và khu thử. [Bộ đệm ảnh](../../app/src/sheet/pages/preview.cpp) cần phân biệt chế độ và phiên bản màu, loại kết quả nền đã lỗi thời. Giữ bản trang nguồn độc lập.
- **Lưu và xuất.** [Bộ ghi tài liệu](../../app/src/document/objects.cpp) lưu tọa độ, bán kính hoàn chỉnh, lực và màu RGBA. Không chạy lại thuật toán bút trên nét cũ. Khi xem trước bản sao lưu, sao chép ảnh, xuất hoặc chia sẻ, Folio dùng màu gốc kể cả khi bật Adaptive Paper. Đổi giao diện không đánh dấu tài liệu đã sửa.

## Giấy và khả năng đọc lại · Q08, Q19, Q35

Truyền mặc định khi tạo nháp, tạo tệp từ thư mục và tạo trang thay thế khi tài liệu trống. Giữ thiết lập của nháp chưa viết khi đổi tab. [Thêm trang](../../app/src/sheet/pages/document_pages.cpp) kế thừa giấy trừ khi chọn luôn dùng mặc định hoặc trang nguồn là ảnh nhập. Nhân bản mang theo cả nội dung. Nền ảnh tùy chỉnh dùng ảnh đã nhúng, không ghi đường dẫn nguồn. Giữ [kiểm tra cắt nội dung và khóa nền](../../app/src/page/paper/paper_edit.cpp).

Nền giấy trắng hoặc kẻ dòng ở độ phân giải đầy đủ dùng bảng bốn màu cho nền, dòng kẻ, lề và giao điểm. Trước khi vẽ trực tiếp lên ảnh, chuyển sang định dạng mà QPainter hỗ trợ. Khi chỉ hiển thị hoặc dùng làm ảnh nguồn thì giữ bảng màu.

Giữ cách đọc giấy cũ có thuộc tính rỗng trong [paper.cpp](../../app/src/page/paper/paper.cpp). Ưu tiên các mẫu khoảng cách sẵn có. Nếu cần khoảng cách khác, lưu giá trị cụ thể và đưa trường đó vào danh sách được giữ khi [chia sẻ bản chỉnh sửa](../../app/src/sharing/output/batch.cpp). Phải kiểm chứng nền tương thích hoặc cơ chế từ chối sửa ở bộ đọc cũ trước khi cho ghi giá trị mới. Bộ đọc bỏ qua trường lạ có thể dựng sai dòng kẻ. Không nâng lược đồ tài liệu chỉ để lưu Settings.

## Phiên làm việc và tác vụ nền · Q13, Q28, Q37–Q38, Q47–Q48

- **Quyền ghi phiên.** Tệp yêu cầu mở trực tiếp được ưu tiên. Chỉ cửa sổ chính dùng gần nhất ghi phiên và `lastDocument`. Giữ khóa `session.json.lock` cho cửa sổ chính. Các tiến trình mở tệp trực tiếp không giành quyền ghi phiên. Kiểm tra cả đường ghi khi [tự lưu nháp](../../app/src/sheet/session/autosave.cpp). Cửa sổ phụ giữ tab, zoom và Focus riêng.
- **Phục hồi phiên.** Bỏ tab trắng chưa có nội dung. Nạp tab đang dùng trước, giữ mô tả các tab còn lại đến khi chọn. Xác minh danh tính và khóa lúc mở. Tôn trọng chế độ chỉ đọc, ưu tiên ID trang nếu bố cục đổi. Không tự thêm tab nền vào Recent hoặc phạm vi sao lưu.
- **Sự cố.** Đánh dấu tài liệu đang tự mở trước khi nạp, xóa dấu sau khi nạp thành công hoặc xử lý lỗi. Khi lặp sự cố, bỏ qua tài liệu đó, gom thông báo và cho chọn lại tệp. Tách danh sách tab khỏi phục hồi nháp. Trạng thái phiên không thay thế cơ chế cứu tài liệu.
- **Sao lưu.** [Workspace::configure](../../app/src/workspace/jobs.cpp) đọc lại và ghép riêng trường thay đổi dưới khóa, kiểm tra kết quả đồng bộ `QSettings`. Khi ghim, đánh dấu yêu thích hoặc mở tài liệu, Folio đọc lại danh sách trước khi cập nhật để tránh ghi đè thay đổi từ cửa sổ khác. Mỗi lượt sao lưu chốt nguồn, đích và chính sách. Gắn kết quả với đích và lượt đã chạy. Khi hoàn tất, kiểm tra lại đích hiện hành trước khi cập nhật `lastSuccess` và thông báo. Thay đổi chính sách chỉ ảnh hưởng lượt sau. Lỗi nền cho phép thử lại, giữ luồng viết hoạt động.
