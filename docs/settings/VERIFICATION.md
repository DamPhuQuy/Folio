# Folio · Kế hoạch nghiệm thu Settings

**Trạng thái M0–M8 · Chưa đạt điều kiện phát hành.** Các ca dưới đây theo [đặc tả Q01–Q50](SPEC.md) và [kế hoạch triển khai](PLAN.md). Hạng mục thiếu bằng chứng vẫn là **Chưa kiểm chứng**.

## Kết quả Linux ngày 27/12/2026

Bản Release x86-64, Qt 6.12.1, GCC 16.2.1. Đối chứng là mã ứng dụng `b243162`. Bản thử gồm thay đổi Settings trong cây làm việc trên `061ffbe`. Không dùng dữ liệu thật của người viết.

| Kiểm tra | Kết quả |
|---|---|
| CTest đối chứng và bản thử | 22/22 và 23/23 bộ đạt. Bản thử có thêm bộ Settings. |
| Qt Quick trên GPU Wayland | 11/11 ở đối chứng, 14/14 ở E và 15/15 ở F–I. Ca mới đối chiếu mực trang đích khi giữ bút qua thời hạn dọn lớp cũ, sau khi nhấc bút và sau Undo. |
| Cấu hình | 20/20 ca QtTest tính cả khởi tạo và kết thúc. Có thử xung đột, ghi gián đoạn, tệp hỏng, phiên bản mới hơn, Safe Mode và hoàn tác nhập. |
| Tài liệu | Đạt các ca giữ giấy và công cụ từng tab, nạp tab khi cần, tìm lại tệp đã chuyển, phân biệt cửa sổ phụ, thay đổi đích khi sao lưu đang chạy. |
| Giấy và đầu ra | Sau khi chuyển ảnh đối chiếu sang RGB32, kiểm thử yêu cầu mực làm thay đổi ảnh nền. Không còn cảnh báo QPainter. Đạt so sánh từng điểm ảnh của giấy trắng và kẻ dòng với QPainter, đổi màu khi xem lại, khôi phục màu gốc và phân biệt màu giấy liên tiếp trong PDF. |
| Giao diện | 20/20 ca QtTest tính cả khởi tạo và kết thúc. Đã chụp sáu trang Settings tại 750 × 480 và 1.180 × 800. Kiểm thử tìm theo tiếng Việt có dấu và không dấu, nhập phím khi ghim sidebar, thử nét và xóa vùng thử. Thử cả đóng nhanh khi khóa ghi bận, hoàn nguyên Focus, giữ sidebar ghim và sửa riêng thông số của preset. |
| Bản cài | `ink_qmllint`, `cmake --install`, `folio --smoke-test` và `folio --safe-mode --smoke-test` đều đạt. |
| Chưa kiểm chứng | Bút vật lý, trình đọc màn hình, toàn bộ tổ hợp DPI và màn hình, Windows, macOS Intel và Apple Silicon. |

[Báo cáo đo](PERFORMANCE.md) lưu các lượt A–E và tách kết quả đo lại giữa desktop Hyprland và phiên Sway có đầu ra ảo. Bộ đo sử dụng sự kiện stylus mô phỏng. Nhật ký Qt trên máy Linux có cảnh báo kết nối dịch vụ trợ năng AT-SPI. Không suy ra khả năng sử dụng trình đọc màn hình từ các ca offscreen.

## M0 · Chuẩn bị dữ liệu và đối chứng

- Dùng tài khoản thử hoặc môi trường cô lập trên từng hệ điều hành. Tách cấu hình, thư mục dữ liệu, bộ nhớ đệm, nơi xuất và đích sao lưu. Chỉ mô phỏng lỗi trên bản sao trong môi trường này.
- Chuẩn bị một hồ sơ sạch và một hồ sơ nâng cấp từ `b243162`. Ghi lại thư mục mặc định, Recent, Favorites, thư mục ghim, bản nháp, lịch sử, lịch và đích sao lưu, tùy chọn xuất, vị trí đọc. Đặt tên và đường dẫn đánh dấu riêng để phát hiện rò rỉ khi xuất cấu hình.
- Sao chép [tệp tương thích](../../app/tests/document/portable-v1.folio) có dữ liệu [`sINK` từ phiên bản cũ](../FORMAT.md#legacy-page-metadata). Thêm tài liệu thử có giấy sáng và tối, nền ảnh tùy chỉnh, trang nhập bị khóa, chữ Việt, ảnh chèn, mực nhiều màu, dấu chấm và hai lớp highlight.
- Trước và sau mỗi ca, đối chiếu thứ tự và định danh trang, mẫu nét, bán kính, áp lực, RGBA, giấy, ảnh và văn bản. Với trang cũ, so sánh từng byte của `sINK` nếu có. Với thao tác chỉ đổi Settings, kiểm tra cả trạng thái chưa lưu, Undo/Redo và số lần ghi tài liệu. Giữ bản gốc để lặp lại.

## M1–M7 · Kiểm thử tự động cần bổ sung

Đăng ký ca mới trong [CTest](../../app/tests/CMakeLists.txt). Mỗi ca thay đổi cấu hình phải kiểm tra cả hiệu lực tức thời và trạng thái sau khi khởi động lại. Dùng tiến trình riêng cho các ca ngắt ghi, tranh chấp và phục hồi. Các ca này kiểm tra chức năng và an toàn dữ liệu trong Q50.

| Mốc và quyết định | Thao tác | Điều kiện đạt |
|---|---|---|
| M1 · Q02, Q32, Q33, Q34 | Cài mới, nâng cấp hai lần, đọc cấu hình thiếu trường, sai kiểu, cũ hoặc mới hơn phiên bản hỗ trợ. | Hồ sơ mới dùng System, nâng cấp giữ giao diện cũ. Chuyển đổi lặp lại cho cùng kết quả. Giá trị hợp lệ còn nguyên, bản mới hơn được bảo toàn. |
| M1 · Q40, Q47 | Làm hỏng JSON, giả lập hết đĩa, cấm ghi, ngắt trước và sau khi thay tệp. Thử ghi lại, phục hồi và `--safe-mode` qua C++. Thử nút Retry trên giao diện từ M2. | Đọc được bản hoàn chỉnh cũ hoặc mới. Khi ghi lỗi, giữ thay đổi hợp lệ trong bộ nhớ và báo chưa lưu. Safe Mode không mở lại tab hoặc ghi đè tệp lỗi. |
| M2 · Q01, Q10, Q11, Q12, Q41 | Mở từ tiêu đề, sidebar và phím tắt. Tìm Reduce motion, chọn kết quả, đổi giá trị, lọc mục đã đổi, đóng rồi mở lại. | Nhớ danh mục và lựa chọn, cuộn tới đúng trường và đánh dấu ngắn. Khi đủ sáu nhóm, kiểm tra lại trên từng nhóm. Không phát thông báo cho mỗi bước kéo. |
| M2 · Q42, Q43 | Nhập `E H S P T L R O` trong Settings và ô tìm kiếm của sidebar ghim. Dùng Ctrl+F, Ctrl+K, Ctrl+B và Esc khi bảng màu con mở. Chạm ngoài hộp thoại. | Chỉ lớp đang nhận nhập liệu xử lý lệnh. Esc đóng từng lớp. Trả tiêu điểm đúng nơi khi đóng. Không đổi công cụ, phát sinh nét hoặc lệnh Undo ngoài ý muốn. |
| M2 · Q47, Q48 | Bắt đầu sao lưu vào A, đổi đích sang B và đổi lịch khi A đang chạy. Thử A thành công, thất bại và mất kết nối. | Kết quả thuộc A. B chỉ được xác minh sau khi lượt riêng hoàn tất. Thử lại theo lịch. Lỗi nền không lấy tiêu điểm khi đang viết. Lỗi đe dọa dữ liệu cho phép lưu cứu hộ. |
| M3 · Q41 | Tìm “độ dày”, “do day”, “width”, “thickness” và các biến thể viết hoa. | Mọi cách tìm đều dẫn đến trường độ dày của bút trong Writing. |
| M3 · Q06, Q07, Q16, Q17, Q21, Q22, Q23 | Với từng bút, thử từng preset, giá trị nhỏ nhất, mặc định, lớn nhất, một bước ngoài biên và nhập số trực tiếp. Đổi màu nhanh, tẩy, Box/Lasso và chuyển tab. | Slider và số khớp nhau, chặn dữ liệu sai. Đúng quy tắc Remember last used và Always use defaults. Natural giữ hình học cũ. Pen mặc định có độ dày cố định. |
| M3 · Q05, Q18, Q24, Q25 | Thử bút, tẩy, Clear và đóng mở vùng thử. Đổi chuột, stylus, công cụ, mức zoom, chế độ con trỏ và nền. | Con trỏ đúng trạng thái và vị trí đầu bút. Nét thử không làm thay đổi trang, thêm bước Undo hay kích hoạt tự lưu. Đóng vùng thử giải phóng tài nguyên. |
| M3 · Q36, Q46 | Đổi thông số và gọi Settings giữa nét. Lặp lại với Focus từ M5. Thử thiếu sự kiện nhấc bút, đổi thiết bị, mất focus hệ điều hành, ngắt tẩy. | Chỉ mở Settings hoặc đổi Focus sau khi nhấc bút. Nét đang viết giữ thông số ban đầu và chỉ tạo một bước Undo khi hoàn tất. Mất thiết bị kết thúc ở mẫu hợp lệ cuối. Mất focus hệ điều hành hủy thao tác dở theo Q46. |
| M4 · Q03, Q14, Q26 | Đổi sáng/tối hệ thống. Tạo, sửa HEX, nhân bản, đổi tên, xóa và nhập theme. Thử màu khó đọc và JSON chứa trường thực thi. | System theo hệ điều hành. Năm theme gốc còn nguyên. Có cảnh báo và lựa chọn chỉnh tương phản. Chỉ nhận dữ liệu màu hợp lệ. |
| M4 · Q08, Q19, Q35 | Tạo tài liệu từ các điểm vào, thêm sau trang thường và trang nhập, nhân bản, bật Always use default paper. Di chuyển ảnh nguồn rồi mở lại bản sao chỉnh sửa. | Giấy kế thừa hoặc về mặc định đúng Q19. Nhân bản giữ nội dung, khoảng dòng và ảnh nhúng. Trang cũ và nền khóa vẫn đọc được. |
| M4 · Q04, Q15, Q49 | Bật tắt Adaptive Paper khi viết, cuộn qua hai trang, đổi tab, xem ảnh thu nhỏ rồi xuất. | Đạt ma trận màu bên dưới, không đổi lịch sử chỉnh sửa khi chỉ chuyển giao diện. |
| M5 · Q09, Q20, Q27, Q44, Q45 | Ẩn, hiện và đổi thứ tự nhóm. Thử Standard, Minimal, Focus, từng vị trí điều khiển. Cố tình chọn bố cục tràn cửa sổ. | Mục thiếu chỗ vào một menu đúng thứ tự ưu tiên. Vẫn mở được Settings. Keep changes, Revert, gia hạn bằng bàn phím và tự hoàn nguyên sau 15 giây đều hoạt động. |
| M6 · Q13, Q16, Q28, Q36, Q38 | Thử ba chế độ khởi động, mở trực tiếp tệp, phục hồi mười tab gồm bản nháp, tệp khóa, tệp mất, tab trắng và tệp gây lỗi lặp. | Ưu tiên tệp được yêu cầu. Khôi phục đúng phiên chính và tab hoạt động trước. Tab nền nạp khi cần, không đảo Recent hay đổi nguồn sao lưu. Giữ bản nháp, bỏ tab trắng chưa dùng, báo tệp lỗi và cho tìm lại. |
| M6 · Q37, Q38 | Hai tiến trình sửa hai trường khác nhau rồi cùng một trường. Một cửa sổ đang viết. Đóng cửa sổ phụ sau cùng. | Giữ cả hai thay đổi độc lập. Cùng trường lấy lần ghi thành công cuối. Không đổi nét đang viết, tab, zoom hay Focus riêng. Cửa sổ phụ không chiếm phiên chính. |
| M7 · Q29, Q39, Q40 | Xuất cấu hình, dò dấu nhận diện M0. Nhập từng nhóm, thử ba cách xử lý trùng, tệp lỗi giữa chừng, hoàn tác nhập và từng mức reset. | Không lộ ghi chú, đường dẫn riêng, Recent hay thông tin sao lưu. Hiệu chỉnh thiết bị mặc định bỏ chọn. Không áp dụng dở dang. Reset và hoàn tác bảo toàn dữ liệu ngoài phạm vi. |

## M4 · Đối chiếu màu và nội dung xuất

| Bề mặt | Cách đối chiếu |
|---|---|
| Canvas, trang liền kề và ảnh thu nhỏ | So cùng trang trước và sau khi đổi chế độ, kể cả khi ảnh đã có trong cache. Adaptive Paper điều chỉnh giấy, dòng kẻ, mực và highlight. Ảnh chèn và nền ảnh nhập giữ màu gốc. |
| Vùng thử và bản sao lưu | Vùng thử theo cấu hình xem trước. Khi xem trước bản sao lưu, kiểm tra màu gốc của trang. |
| PDF, PNG, JPEG và clipboard | Viết trên giấy trắng đang hiển thị tối rồi mở kết quả bên ngoài Folio. So với bản xuất khi tắt Adaptive Paper, cùng tùy chọn nền và họa tiết. Kiểm từng tổ hợp, kể cả nền khóa. Preview phải khớp đầu ra. So nội dung hiển thị, cho phép sai số nén JPEG. |
| Bản sao chỉnh sửa | Mở trên máy có theme khác, kiểm tra màu gốc, mẫu nét, khoảng dòng và ảnh nhúng. Kiểm tra bản chia sẻ không chứa `sINK`. Đổi theme và lưu lại vẫn giữ mực cũ. |

## M8 · Kiểm chứng giao diện và phần cứng

| Nhóm Q50 | Phạm vi và tiêu chí |
|---|---|
| Hồi quy hình ảnh | Chụp cửa sổ ở 750 × 480, 1024 × 768, 1180 × 800, 1366 × 768, 1920 × 1080, 2560 × 1440 và 3840 × 2160. Kiểm System, Light, Dark, Paper, Graphite và theme cá nhân ở tỷ lệ hệ điều hành 100%, 125%, 150%, 200%. Ghi riêng kích thước logic và ảnh vật lý. |
| Bố cục | Thử tỷ lệ Folio 85%, 90%, 100%, 110%, 125%, 150% độc lập với tỷ lệ hệ điều hành. Đo quanh ngưỡng co thanh công cụ. Kiểm cả hai phía điều hướng, cỡ biểu tượng và mật độ. Không chồng, cắt điều khiển, thu chữ trái ý hoặc đổi zoom tài liệu. |
| Bàn phím và trình đọc màn hình | Dùng Tab và Shift+Tab qua mọi nhóm, phím mũi tên, Space, Enter, Esc và phím tắt theo nền tảng. Xác nhận tên, vai trò, giá trị, trạng thái và lỗi được đọc. Thử nhập số cho đường cong áp lực. Tiêu điểm luôn trong vùng thấy được. |
| Khả năng nhận diện | Đo tương phản chữ ≥ 4,5:1 và biểu tượng chức năng ≥ 3:1. Vùng thao tác ≥ 36 × 36 px, compact ≥ 32 × 32 px. Viền tiêu điểm ≥ 2 px. Kiểm dấu chọn ngoài màu, High contrast và Reduce motion. |
| Bút thật và chuột | Viết “Tiếng Việt”, kiểm dấu chấm dưới “ệ”, nét ngắn, đổi lực, tô chồng, đầu tẩy và chuyển chuột. Thử khi bút rê, chạm, nhấc, mất kết nối và sau nghỉ. Ghi rõ thiết bị, trình điều khiển và chế độ nhập. Thử cảm ứng trên thiết bị hỗ trợ. |
| Focus và nhiều màn hình | Bật F11, rê và kéo xuyên gần mép. Chỉ cú chạm chủ ý mới gọi thanh tạm. Kiểm tự ẩn sau 3 giây ngừng tương tác, không mất nét. Chuyển cửa sổ giữa màn hình khác DPI và thử ghim sidebar giữa nét. Kiểm điểm chạm trước và sau chuyển. |
| Hiệu năng | Thực hiện [quy trình Q30](PERFORMANCE.md) ở từng mốc ảnh hưởng nhập liệu hoặc render. Ghi riêng số liệu thiết bị thật và phép đo tự động. |
| Bảo trì Q31 | Rà từng commit và ca hồi quy đi kèm theo [kiến trúc](ARCHITECTURE.md). Kiểm tra [hướng phụ thuộc](../../app/tests/dependencies.cmake) tới cả thư mục con, chạy `ink_qmllint`, đối chiếu hướng dẫn sử dụng và xác nhận đường xử lý điểm bút không đọc cấu hình từ đĩa. |

## Bằng chứng và quyết định nghiệm thu

[GitHub Actions](../../.github/workflows/desktop.yml) dựng gói cho Linux x86-64 và Windows x64. Đối chiếu kết quả CTest và `--smoke-test` trong [Docker Linux](../../packaging/linux/Dockerfile) và [gói Windows](../../packaging/windows.sh) trên đúng commit ứng viên.

CTest dùng Qt offscreen và bộ dựng phần mềm. Chạy [kiểm tra GPU](../NATIVE.md#verify-the-build) trong phiên đồ họa riêng, xem xét từng ca bị bỏ qua. Trên mỗi nền tảng, thử gói đã cài và trao đổi cùng tài liệu giữa Linux và Windows. Ghi kết quả kiểm tra thủ công tách khỏi nhật ký CI.

Mỗi lần chạy ghi một dòng, kèm đường dẫn tới ảnh, log hoặc số liệu đã loại thông tin riêng.

| Mốc, Q và ca | Commit, gói, OS, Qt, thiết bị | Dữ liệu và thao tác | Kỳ vọng / thực tế | Bằng chứng | Trạng thái |
|---|---|---|---|---|---|
| M0, M8 · Q30 | Linux Release, Qt 6.12.1, Wayland | 5 cặp cùng DPR, mỗi bút 400 mẫu | CPU Pen tăng 5,280%, vượt 5%. Có khung hình cách nhau 56,834 ms. | [Kết quả](PERFORMANCE.md) | Không đạt |
| M8 · Q30, lượt E | Linux Release, Wayland 60 Hz | Viết tiếp khi xuất PDF, chuyển từ trang có 5.000 nét | 34/36 lượt có PDF đạt. Khi chạm sang trang kế sau nghỉ 2 giây, Highlighter mất 43,008 ms. | [Lượt E](PERFORMANCE.md) | Không đạt |
| M8 · Q30, lượt F | Linux Release, Hyprland và Sway | Trang dày, PDF và sao lưu, RAM | Trang dày đạt 16/16 trên desktop. Pen trượt giữa nét dưới tải kép. RSS sau đóng Settings tăng 8,492 MiB trên Sway. | [Đo lại](measurements/linux-2026-12-27-recheck.txt) | Không đạt |
| M8 · Q30, lượt G | Linux Release, Sway và Hyprland | Sau đổi biểu tượng, năm cặp mỗi môi trường | Đạt ngưỡng CPU và RAM. Viết tiếp trên tài liệu đạt 72/72 ở Sway. Desktop đạt 16/16 trang dày và 18/18 với tải kép. | [Đo lại](PERFORMANCE.md) | Đạt các ca đã đo |
| M8 · Giao diện, lượt H | Qt Quick software, 750 × 480 | So ảnh nút Done khi chuyển General sang Writing | Trước sửa, biểu tượng đặt lại màu vẽ đè nút. Sau sửa so khớp từng điểm ảnh. Xem lại ảnh ở cả 750 × 480 và 1.180 × 800. | [Kiểm thử trước và sau](measurements/linux-2026-12-27-recheck.txt) | Đạt |
| M8 · Q30, lượt H | Hyprland, 5 cặp cùng DPR | Lặp CPU, RAM, trang dày và tải kép | CPU Pen tăng 8,530%. Trang dày và tải kép đạt 34/34. | [Đo lại](PERFORMANCE.md) | Không đạt CPU |
| M8 · Q30, lượt I | Hyprland, Qt 6.12.1, 60 Hz | Thanh công cụ dùng lớp riêng, đo 7 cặp, 5 cặp cùng DPR | CPU Pen giảm 2,776%, RSS sau đóng lần 10 giảm 11,691 MiB. Đạt 21/21 nét dài, 16/16 trang dày và 18/18 khi xuất PDF cùng sao lưu. | [Nhật ký F–I](measurements/linux-2026-12-27-recheck.txt) | Đạt các ca đã đo |
| M8 · Q30, lượt I | Sway với đầu ra ảo 60 Hz | Viết tiếp, bốn preset và nghỉ 60 giây | 72/72 lượt viết tiếp trên tài liệu, 12/12 nét dài ở bốn preset, không có khung hình mới khi để yên cả lúc đóng và mở Settings. | [Nhật ký F–I](measurements/linux-2026-12-27-recheck.txt) | Đạt các ca đã đo |
| M8 · Giao diện, lượt I | Sway, OpenGL Radeon 780M | Thử đổi bút, màu, kích thước, thứ tự và trang cài đặt với cùng tiêu điểm nút Done | Lặp 3 lần đều đạt 8/8 mục QtTest, gồm khởi tạo và kết thúc. | [Nhật ký F–I](measurements/linux-2026-12-27-recheck.txt) | Đạt trong phạm vi thử |
| M1–M7 · CTest | Linux Release, Qt 6.12.1 | 23 bộ CTest ngoài màn hình, GPU chạy riêng | 23 bộ đạt, gồm kiểm thử xung đột, phiên lỗi và tương thích | [Nhật ký](measurements/linux-2026-12-27.txt) | Đạt trên Linux trong phạm vi trên |
| M8 · Q50 | Thiết bị thật và các gói còn lại | Bút, trợ năng, Windows x64 | Chưa có số đo và kiểm thử gói trên đúng mã ứng viên | — | Chưa kiểm chứng |

Chỉ đánh dấu **Đạt** khi có bằng chứng cho đúng ca và môi trường. Ghi **Không đạt** kèm bước tái hiện, hoặc **Chưa kiểm chứng** kèm lý do nếu thiếu thiết bị hay bị bỏ qua. Chỉ kết luận hoàn thành khi đủ cả tám nhóm Q50, gồm chức năng và an toàn dữ liệu ở M1–M7.
