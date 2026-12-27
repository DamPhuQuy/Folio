# Folio · Cài đặt cá nhân

**Đặc tả 1 · 50 quyết định đã chốt ngày 27/12/2026 · Chưa triển khai**

Người viết có thể mở Folio và viết ngay. Họ có thể đổi bút, màu, độ dày, thử nét và thu gọn giao diện mà vẫn mở lại đúng nội dung trên máy khác. Phạm vi gồm Linux, Windows và macOS. Giữ các cam kết trong [PRODUCT.md](../../PRODUCT.md).

Mã Q01–Q50 trong thư mục này thuộc Settings, độc lập với [đặc tả tài liệu](../documents/SPEC.md). Các quyết định dưới đây mô tả bản cần xây dựng. Các con số cho preset mới là thông số khởi điểm cần đo. [Kiến trúc](ARCHITECTURE.md) trình bày phương án kỹ thuật. [Kế hoạch](PLAN.md) ánh xạ từng quyết định tới mốc triển khai, [hiệu năng](PERFORMANCE.md) và [nghiệm thu](VERIFICATION.md).

## Một lần sử dụng

1. Mở một ghi chú cũ, vào Settings bằng `Ctrl+,`, tìm “độ dày” và thử viết “Tiếng Việt”. Đổi màu và lực nhấn trong vùng thử. Đóng Settings. Tài liệu, danh sách Undo và bản phát lại vẫn như trước.
2. Chuyển sang Dark và Adaptive Paper. Mực tối dễ đọc trên màn hình tối. Viết thêm một dòng, chuyển sang bút tô sáng rồi quay lại bút cũ. Mỗi bút giữ màu và độ dày riêng.
3. Chọn Export. Bản xem trước và PDF dùng màu thật của trang theo tùy chọn xuất. Người nhận bản `.folio` thấy nét mới đúng hình dạng ngay cả khi dùng preset khác.

## Phạm vi cá nhân hóa

**Q01 · Một cửa sổ Settings.** Mở cùng một cửa sổ từ menu tên tài liệu, nút trong thư viện hoặc `Ctrl+,`. Giữ thanh viết gọn. Sáu mục gồm General (khởi động), Appearance (giao diện và bố cục), Writing (công cụ và cảm giác viết), Cursor (con trỏ), Paper (giấy mặc định), Storage & Recovery (lưu trữ, lịch sử, sao lưu và phục hồi hiện có).

**Q02 · Phạm vi lưu.** Lưu cục bộ theo tài khoản hệ điều hành trên từng máy, dùng lại qua các phiên. Người nhận tài liệu dùng thiết lập của họ. Chỉ những thay đổi nội dung thực sự mới được ghi vào tài liệu.

**Q03 · Giao diện.** Có System (theo hệ điều hành), Light (sáng), Dark (tối), Paper (trắng ngà) và Graphite (xám than). Chọn màu nhấn độc lập. Đổi giao diện vẫn giữ giấy và mực gốc.

**Q04 · Cách xem giấy.** Original Paper hiển thị màu gốc. Adaptive Paper điều chỉnh màu hiển thị theo giao diện. Người dùng có thể dùng Dark với giấy trắng. Xem Q15 và Q49 để phân biệt màu hiển thị với màu xuất.

**Q05 · Kiểu con trỏ.** Tùy chỉnh riêng từng công cụ với Default, Dot, Ring, Crosshair, Brush outline hoặc Hidden. Brush outline mô tả phạm vi đầu bút. Cho phép chỉnh kích thước, màu, độ trong suốt và hành vi khi chạm hoặc rê.

**Q06 · Công cụ.** Đặt bút mặc định, màu, độ dày và ba màu truy cập nhanh cho từng bút. Chỉnh độ đậm Highlighter, cỡ tẩy, chế độ Whole stroke hoặc Segment, vùng chọn Box hoặc Lasso. Có lựa chọn nhớ công cụ gần nhất. Giữ nút mở bảng màu đầy đủ và màu tùy chỉnh.

**Q07 · Writing → Advanced.** Chỉnh độ nhạy lực, làm mượt, ngưỡng lực thấp và độ thuôn hai đầu nét. Mặc định giữ cảm giác viết hiện tại. Kiểm tra giới hạn trước khi áp dụng và đo theo Q30.

**Q08 · Giấy mặc định.** Chọn khổ, hướng, màu nền, kiểu giấy, khoảng cách dòng và lề cho trang mới. Tài liệu cũ giữ thiết lập của từng trang, kể cả khi tệp cũ chỉ lưu một phần thông số.

**Q09 · Không gian viết.** Chỉnh tỷ lệ giao diện, cỡ biểu tượng, nhóm công cụ, vị trí điều hướng trang và chế độ tập trung. Bút, màu và độ dày nằm cạnh nhau ở bố cục mặc định.

**Q10 · Xem thử và hoàn nguyên.** Phản hồi ngay khi chỉnh, có vùng thử bút, khôi phục theo nhóm hoặc toàn bộ tùy chỉnh cá nhân. Khôi phục luôn giữ tài liệu và cấu hình sao lưu.

## Hành vi khi sử dụng

**Q11 · Điều hướng.** Danh mục và tìm kiếm ở trái, nội dung cuộn độc lập ở phải. Nhớ mục mở gần nhất. Khi cửa sổ hẹp, thu gọn danh mục và giữ đường quay lại. Các nút đóng, xác nhận và hoàn nguyên phải dùng được ở 750 × 480.

**Q12 · Tự lưu thiết lập.** Theme, màu và cursor cập nhật ngay khi an toàn. Thông số viết áp dụng từ nét tiếp theo, giấy mặc định từ trang mới. Tỷ lệ giao diện có xem thử và hoàn nguyên. Chỉ yêu cầu xác nhận cho thao tác có nguy cơ ảnh hưởng dữ liệu hoặc làm mất khả năng điều khiển. Q45–Q48 quy định các ngoại lệ.

**Q13 · Khởi động.** Chọn Continue last document (mặc định), New blank document hoặc Restore previous session. Cả ba giữ khả năng phục hồi bản nháp sau sự cố. Yêu cầu mở tệp trực tiếp được ưu tiên.

**Q14 · Màu tùy chỉnh.** Chỉnh riêng màu nhấn, nền quanh giấy, thanh công cụ và sidebar bằng mã HEX hoặc bảng chọn. Chữ và biểu tượng tự chọn màu tương phản. Vùng chọn theo màu nhấn. Cho phép lưu theme cá nhân và khôi phục màu gốc.

**Q15 · Adaptive Paper.** Trên giao diện tối, làm tối giấy trắng và giảm độ sáng dòng kẻ. Hiển thị mực đen hoặc xanh đậm bằng màu sáng dễ đọc. Giữ sắc của mực màu, chỉ điều chỉnh độ sáng khi cần. Giữ chữ đọc được qua lớp tô sáng. Ảnh chèn và trang nhập dưới dạng ảnh giữ nguyên. Màu mực tự động lấy theo giấy thật để tránh lưu mực trắng lên giấy trắng. Màu người dùng chọn rõ ràng được lưu đúng giá trị đã chọn.

**Q16 · Ghi nhớ công cụ.** Remember last used (mặc định) khởi tạo từ công cụ và màu, độ dày gần nhất của từng bút. Always use defaults khởi tạo tài liệu mới từ Settings. Khi chuyển tab, khôi phục trạng thái riêng của tab. Q36 quy định cách chủ động thay đổi các tab đang mở.

**Q17 · Cảm giác viết.** Chọn Natural, Responsive, Smooth hoặc Custom riêng cho từng bút. Giữ được dấu chấm, dấu tiếng Việt, nét ngắn và đường cong. Đổi preset chỉ ảnh hưởng nét mới. Không dựng lại hình học của nét đã lưu.

**Q18 · Chuột và stylus.** Cấu hình độc lập theo thiết bị và công cụ. Mặc định chuột hiện vòng tròn khi rê và khi viết. Stylus hiện vòng tròn khi rê, ẩn khi chạm với Calligraphy và Pen. Highlighter hiển thị cỡ đầu bút, tẩy hiển thị phạm vi xóa. Hỗ trợ cỡ cố định theo màn hình hoặc thay đổi theo zoom.

**Q19 · Tạo và nhân bản trang.**

| Thao tác | Giấy và nội dung |
| --- | --- |
| Tạo tài liệu, kể cả từ thư mục | Dùng giấy mặc định trong Settings |
| Thêm trang | Kế thừa giấy của trang hiện tại, trang mới chưa có nét |
| Thêm sau trang nhập dạng ảnh hoặc bật Always use default paper | Dùng giấy mặc định, không sao chép ảnh có thể chứa nội dung |
| Nhân bản | Sao chép giấy và nội dung đầy đủ như hiện tại |
| Mở tệp cũ | Đọc theo quy tắc của định dạng gốc |

**Q20 · Chế độ làm việc.** Standard giữ bố cục hiện tại. Minimal hiện bút, màu, độ dày, tẩy, Undo và Redo. Focus chỉ giữ trang và điểm gọi công cụ. Chọn chế độ khởi động. Trong Standard và Minimal cho phép ẩn, hiện, sắp xếp nhóm và khôi phục bố cục. Luôn có cách mở Settings. Dùng `F11` để bật hoặc tắt Focus, `Esc` để thoát khi đã xử lý các lớp tạm.

## Thông số và giới hạn

**Q21 · Khoảng điều chỉnh.** Dùng thanh trượt trên thanh công cụ và cho phép nhập số chính xác trong Settings. Đơn vị mm theo quy ước tọa độ trang của Folio. Phải kiểm tra cả chất lượng nét và tốc độ ở hai đầu mỗi khoảng.

| Thông số | Tối thiểu | Mặc định | Tối đa | Bước |
| --- | ---: | ---: | ---: | ---: |
| Calligraphy | 0,1 mm | 0,6 mm | 4 mm | 0,1 mm |
| Pen | 0,1 mm | 0,6 mm | 4 mm | 0,1 mm |
| Highlighter | 1 mm | 4 mm | 20 mm | 0,5 mm |
| Độ đậm Highlighter | 5% | 24% | 80% | 1 điểm phần trăm |
| Đường kính tẩy | 1 mm | 4 mm | 30 mm | 0,5 mm |

**Q22 · Preset khởi điểm để đo.** Natural là đối chứng. Responsive ưu tiên nét nhanh, Smooth ưu tiên đường dài. Custom cho phép tinh chỉnh. Hằng số làm mượt và thời gian ổn định là tham số của thuật toán, tách biệt với độ trễ đo tới khung hình.

| Thông số | Responsive | Natural | Smooth |
| --- | ---: | ---: | ---: |
| Làm mượt | 3 ms | 9 ms | 15 ms |
| Mực cách điểm bút tối đa | 2 px trang | 4 px trang | 6 px trang |
| Ổn định khi dừng | 8 ms | 18 ms | 25 ms |
| Độ nhạy lực | 100% | 100% | 100% |

**Q23 · Pressure Curve.** Soft cho nét dày hơn khi chạm nhẹ, Linear theo mặc định, Firm cần nhấn mạnh hơn, Custom cho sửa đường cong. Minimum pressure 0–20%, độ nhạy 25–200%, độ thuôn đầu và cuối nét 0–100%. Mặc định Calligraphy phản hồi lực. Pen giữ độ dày cố định tới khi người dùng bật phản hồi lực. Mọi mức đều tiếp nhận điểm chạm đầu hợp lệ, kể cả chấm đơn.

**Q24 · Vùng thử.** Dùng bộ máy nhận và dựng nét của Folio cho chuột, stylus, bút tô sáng và tẩy. Có Clear, xem tác động của thiết lập ngay, tách biệt với tài liệu, Undo, Replay và Autosave. Giải phóng tài nguyên thử khi đóng Settings.

**Q25 · Chi tiết cursor.** Cỡ cố định 4–64 px, viền 1–4 px, độ trong suốt 10–100%. Chọn Auto, màu mực hoặc màu riêng. Viền tương phản có Auto, On, Off. Adaptive Contrast giúp nhận diện trên vùng sáng, tối và ảnh. Chọn độc lập hiện hoặc ẩn khi rê và khi chạm. Ưu tiên cursor Qt và tái dùng hình đã dựng. Kích thước hiển thị không đổi phạm vi xóa thật.

**Q26 · Theme cá nhân.** Tạo từ theme có sẵn, đặt tên, đổi tên, nhân bản, xóa, khôi phục và nhập hoặc xuất JSON. Bảo toàn năm theme tích hợp. Tệp theme chỉ chứa dữ liệu khai báo màu và nhận dạng, không thực thi mã. Xem trước và cảnh báo tương phản theo Q43.

**Q27 · Tỷ lệ và chỗ trống.** Có các mức 85%, 90%, 100%, 110%, 125%, 150%. Biểu tượng Small, Medium, Large. Mật độ Compact hoặc Comfortable. Điều hướng trang trái hoặc phải. Tab Auto, Always hoặc Hidden. Tỷ lệ giao diện độc lập với zoom trang.

Khi thiếu chỗ, giữ các nhóm đang bật theo thứ tự ưu tiên sau. Đưa phần còn lại vào một menu mở rộng. Phân biệt công cụ chủ động ẩn với công cụ tạm thiếu chỗ.

1. Bút, màu và độ dày.
2. Tẩy, Undo và Redo.
3. Lưu tài liệu.
4. Chọn vùng, thước và chèn nội dung.
5. Replay và các thao tác ít dùng.

**Q28 · Khôi phục phiên.** Nhớ danh sách và thứ tự tab, tab hiện hành, trang, vị trí cuộn, zoom, bút, màu, độ dày, sidebar và chế độ giao diện. Nạp đầy đủ tab hiện hành, chỉ nạp nội dung tab nền khi được chọn. Có thao tác tìm lại hoặc loại tệp thiếu. Giữ cơ chế cứu dữ liệu hiện hành, loại lịch sử Undo và Replay chưa lưu khỏi phiên khôi phục.

**Q29 · Cấu hình mang sang máy khác.** Cho phép xuất theme cá nhân, thiết lập bút và Pressure Curve, cursor, bố cục, giấy mặc định và phím tắt tùy chỉnh nếu có. Loại đường dẫn, danh sách gần đây, dữ liệu ghi chú, phiên làm việc và cấu hình sao lưu. Kiểm tra trước khi nhập, giữ bản hợp lệ trước đó. Q39 hướng dẫn xử lý xung đột, Q40 quy định reset.

**Q30 · Hiệu năng.** Ở 60 Hz, viết được trong 1 giây từ khởi chạy. P99 khi viết và từng lần chạm đầu sau nghỉ 1, 2, 5 giây đều ≤ 33,3 ms. Khoảng cập nhật lớn nhất ≤ 50 ms. CPU viết ở Natural tăng tối đa 5% so với đối chứng. Khi rảnh không cập nhật giao diện liên tục.

RAM tăng tối đa 5 MiB khi Settings đóng và 30 MiB khi mở. Ngân sách bộ đệm trang cộng ảnh thu nhỏ là 256 MiB, Undo/Redo có 256 MiB riêng. Chỉ khởi tạo thành phần nặng khi cần. Tránh đọc tệp và tạo lại cursor theo từng điểm bút hoặc dựng lại cả giao diện khi đổi một thuộc tính. Xem [quy trình đo](PERFORMANCE.md) cho từng nền tảng, preset và tải nền.

## Lưu trữ, tương thích và phục hồi

**Q31 · Trách nhiệm.** Settings là miền riêng. QML thể hiện giao diện và thao tác. C++ kiểm tra, áp dụng và lưu giá trị. Canvas nhận đúng thông số cần vẽ. Mỗi tệp có một trách nhiệm. Dùng quyền sở hữu cha–con Qt, RAII và con trỏ thông minh phù hợp. Chỉ tách mô-đun khi có nơi dùng thực tế.

**Q32 · Dữ liệu tách riêng.** Cấu hình cá nhân có phiên bản giữ giao diện, bố cục, bút, cursor và giấy mặc định. Theme tự tạo có tệp JSON riêng. Phiên và trạng thái tab thuộc máy hiện hành. Recent, Favorites, thư mục ghim và sao lưu tiếp tục dùng QSettings. Nét, ảnh và giấy thực tế thuộc `.folio`. Có thể tạo lại dữ liệu đệm và ảnh thu nhỏ.

**Q33 · Lần chạy đầu.** Máy đã dùng Folio giữ Light hiện tại. Cài mới dùng System. Cả hai bắt đầu với Original Paper, Standard, Natural, cursor mặc định, tỷ lệ 100% và Continue last document. Giữ nguyên lựa chọn lưu trữ khi nâng cấp. Người dùng có thể viết ngay, không phải hoàn tất hướng dẫn.

**Q34 · Phiên bản.** `schemaVersion` của cấu hình độc lập với phiên bản ứng dụng và định dạng tài liệu. Dùng mặc định cho trường thiếu. Xử lý riêng trường lỗi, kiểm tra sau chuyển đổi, giữ bản hợp lệ gần nhất và bảo toàn cấu hình của phiên bản mới hơn. Cá nhân hóa thông thường không đổi phiên bản `.folio`.

**Q35 · Tương thích nội dung.** Lưu hình học hoàn tất, màu và độ đậm thực tế của nét. Đường cong lực và làm mượt chỉ tham gia khi tạo nét. Trang mới ghi rõ giấy đã chọn, nhúng nền ảnh tùy chỉnh, giữ khoảng cách dòng qua bản sao chỉnh sửa. Với định dạng chưa hỗ trợ đầy đủ, phải có cách hiển thị tương thích hoặc mở bảo vệ. Không tự ghi lại tệp cũ khi đổi Settings.

**Q36 · Thứ tự ưu tiên.** Thông số đã chốt khi chạm bút → lựa chọn trực tiếp trên thanh công cụ → trạng thái tab → mặc định cá nhân → mặc định Folio. Một nét đang viết ở 0,6 mm giữ thiết lập này đến khi nhấc bút dù mặc định đổi sang 1,2 mm. Có lệnh **Apply defaults to open tabs** để chủ động thay lựa chọn của tab đang mở.

**Q37 · Nhiều cửa sổ.** Đồng bộ theo thuộc tính. Giữ cả hai thay đổi ở hai trường khác nhau. Với cùng trường, lần lưu thành công sau cùng thắng. Giao diện và màu cập nhật tự động, cursor chờ nhấc bút, thông số viết theo Q36, bố cục chờ thao tác kết thúc. Tab hiện hành, Focus, vị trí trang và zoom độc lập giữa các cửa sổ.

**Q38 · Phiên chính.** Khôi phục cửa sổ chính dùng gần nhất. Mở trực tiếp tệp ở cửa sổ phụ không thay phiên chính. Bỏ qua tab trắng chưa từng có nội dung, mở tệp bị khóa ở chế độ chỉ đọc. Việc phục hồi tab nền không đổi Recent hay phạm vi sao lưu. Tạm bỏ qua và báo tên tài liệu liên tục gây lỗi khởi động để người dùng có thể xử lý.

**Q39 · Nhập có lựa chọn.** Kiểm tra toàn bộ tệp, hiển thị trước nhóm và xung đột. Chọn độc lập Appearance, theme cá nhân, Writing, Cursor, Paper, bố cục và hiệu chỉnh thiết bị. Mặc định bỏ chọn hiệu chỉnh khi chuyển máy. Có thể giữ, thay thế hoặc nhập thành bản sao với mục có thể nhân bản. Theme trùng tên mặc định tạo bản sao. Nhập thất bại giữ nguyên cấu hình cũ. Cho phép hoàn tác lần nhập gần nhất.

**Q40 · Khởi động an toàn và reset.** `folio --safe-mode` dùng giao diện mặc định, Natural và cursor mặc định. Bỏ qua theme cá nhân, bố cục tùy chỉnh và danh sách tab trước. Mở được Settings mà vẫn giữ cấu hình lỗi. Có thể phục hồi bản hợp lệ gần nhất, đặt lại Appearance, Layout, Writing, Cursor, từng nhóm cá nhân hoặc toàn bộ. Mọi thao tác bảo toàn tài liệu, nháp, lịch sử phiên bản, sao lưu và đường dẫn đang lưu.

## Tương tác và nghiệm thu

**Q41 · Tìm kiếm.** Một ô chung tìm theo tên, mô tả, từ khóa và từ đồng nghĩa tiếng Việt, tiếng Anh. Bỏ qua hoa thường và dấu. “độ dày”, “do day”, “width” và “thickness” cùng tìm được độ dày bút. Chọn kết quả chuyển tới và làm nổi bật thiết lập trong thời gian ngắn. Cho xem các giá trị khác mặc định.

**Q42 · Bàn phím.** Trên macOS dùng Command cho tổ hợp tương ứng. Giữ bộ phím tắt cố định trong phiên bản đầu. Khi nhập liệu, tìm kiếm hoặc sửa số, các chữ `E H S P T L R O` không được kích hoạt công cụ viết.

| Phím | Tác dụng |
| --- | --- |
| `Ctrl+,` | Mở Settings |
| `Ctrl+F` | Khi Settings đang mở, chuyển tiêu điểm vào ô tìm kiếm |
| `Tab`, `Shift+Tab` | Di chuyển tới, lui và cuộn để lộ mục nhận focus |
| `↑`, `↓`, `←`, `→` | Chọn mục hoặc chỉnh thanh trượt theo phương tương ứng |
| `Space`, `Enter` | Bật hoặc tắt, xác nhận thao tác hiện tại |
| `Esc` | Đóng một lớp đang hoạt động, trả focus về nơi gọi, thoát Focus khi hết thao tác tạm |
| `F11` | Bật hoặc tắt Focus |

**Q43 · Khả năng tiếp cận.** Chữ thường có tỷ lệ tương phản tối thiểu 4,5:1, biểu tượng chức năng 3:1. Mục tiêu chạm tối thiểu 36 × 36 px, Compact 32 × 32 px. Viền focus tối thiểu 2 px. Kết hợp hình dạng và màu để chỉ trạng thái. Cho chỉnh slider bằng bàn phím, hiển thị giá trị số, cho nhập điểm Pressure Curve thay vì kéo. Có High contrast, Reduce motion, tên và mô tả cho trình đọc màn hình. Cảnh báo theme cá nhân khó đọc và cho phép tự điều chỉnh.

**Q44 · Focus bằng bút.** Điểm điều khiển nhỏ ở mép dưới ngoài vùng viết, chọn trái, giữa hoặc phải. Chạm để hiện công cụ. Tự ẩn sau 3 giây không tương tác với thanh công cụ. Rê bút qua không mở, kéo nét qua không bị chiếm. Giữ phím tắt và tự lưu.

**Q45 · Bố cục an toàn.** Khi thay đổi tỷ lệ hoặc bố cục có nguy cơ vượt cửa sổ, luôn hiện **Keep changes** và **Revert** trong tầm nhìn. Tự hoàn nguyên sau 15 giây nếu chưa xác nhận, cho gia hạn bằng bàn phím. Tính lại bố cục khi đổi màn hình hoặc DPI, giữ mức zoom người dùng chọn và cỡ chữ. Dùng Q27 khi chật.

**Q46 · Giữa nét.** Hoãn đổi theme, cursor, bố cục, Focus và mở Settings đến khi nhấc bút. Thay đổi bút, độ dày, preset dành cho nét tiếp theo. Tiếp tục hoãn tự lưu khi đang viết. Khi stylus mất kết nối, kết thúc tại điểm hợp lệ cuối. Khi hệ điều hành làm cửa sổ mất focus, giữ quy tắc hủy thao tác dở hiện tại. Tránh nối nét, nhảy tọa độ, mất chấm hoặc thêm bước Undo ngoài ý muốn.

**Q47 · Phản hồi lỗi.** Báo thành công ngắn cho thao tác như nhập theme. Không báo thành công mỗi lần kéo slider hay đổi màu. Nếu ghi cấu hình lỗi, giữ lựa chọn hợp lệ trong bộ nhớ, hiện rõ “chưa lưu” kèm Retry và khôi phục, bảo toàn bản tốt trên đĩa. Dùng hộp thoại yêu cầu xử lý khi có nguy cơ mất dữ liệu đang viết.

**Q48 · Sao lưu đang chạy.** Lượt đã bắt đầu dùng đích và chính sách ban đầu. Đích hoặc lịch mới áp dụng từ lượt sau. Chỉ ghi nhận xác minh cho đúng đích. Khi ngắt ổ ngoài, báo lỗi không chặn viết và thử lại theo lịch. Đổi màu hay bút không khởi động lại tác vụ.

**Q49 · Màu hiển thị và đầu ra.** Chuyển Light/Dark giữ nguyên tài liệu, lịch sử Undo và trạng thái đã lưu.

| Nơi sử dụng | Nguồn màu |
| --- | --- |
| Canvas, trang liền kề, ảnh thu nhỏ trang, Replay của phiên hiện tại | Chế độ giấy đang chọn, kể cả Adaptive Paper |
| Vùng thử bút | Thiết lập đang xem trước |
| GIF đã lưu, xem trước bản sao lưu, Copy page as picture | Màu gốc |
| Export preview | Khớp đầu ra đã chọn, kể cả lựa chọn nền và dòng kẻ |
| PDF, PNG, JPEG | Màu gốc theo tùy chọn xuất |
| Share editable copy | Dữ liệu gốc theo quy tắc chia sẻ sạch, không kèm tùy chỉnh cá nhân |

**Q50 · Điều kiện hoàn thành.** Phải có bằng chứng cho tám nhóm trong [ma trận nghiệm thu](VERIFICATION.md) gồm chức năng, giao diện, khả năng tiếp cận, hiệu năng, an toàn dữ liệu, thiết bị thật, đa nền tảng và khả năng bảo trì. Mỗi thay đổi nghiệp vụ đi kèm kiểm thử, commit riêng theo trách nhiệm và tài liệu cập nhật. Thiếu bằng chứng được ghi là chưa kiểm chứng.
