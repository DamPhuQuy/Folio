# Folio v0.4.0 · Chỉnh sửa ghi chú viết tay

**Đã thống nhất 43 quyết định qua năm vòng.** Bản ổn định dùng để đối chiếu là [v0.3.1](https://github.com/DamPhuQuy/Folio/tree/219e9f316d12118eb3f6d3ebf92acaff2542f617). Tài liệu này mô tả hành vi cần xây dựng. Trạng thái triển khai và bằng chứng kiểm thử được theo dõi trong [kế hoạch](PLAN.md) và [ma trận nghiệm thu](VERIFICATION.md).

**Một thao tác xuyên suốt.** Người viết giữ nút Lasso để khoanh một sơ đồ, nhấc bút rồi thả nút. Chọn Copy, chuyển sang sổ khác, chạm Paste và chạm vào vị trí muốn đặt. Tại đó có thể tẩy riêng một nét, xoay mũi tên và gõ chú thích tiếng Việt. Đóng sổ, mở lại bằng v0.3.1, sơ đồ vẫn sửa được và chú thích vẫn đủ chữ. Khi dán sang ứng dụng khác, người nhận chỉ thấy ảnh của phần được phép hiển thị.

Các mã Q dưới đây thuộc riêng đợt chỉnh sửa v0.4.0. [Tài liệu](../documents/SPEC.md), [Settings](../settings/SPEC.md) và [định dạng tệp](../FORMAT.md) tiếp tục quy định hành vi hiện có.

## Vòng 1 · Định hướng và phạm vi

**Q01 · Viết tay trước.** Ưu tiên ghi nhanh, chỉnh sửa từng nét và dùng lại ghi chú trên máy cá nhân. Duy trì chất lượng thư pháp, tô sáng, độ bám đầu bút và khả năng làm việc bằng chuột, bàn phím trên Linux và Windows. Dùng OpenGL cho kết xuất đồ họa tăng tốc.

**Q02 · Lộ trình.** Chia công việc thành ba đợt. Kế hoạch triển khai và nghiệm thu lần này chỉ áp dụng cho v0.4.0.

| Phiên bản | Phạm vi đã chọn |
| --- | --- |
| v0.4.0 | Copy, Cut, Paste vùng chọn, xoay, nút bút vật lý và khung văn bản |
| v0.5.0 | Dấu trang, mục lục, tìm kiếm chữ đã gõ và lớp nội dung |
| v0.6.0 | Nhập PDF, chia sẻ riêng các trang có thể chỉnh sửa và phục hồi cả sổ |

**Q03 · Tương thích.** Ưu tiên giữ schema 1 của `.folio`. Người dùng v0.3.1 cần mở và sửa được tệp tạo ở v0.4.0. Chỉ cân nhắc đổi định dạng khi có lý do kỹ thuật đã kiểm chứng. Giới hạn đã chấp nhận khi sửa chữ bằng bản cũ nằm ở Q21.

## Vòng 2 · Hành vi của công cụ

**Q04 · Chọn và dùng lại một phần trang.** Box và Lasso cho phép sao chép hoặc cắt một nhóm gồm nét viết, nét tô sáng, hình học, ảnh và chữ. Dán trong cùng trang, sang trang khác hoặc giữa các tab. Bản dán độc lập với bản gốc, giữ thứ tự hiển thị, vị trí tương đối, màu, độ đậm, độ dày và lực nhấn đã lưu. Mỗi đối tượng vẫn chỉnh sửa được theo loại của nó.

**Q05 · Hai dạng dữ liệu khi sao chép.** Trong cùng phiên Folio, bản có thể chỉnh sửa của vùng chọn chỉ nằm trong RAM. Clipboard hệ thống nhận PNG theo Q15. Khi ứng dụng khác thay clipboard, Folio phải tôn trọng nội dung mới. Ảnh thông thường vẫn dán được. Lệnh Copy page as picture tiếp tục sao chép ảnh cả trang.

**Q06 · Đặt bản dán.** `Ctrl+V` đặt nội dung ở giữa phần trang đang thấy. Dùng nút Paste bằng bút thì chạm một lần lên trang để đặt. Sau khi dán, cả nhóm được chọn để kéo ngay. Quy tắc vừa trang ở Q16.

**Q07 · Đối tượng xoay được.** Xoay cả nhóm nét viết, nét tô sáng và hình học quanh tâm chung. Khi vùng chọn chứa chữ hoặc ảnh, vô hiệu hóa xoay cho cả nhóm. Giữ nguyên khả năng sửa từng đối tượng.

**Q08 · Góc xoay.** Kéo tay cầm để xoay tự do 360°, hiện góc trong lúc kéo. Giữ `Shift` để căn theo bước 15°. Có hai nút xoay nhanh 90° sang trái và phải.

**Q09 · Gán nút bút.** Mỗi nút bên thân bút có thể dùng để tẩy, chọn Lasso, kéo trang, Undo, Redo, chuyển bút hoặc tắt chức năng. Mặc định nút thứ nhất dùng tẩy và nút thứ hai dùng Lasso nếu thiết bị cung cấp hai nút.

**Q10 · Giữ hoặc chuyển chế độ.** Với công cụ tạm thời, mặc định giữ nút để dùng và thả để trở về công cụ cũ. Có thể chọn nhấn một lần để chuyển, nhấn lần nữa để trở về. Thay đổi giữa nét chỉ có hiệu lực từ nét kế tiếp. Riêng Lasso và lệnh Undo, Redo tuân theo Q18–Q19.

**Q11 · Tạo khung chữ.** Chạm để gõ với chiều rộng tự động hoặc kéo một vùng để đặt chiều rộng cố định. Chữ tự xuống dòng và khung tăng chiều cao theo nội dung. Kéo cạnh khung để dàn lại chữ, giữ cỡ chữ và các chỗ xuống dòng do người viết chủ động nhập.

## Vòng 3 · Tình huống biên và bảo vệ dữ liệu

**Q12 · Cắt an toàn.** Cut xóa ngay ở nguồn sau khi sao chép thành công và bảo đảm ghi được bước Undo. Nếu một trong hai điều kiện thất bại, giữ nguyên nguồn. Nếu Paste thất bại, giữ nguyên đích và có nút quay lại trang nguồn để khôi phục mà không hoàn tác nhầm chỉnh sửa xen giữa. Tự lưu có thể hoàn tất trước khi dán. Ca ngắt tiến trình ở Q34 phải kiểm tra khả năng cứu nội dung nguồn trong khoảng này, kể cả khi Undo của phiên đã mất.

**Q13 · Hoàn tác.** Lịch sử thuộc từng tài liệu và dùng xuyên trang trong phiên. Copy không tạo bước. Mỗi lần Cut, Paste, xoay hoặc đổi kích thước hoàn chỉnh tạo đúng một bước, bất kể số đối tượng hoặc số lần cập nhật xem trước. Hủy thao tác không thêm bước. Trong cùng sổ, nếu không có chỉnh sửa xen giữa, Undo lần đầu gỡ bản dán và lần hai trả nội dung về nguồn. Khác sổ, hoàn tác Cut tại sổ nguồn và Paste tại sổ đích.

**Q14 · Chỉ đọc.** Cho phép Box, Lasso và Copy. Khóa mọi thao tác sửa, gồm Cut, Paste, di chuyển, xóa, xoay và đổi kích thước. Áp dụng như nhau cho bút, chuột và phím tắt.

**Q15 · Ảnh đưa ra ngoài.** PNG có nền trong suốt, chỉ chứa phần nhìn thấy của các đối tượng đã chọn. Đối tượng che khuất vẫn phải được tính khi dựng ảnh kể cả khi nằm ngoài vùng chọn. Không để lộ phần bị che qua kênh màu dưới điểm ảnh trong suốt, dữ liệu đối tượng, lịch sử hoặc siêu dữ liệu riêng tư. Bản nội bộ giữ các đối tượng đã chọn nên người sửa có thể di chuyển vật che.

**Q16 · Dán sang giấy nhỏ hơn.** Giữ nguyên kích thước nếu nhóm vừa trang. Khi cần, thu nhỏ đồng đều, đặt trọn nhóm trong trang và báo ngắn tỷ lệ đã áp dụng. Nếu một đối tượng vượt giới hạn kỹ thuật, hủy toàn bộ lần dán. Không bỏ riêng đối tượng lỗi.

**Q17 · Xoay sát mép.** Tự dịch nhóm vừa đủ vào trang, giữ nguyên kích thước. Nếu vẫn không vừa, báo rõ góc không hợp lệ và cho quay lại góc trước đó. `Esc` hủy lượt xoay và trả cả góc lẫn vị trí ban đầu.

**Q18 · Thả nút Lasso.** Sau khi khoanh xong, thả nút vẫn giữ vùng chọn để kéo, xoay hoặc sao chép. Chạm ra ngoài để kết thúc và trở về bút trước đó. Dùng Lasso tạm thời phải giữ lựa chọn Box hoặc Lasso đã lưu.

**Q19 · Undo và Redo trên thân bút.** Chỉ nhận khi đầu bút đã rời mặt viết. Bỏ qua lần nhấn giữa nét. Mỗi lần nhấn thực hiện một bước, giữ nút không lặp lệnh.

**Q20 · Tràn khung.** Khi văn bản vượt chiều cao trang hoặc giới hạn lưu trữ, chỉ rõ lý do, giữ đủ nội dung đang nhập để người viết chỉnh tiếp. Không cắt chữ, tự giảm cỡ chữ hoặc tạo trang mới.

**Q21 · Chỉnh chữ qua bản cũ.** Lưu đủ thông tin xuống dòng để v0.3.1 hiển thị được. Khi mở lại ở v0.4.0, ưu tiên văn bản thực tế đã sửa. Nếu thông tin dàn dòng cũ đã mất hoặc không còn khớp, có thể coi các chỗ xuống dòng ấy là ngắt thủ công. Không khôi phục chữ người dùng đã xóa.

**Q22 · Vùng chọn rất lớn.** Khi GPU không theo kịp, cho phép giảm chi tiết bản xem trước trong lúc kéo hoặc xoay. Khi thả, khôi phục đầy đủ chất lượng và giữ nguyên dữ liệu nét gốc ngoài phép biến đổi đã chọn. Đo riêng thời gian đến khung hình hoàn chỉnh.

## Vòng 4 · Giao diện và cài đặt

**Q23 · Thanh công cụ vùng chọn.** Khi chọn xong, hiện Copy, Cut, thu nhỏ, phóng to, xoay trái, xoay phải và Delete cạnh nhóm. Dùng được trong Standard, Minimal và Focus, kể cả khi thanh chính ẩn. Tự tránh mép cửa sổ và tay cầm xoay. Tạm ẩn khi kéo hoặc xoay. Giữ vùng chạm và điều hướng bàn phím theo [quy tắc giao diện](../settings/SPEC.md).

**Q24 · Paste bằng bút.** Sau khi Copy hoặc Cut trong Folio, hiện nút Paste tạm ở mép vùng viết để tiếp tục sau khi đổi trang hoặc tab. Chạm nút để vào chế độ đặt nội dung theo Q06. Lệnh Paste vẫn có trong Insert. Nút tạm phải phản ánh đúng nội dung clipboard hiện hành.

**Q25 · Tay cầm xoay.** Dùng cách kéo tương tự thước. Giữ kích thước vùng chạm ổn định trên màn hình khi zoom và tự chuyển vị trí nếu tay cầm sắp ra ngoài. Hiện góc khi xoay. Người chỉ dùng bút vẫn có cách bật căn 15° và xoay nhanh ±90°.

**Q26 · Phím tắt.** Khi nhập văn bản, tìm kiếm, sửa số hoặc ghép dấu, ưu tiên xử lý của ô nhập và bộ gõ. Giữ các phím đang dùng, bao gồm `R` cho hình chữ nhật. Mỗi lần bấm `Esc` xử lý một lớp thao tác đang hoạt động trước khi thoát Focus.

| Phím | Tác dụng |
| --- | --- |
| `Ctrl+C`, `Ctrl+X`, `Ctrl+V` | Sao chép, cắt vùng chọn, dán vào giữa vùng nhìn thấy |
| `Ctrl+R`, `Ctrl+Shift+R` | Xoay phải, trái 90° |
| `Shift` khi kéo xoay | Căn theo bước 15° |
| `Delete`, `Backspace` | Xóa vùng chọn |
| `Esc` | Hủy thao tác hiện tại |
| `Ctrl+Enter` | Xác nhận nhập văn bản |

**Q27 · Gõ trực tiếp trên giấy.** Nhập và sửa ngay tại vị trí đặt chữ. Thanh nhỏ cạnh khung có cỡ chữ, đậm, nghiêng, gạch chân, màu và xác nhận. Bố cục, dấu tiếng Việt và vị trí con trỏ phải bám theo nội dung khi cuộn hoặc đổi zoom.

**Q28 · Chiều rộng khung.** Khi tạo bằng một lần chạm, khung rộng theo nội dung tới mép phải của trang rồi tự xuống dòng. Kéo cạnh khung đổi chiều rộng và dàn lại chữ. Nút − và + của vùng chọn vẫn co giãn cả đối tượng, gồm cả cỡ chữ.

**Q29 · Settings → Writing → Pen buttons.** Một cấu hình chung cho các bút vật lý của người dùng trên máy, độc lập với tệp và tab. Từng nút có chức năng và chế độ phù hợp theo Q09–Q10. Khôi phục riêng mặc định của nhóm này mà không đổi lực nhấn hoặc độ dày.

**Q30 · Nhận diện nút.** Trong Settings, nhấn nút vật lý để nhận diện, xem trạng thái nhấn và thả rồi thử chức năng trong vùng thử hiện có. Báo rõ nếu không nhận tín hiệu. Tách chuột phải thông thường khỏi nút bút. Nét thử, Undo và Redo trong vùng thử không ảnh hưởng tài liệu thật.

**Q31 · Chuyển bút.** Chuyển qua lại giữa hai bút viết hoặc tô sáng vừa dùng gần nhất. Mỗi bút giữ màu, độ dày và thiết lập riêng.

**Q32 · Chuyển cấu hình.** Cho phép xuất gán nút bút. Khi nhập Settings, mặc định bỏ chọn nhóm này để người dùng quyết định có dùng trên thiết bị đích hay không.

## Vòng 5 · Nghiệm thu và phát hành

**Q33 · Kiểm tra bằng hai bản ứng dụng.** Mở tệp v0.3.1 trong v0.4.0, tệp mới trong v0.3.1 và thử đủ vòng v0.4.0 → v0.3.1 → v0.4.0. Đối chiếu nội dung chỉnh sửa được, vị trí, góc xoay và các dòng chữ sau khi sửa bằng bản cũ. Kiểm tra Share editable copy không mang theo nội dung đã xóa. PDF, PNG và JPEG giữ bố cục trang theo tùy chọn xuất.

**Q34 · Sự cố.** Thử ngắt tiến trình trong Cut hoặc Paste, thay clipboard, hết đĩa, mất quyền ghi, ngắt ổ lưu trữ, tệp bị thay đổi từ bên ngoài và dán vượt ngân sách bộ nhớ. Thử cả nội dung bị che. Hỏng tệp, mất dữ liệu ngoài ý muốn hoặc lộ phần bị che trong PNG đều chặn phát hành.

**Q35 · Bộ gõ tiếng Việt.** Dùng Fcitx với Lotus trên Linux và bộ gõ tiếng Việt trên Windows. Kiểm tra Telex, ghép dấu, sửa giữa câu, dán Unicode nhiều dòng, ưu tiên bộ gõ khi nhấn `Esc`, Undo/Redo, zoom và cuộn. Chữ đang ghép không kích hoạt lệnh trang hoặc tạo các bước Undo thừa.

**Q36 · Bút vật lý.** Kiểm thử bằng cả sự kiện mô phỏng và thiết bị thật. Cấu hình [tham chiếu Linux](../adr/0001-native-desktop-migration.md) là GAOMON GM156 HD với OpenTabletDriver. Thử giữ, bật/tắt, đổi nhanh, nhấn giữa nét, mất kết nối và đổi cửa sổ khi giữ nút. Ghi rõ thiết bị, driver và những gì chưa xác minh.

**Q37 · Giao diện và trợ năng.** Thử cửa sổ từ 750 × 480 đến 3840 × 2160, DPI hệ điều hành 100%, 125%, 150%, 200% và tỷ lệ Folio từ 85% đến 150%. Bao phủ ba bố cục, theme tích hợp và tùy chỉnh, chuột, bàn phím, bút, trình đọc màn hình, tương phản cao và giảm chuyển động. Thử các góc trang, zoom lớn và chuyển màn hình khác DPI. Vùng chạm tối thiểu 36 × 36 px, Compact 32 × 32 px.

**Q38 · Đối chứng.** So sánh bản Release v0.3.1 với v0.4.0 trên cùng máy, GPU vật lý, driver và chế độ nguồn. Giữ các điều kiện tương đương khi dựng và chạy. Xác minh OpenGL thực sự chạy trên GPU. Đo ở 60 Hz với cửa sổ chuẩn và 4K, ít nhất năm lượt mỗi kịch bản chính cho từng bản có hỗ trợ. Chạy xen kẽ hai bản khi so sánh. Tách lượt nguội và đã làm nóng bộ đệm. Ghi trung vị, P95, P99, trường hợp xấu nhất và số lượt trượt. Giữ kết quả bất lợi trừ khi có bằng chứng về nguyên nhân bên ngoài. Phân biệt thời điểm Qt gửi khung hình, phản hồi trình chiếu Wayland và cảm nhận với bút thật.

**Q39 · Ngưỡng mới cho vùng chọn.** Đây là mục tiêu nghiệm thu, chưa phải kết quả đo. Dùng 200 điểm mẫu mỗi nét. Thử riêng nhóm có ảnh lớn, chữ và nét chồng nhau. Chỉ điều chỉnh ngưỡng sau khi có kết quả và phân tích nguyên nhân.

| Thời gian tối đa | 1.000 nét | 5.000 nét | 10.000 nét |
| --- | ---: | ---: | ---: |
| Hoàn tất chọn vùng | 50 ms | 150 ms | 300 ms |
| Copy | 100 ms | 250 ms | 500 ms |
| Paste | 100 ms | 250 ms | 500 ms |
| P99 khi kéo hoặc xoay | 33,3 ms | 33,3 ms | 33,3 ms |
| Nhả bút đến khung hình hoàn chỉnh | 100 ms | 250 ms | 500 ms |

**Q40 · Hồi quy khi viết.** Áp dụng [phương pháp đo hiện tại](../settings/PERFORMANCE.md) cả khi xử lý clipboard, tự lưu, xuất PDF và sao lưu. Giữ chất lượng nét thư pháp, lực nhấn và tô sáng. Không chấp nhận mất mẫu hoặc thiếu khung hình cần thiết.

| Chỉ số | Giới hạn |
| --- | ---: |
| Khởi động tới lúc viết được | ≤ 1 giây |
| P99 khi viết ở 60 Hz | ≤ 33,3 ms |
| Từng lần chạm đầu sau khi nghỉ 1, 2 hoặc 5 giây | ≤ 33,3 ms |
| Khoảng cập nhật dài nhất khi viết | ≤ 50 ms |
| Thời gian CPU khi viết với Natural | Tăng ≤ 5% so với đối chứng |
| Bộ đệm trang và ảnh thu nhỏ cộng lại | ≤ 256 MiB |
| Undo và Redo cộng lại | ≤ 256 MiB riêng |

**Q41 · Thử tải liên tục 30 phút.** Lặp viết, tẩy, đổi công cụ, Copy/Cut/Paste giữa nhiều sổ, xoay, đổi cỡ, Undo/Redo, sửa chữ và chuyển qua 10 tab, có tự lưu và xuất nền. Theo dõi RAM, bộ nhớ GPU, CPU, độ trễ, lỗi hiển thị và xu hướng bộ nhớ sau khi giải phóng tài nguyên. Đóng, mở lại và đối chiếu nội dung.

**Q42 · Phân loại và quyết định phát hành.** Ghi riêng các ca chưa kiểm chứng. Chỉ phát hành khi không còn P0 và P1.

| Mức | Phạm vi | Xử lý |
| --- | --- | --- |
| P0 | Mất dữ liệu, hỏng tệp, lộ thông tin | Chặn phát hành |
| P1 | Ứng dụng sập, tính năng chính hỏng, sai nét, trượt ngưỡng bắt buộc | Chặn phát hành |
| P2 | Lỗi trải nghiệm có cách xử lý thay thế | Đánh giá từng lỗi |
| P3 | Lỗi thẩm mỹ nhỏ | Có thể hoãn |

**Q43 · Quy trình phát hành.** Giữ v0.3.1 là bản ổn định trong thời gian phát triển và thử nghiệm. Triển khai từng nhóm kèm kiểm thử hồi quy. Kiểm tra viết, lưu, mở lại trên Linux và Windows, đo trên GPU vật lý, thử AppImage và Windows ZIP, đối chiếu tài liệu cũ và phục hồi. Tổng hợp bằng chứng, lỗi và giới hạn còn lại. Chỉ sau khi chốt phát hành mới đẩy tag `v0.4.0` vì [workflow](../../.github/workflows/desktop.yml) tự xuất bản khi các kiểm tra đạt. Xác minh đúng phiên bản, hai gói và SHA-256 của từng gói đã phát hành.
