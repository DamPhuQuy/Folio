# Folio · Đặc tả tài liệu và không gian viết

**Bản đặc tả 1 · 45 quyết định đã thống nhất · 27/12/2026**

Đây là hành vi cần xây dựng sau **v0.1.3** (`524e337`). [Tài liệu định dạng](../FORMAT.md) mô tả tệp độc lập và thư viện cũ. [Kế hoạch triển khai](PLAN.md) liên kết từng quyết định bên dưới với thay đổi mã và cách kiểm chứng.

Người dùng có thể viết ngay, cất từng tài liệu ở nơi mình chọn và chuyển tài liệu sang máy khác để sửa tiếp. Khi quay lại trên máy đang dùng, Folio mở đúng vị trí gần nhất. Toàn bộ luồng này chạy cục bộ trên Linux x86-64 và Windows x64. Giữ cách viết, áp lực bút, độ trong của mực tô sáng và khả năng đọc dữ liệu cũ.

## Một ví dụ xuyên suốt

1. Nhấn `Ctrl+N`, viết một công thức rồi đóng ứng dụng. Mở lại, tìm bản nháp trong **Drafts** và tiếp tục viết.
2. Nhấn `Ctrl+S`, chọn `Học tập/Giải tích/Bài 3.folio`. Thêm hai trang. Sau khi đóng tài liệu, chỉ cần mang **một tệp** sang máy khác để sửa tiếp.
3. Chọn trang 1 và 3. **Export** tạo PDF để đọc hoặc hai ảnh. **Share editable copy** tạo bản có thể chỉnh sửa của toàn bộ tài liệu, loại bỏ lịch sử và dữ liệu ẩn từ phiên bản cũ.
4. Nếu cần quay lại trước một lần xóa, mở lịch sử cục bộ hoặc khôi phục tài liệu từ một mốc sao lưu còn giữ nội dung đó.

```text
Học tập/                         Bản xuất/
└── Giải tích/                   └── Giải tích/
    └── Bài 3.folio                  └── Bài 3/
                                         ├── Bài 3-001.png
                                         └── Bài 3-003.png
```

Ví dụ dùng số trang gốc trong tên ảnh để đối chiếu với tài liệu. Trong đặc tả này, **trang** là một tờ giấy, **tài liệu** gồm nhiều trang hoặc một trang, **thư mục** là thư mục thật. **Không gian làm việc** tập hợp các thư mục ghim, tệp đang mở và thiết lập riêng trên máy.

## 1. Tài liệu thuộc về người viết

| Mã | Hành vi cần đạt |
| --- | --- |
| Q01 | Mỗi tài liệu là một tệp độc lập. Sao chép sang máy khác, nhấp đúp và chỉnh sửa được cả khi không có thư viện nguồn. Ảnh, giấy tùy chỉnh và nội dung cần để mở tài liệu đi theo tệp. |
| Q02 | Cây thư mục trong Folio phản ánh đường dẫn thật. Đổi tên hoặc di chuyển từ trình quản lý tệp của hệ điều hành phải được phản ánh trong ứng dụng. |
| Q03 | Viết ngay trên trang chưa đặt tên. Sau nét hoàn tất đầu tiên, tạo bản phục hồi cục bộ. Lần lưu chính thức đầu tiên cho chọn tên và vị trí trực tiếp, kể cả trong thư mục đã có. |
| Q04 | **Save** ghi vào tài liệu hiện hành. **Save As** tạo tệp độc lập và chuyển sang tệp mới khi ghi thành công. **Export** tạo bản để xem. **Backup** lưu trạng thái có thể phục hồi. Xuất và sao lưu giữ nguyên tài liệu đang làm việc. |
| Q05 | Xuất trang hiện tại, các trang đã chọn, dải như `1–5, 8, 12–15`, cả tài liệu, nhiều tài liệu hoặc cả cây thư mục. Có thể xuất nội dung đang viết từ bản nháp. |
| Q06 | `.folio` là định dạng chính có phiên bản. Cập nhật riêng trang đã sửa. Hỗ trợ nhập `.wcanvas` thành tài liệu độc lập, giữ nguyên tệp nguồn. |
| Q07 | Khi người dùng yêu cầu, chuyển thư viện cũ sang một thư mục mới ngoài nguồn. Giữ cây thư mục, thứ tự và số trang, trang trắng, giấy, ảnh, nội dung chỉnh sửa được và siêu dữ liệu trang cũ. Đọc lại để kiểm tra từng tài liệu. Báo rõ mục đổi tên, phục hồi một phần hoặc thất bại. |

### Dữ liệu nào đi theo từng loại bản sao?

| Đầu ra | Chỉnh sửa trong Folio | Dữ liệu `sINK` nếu có | Lịch sử phiên bản cục bộ | Chuyển tài liệu đang mở |
| --- | --- | --- | --- | --- |
| Save As | Có | Giữ | Ở máy gốc | Có, sau khi ghi thành công |
| Share editable copy | Có | Loại bỏ | Loại bỏ | Không |
| PDF, PNG, JPEG, ảnh trên clipboard | Nội dung hiển thị | Loại bỏ | Loại bỏ | Không |
| Backup đầy đủ | Sau khi khôi phục | Giữ | Bao gồm phần còn được giữ | Không |

Một số trang cũ có [khối `sINK`](../FORMAT.md#legacy-page-metadata) chứa bản ghi thao tác. Folio giữ nguyên các byte này khi đọc và lưu trang, không giải mã hay phát lại. Folio không tạo bản ghi mới.

**Lưu ý khi chia sẻ.** Tệp gốc, bản sao đầy đủ và gói `.wcanvas` có thể chứa nội dung đã xóa trong bản ghi cũ. Bản sao lưu còn có thể chứa lịch sử phiên bản. **Share editable copy** loại bỏ dữ liệu này. Người nhận vẫn có thể di chuyển đối tượng để xem phần bị che. Hãy xóa đối tượng cần giữ riêng trước khi tạo bản chia sẻ.

## 2. Tổ chức, lưu và xuất

| Mã | Hành vi cần đạt |
| --- | --- |
| Q08 | Ghim nhiều thư mục ở nhiều ổ đĩa. Mở trực tiếp một tệp ngoài các thư mục đã ghim. Bỏ ghim chỉ thay đổi thanh bên. |
| Q09 | Hỗ trợ thư mục con, đổi tên, kéo thả di chuyển, sao chép, nhân bản, mở vị trí trên đĩa, tìm theo tên và chuyển vào thùng rác. Thao tác thất bại phải để người dùng tìm lại được bản gốc. |
| Q10 | Có thể giữ nhiều bản nháp, chuyển qua lại và mở lại sau khi thoát. Giữ nháp có nội dung đến khi người dùng chủ động bỏ hoặc lưu chính thức thành công. Hủy hộp thoại lưu vẫn giữ nháp. |
| Q11 | Sau lần lưu đầu, tự lưu nền vào tệp gốc. `Ctrl+N`, `Ctrl+O`, `Ctrl+S`, `Ctrl+Shift+S`, `Ctrl+E` tương ứng với New, Open, Save, Save As, Export. Kiểm tra thay đổi bên ngoài trước khi ghi. |
| Q12 | Dùng chung một hộp thoại cho PDF, PNG và JPEG. Chọn phạm vi, trang, nền giấy, dòng kẻ hoặc họa tiết, tên và nơi xuất. Nhớ các tùy chọn gần nhất còn phù hợp. Phạm vi ban đầu theo lựa chọn hiện tại. |
| Q13 | Xuất thư mục giữ cây con. Mặc định một PDF cho mỗi tài liệu, có thể gộp nhiều tài liệu thành một PDF theo thứ tự hiển thị trước khi xác nhận. Khi xuất nhiều trang thành ảnh, tạo thư mục theo tài liệu và đánh số trang, ví dụ `Bài 3-001.png`. |
| Q14 | Khi trùng tên, mặc định **Keep both** bằng hậu tố ` (1)`, ` (2)`… trước phần mở rộng. Cho phép **Skip** hoặc **Replace** khi xuất hàng loạt. Chỉ thay thế sau lựa chọn rõ ràng và khi bản mới hoàn chỉnh. |
| Q15 | PDF giữ nét viết và hình học dạng vector, giữ văn bản có thể chọn khi phù hợp, giữ ảnh dạng raster. Tôn trọng thứ tự, trang trắng, khổ, hướng giấy, nét tô sáng và tùy chọn nền. Chỉ xuất nội dung nhìn thấy, loại dữ liệu biên tập, nội dung bị che khuất và siêu dữ liệu nguồn, kể cả `sINK`. |

## 3. Lưu trữ, phục hồi và quyền riêng tư

| Mã | Hành vi cần đạt |
| --- | --- |
| Q16 | Mỗi `.folio` dùng SQLite nhúng với phiên bản lược đồ. Nội dung và thứ tự trang liên quan được ghi trong cùng giao dịch. Có thể có nhật ký tạm khi mở hoặc sau sự cố. Sau khi đóng bình thường, tài liệu dùng được với một tệp duy nhất. |
| Q17 | Lưu riêng nét, tọa độ, áp lực khi có, độ rộng, màu, hình học, văn bản và kiểu chữ, dữ liệu ảnh gốc và cấu hình giấy. Giữ nguyên siêu dữ liệu tương thích khi sửa trang cũ. Ảnh thu nhỏ được tạo lại ở nền. Tự lưu tránh dựng lại ảnh toàn trang và chỉ ghi phần thay đổi. |
| Q18 | Ưu tiên trang đang đọc, nạp trang khác theo nhu cầu, giới hạn bộ nhớ đệm. Tài liệu 1.000 trang phải cho phép viết trước khi hoàn tất tạo ảnh thu nhỏ. |
| Q19 | Sau nét đầu của nháp, yêu cầu ghi phục hồi ngay. Khi ngừng sửa 700 ms, lưu nền. Khi viết liên tục, khoảng 5 giây lưu các nét đã hoàn tất. Không cắt nét đang viết. Save yêu cầu ghi ngay. Hoàn tất lưu khi chuyển trang chủ động và trước khi đóng. Nếu ghi lỗi, xử lý theo Q21. |
| Q20 | Sau sự cố, mở lại trạng thái nhất quán gần nhất có thể. Nếu có nhiều phiên bản khác nhau, giữ cả hai, hiển thị tên và thời điểm để người dùng xem xét hoặc phục hồi hàng loạt. |
| Q21 | Khi mất ổ đĩa, mất quyền, tệp biến mất hoặc phát sinh xung đột, cho tiếp tục viết và tạo bản phục hồi cục bộ nếu còn chỗ. Hiện rõ trạng thái chưa ghi vào bản gốc, cho thử lại hoặc Save As. Nếu cũng không ghi được bản phục hồi, báo rõ dữ liệu chỉ còn trong RAM và bảo vệ khi đóng. |
| Q22 | Undo/Redo theo từng tài liệu, xuyên trang trong cùng phiên. Hoàn tác cả thêm, xóa, di chuyển, nhân bản trang. Chuyển tab, đổi trang và giải phóng ảnh dựng không tự xóa lịch sử. Áp dụng ngân sách ở Q44. |
| Q23 | Có lịch sử phiên bản cục bộ để xem và phục hồi bản trước. Lịch sử nằm ngoài tệp thông thường và tách khỏi Undo trong phiên. |
| Q24 | Settings cho chọn nơi lưu mặc định, bật sao lưu tự động, chọn nơi sao lưu, tần suất và thời hạn lưu. Đích có thể ở ổ khác, USB hoặc thư mục được đồng bộ bởi dịch vụ của người dùng. Giữ cây thư mục và cho phục hồi từng tài liệu. |
| Q25 | **Share editable copy** tạo `.folio` mới từ đối tượng hiện hành và tài nguyên còn dùng. Loại lịch sử, bản phục hồi, trang và đối tượng đã xóa, ảnh thu nhỏ cũ, tệp đính kèm dư và dữ liệu nguồn ẩn như `sINK`. Mở lại bản sạch vẫn sửa được nét và chữ. |

**Ba mốc lưu dễ nhầm.** Thời điểm 700 ms và khoảng 5 giây là lúc yêu cầu ghi. Chỉ hiển thị đã lưu khi giao dịch tương ứng thành công và chưa có sửa đổi mới hơn. Mốc lịch sử 15 phút ở Q40 dùng để quay lại một bản cũ. Bản sao lưu ở Q41 dùng để phục hồi khi mất tệp hoặc mất thiết bị, tùy nơi người dùng chọn lưu.

## 4. Không gian viết

Giữ [thiết kế Folio](../../DESIGN.md) với Nunito, gạch chân màu rượu dưới công cụ đang dùng, một hàng công cụ viết cao 56 px và điều hướng ở lề phải. Ở kích thước tối thiểu 750 × 480 vẫn phải dùng được thao tác quen thuộc bằng bút, chuột và bàn phím.

| Mã | Hành vi cần đạt |
| --- | --- |
| Q26 | Lần đầu mở nháp trắng. Lần sau tiếp tục tài liệu và vị trí gần nhất. Khi người dùng mở đích danh một `.folio`, ưu tiên tệp đó. Có thể viết ngay, không qua màn hình trung gian. |
| Q27 | Thanh bên trái mặc định ẩn, bật/tắt bằng `Ctrl+B`. Mở tạm phủ lên trang, tự đóng sau khi chọn tài liệu. Khi ghim, thanh bên có vùng riêng kéo đổi chiều rộng. Có tìm kiếm, Recent, Drafts, Favorites, cây thư mục và Open Folder. |
| Q28 | **New Document** trong menu thư mục tạo tài liệu tại đó. **New Folder** tạo thư mục con. `Ctrl+N` luôn tạo nháp. Menu cũng có đổi tên, nhân bản, di chuyển, xuất, mở vị trí và thùng rác. |
| Q29 | `Ctrl+K` tìm nhanh theo tên và đường dẫn trong các thư mục ghim, ưu tiên tài liệu mở gần đây. Hiện thư mục để phân biệt tên trùng. Nhận dạng chữ viết tay nằm ngoài phạm vi. |
| Q30 | Chỉ hiện thanh tab từ tài liệu thứ hai. `Ctrl+W` đóng tab, `Ctrl+Tab` và `Ctrl+Shift+Tab` chuyển tab, `Ctrl+Shift+T` mở lại tab vừa đóng. Khi còn một tài liệu, trả lại diện tích cho trang. |
| Q31 | Mỗi tài liệu giữ trang, vị trí cuộn, zoom, công cụ, màu và lịch sử phiên riêng. Rời trang 15 ở 150% rồi quay lại phải thấy đúng chỗ cũ, kể cả khi vừa giải phóng tài nguyên dựng hình. |
| Q32 | Cuộn dọc liên tục mặc định, có chế độ từng trang. Chỉ dựng vùng cần hiển thị. Giữ nút trước, sau, thêm trang và zoom ở lề phải. |
| Q33 | Nhấn số trang mở bảng ảnh thu nhỏ theo vùng nhìn thấy. Hỗ trợ chọn nhiều, kéo sắp xếp, nhân bản, xóa, xuất, chuyển sang tài liệu khác. Giữ đường vào thiết lập giấy và thao tác chuyển trang nhanh. |
| Q34 | Export ở cạnh Save, thu về biểu tượng khi hẹp. Cùng hộp thoại mở từ `Ctrl+E` và menu thư mục, tài liệu, trang. Xem trước, lật trang, kiểm tra phạm vi và đích trước khi xác nhận. |
| Q35 | Lúc bắt đầu xuất, cố định thứ tự và nội dung đã hoàn tất, kể cả nét chưa tự lưu. Cho viết, tự lưu và chuyển tab trong lúc xuất. Hiện tiến độ, hủy, tổng kết, lỗi theo tệp và lệnh mở thư mục kết quả. |

## 5. Ngoại lệ và giới hạn

| Mã | Hành vi cần đạt |
| --- | --- |
| Q36 | Tên mới hỗ trợ Unicode và tiếng Việt, dùng được trên cả hai nền tảng. Báo tên không hợp lệ, cảnh báo trùng tên khác hoa thường cùng thư mục. Cho phép trùng ở hai thư mục. Nhân bản dùng hậu tố số. Chuyển đổi dữ liệu cũ sinh tên hợp lệ, không ghi đè và báo ánh xạ tên cũ sang mới. |
| Q37 | Một tài liệu có tối đa một phiên ghi. Mở lại cùng tệp đưa về tab đang có. Phiên Folio khác mở chỉ đọc. Tệp khác vẫn sửa được. Khi xung đột, giữ bản sửa và cho chọn tải lại hoặc lưu bản sao. |
| Q38 | Xóa tệp và thư mục qua thùng rác hệ điều hành. Xác nhận xóa thư mục với số mục ảnh hưởng, cảnh báo riêng khi có tệp ngoài Folio. Nếu không có thùng rác, dừng và giải thích. Bỏ ghim giữ nguyên dữ liệu. Xóa trang sử dụng Undo. |
| Q39 | Khi chuyển trang giữa hai tài liệu, ghi và kiểm chứng đích trước khi gỡ nguồn. Nếu sự cố xảy ra giữa hai bước, chấp nhận bản dư và báo để đối chiếu. Không để mất trang ở cả hai nơi. |
| Q40 | Lịch sử cục bộ tạo mốc mỗi 15 phút khi có thay đổi. Giữ các mốc trong 7 ngày gần nhất, sau đó giữ một mốc/ngày đến 30 ngày. Mặc định 2 GiB cho toàn bộ lịch sử, có thể cấu hình. Vượt giới hạn thì dọn mốc cũ nhất trước. Loại nháp có nội dung và bản phục hồi chưa giải quyết khỏi diện dọn tự động. |
| Q41 | Sau khi người dùng bật, mặc định sao lưu hằng ngày khi có thay đổi. Chỉ ghi thêm dữ liệu thay đổi. Giữ 7 mốc ngày, 4 mốc tuần và 3 mốc tháng, có thể cấu hình. Mỗi mốc khôi phục được cả phần không đổi. Báo khi đích không khả dụng. |
| Q42 | Với tệp hỏng hoặc không tương thích, cứu phần còn đọc được, đánh dấu đúng vị trí trang lỗi, báo số trang và lý do. Lưu kết quả sang bản mới. Áp dụng cả khi chuyển đổi thư viện. Giữ nguyên nguồn dù không cứu được trang nào. |
| Q43 | Xuất từng tài liệu độc lập, tiếp tục khi một mục lỗi. Phân biệt thành công, bỏ qua, thất bại. Cho thử lại các mục lỗi. Hủy giữ tệp hoàn chỉnh, dọn tệp tạm. PDF gộp thiếu nội dung phải dừng trước khi công bố và xin quyết định của người dùng. |
| Q44 | Mốc ban đầu cho toàn ứng dụng là **256 MiB** cho bộ đệm trang và ảnh thu nhỏ cộng lại, **256 MiB** riêng cho Undo/Redo. Giải phóng tài nguyên tab nền khi cần. Xuất tuần tự mặc định, ưu tiên nét bút hơn tác vụ nền. Bảo vệ thay đổi chưa lưu. Đo riêng tổng RAM của tiến trình. |
| Q45 | Trước phát hành, vượt qua các phép đo và thử lỗi dưới đây trên cấu hình tham chiếu đã ghi rõ. Dùng v0.1.3 làm đối chứng cho chức năng có sẵn. |

### Nghiệm thu Q45

| Kịch bản | Điều kiện đạt |
| --- | --- |
| Khởi động | Từ khi khởi chạy đến khi viết được ≤ 1 giây. |
| Mở tài liệu 1.000 trang trên SSD | ≤ 1 giây tới trang cần hiển thị và viết được, kể cả khi trang gần nhất ở giữa tài liệu. |
| Đổi tab đã nạp | ≤ 100 ms tới khung hình đúng vị trí và nhận bút được. |
| Viết ở 60 Hz | Độ trễ của 99% sự kiện (P99) ≤ 33,3 ms. Khoảng cách cập nhật lớn nhất ≤ 50 ms, loại trừ khoảng nghỉ chủ động. |
| Viết lại sau 1, 2 và 5 giây | Từng lần chạm đầu tiên ≤ 33,3 ms. Đo riêng Calligraphy, Pen và Highlighter. |
| Viết khi xuất và sao lưu | Giữ các ngưỡng trên khi mỗi tác vụ chạy riêng và khi cả hai cùng chạy. |
| Mở 10 tài liệu | Không nạp toàn bộ trang của tất cả tài liệu. Theo dõi số trang đang nạp, hai ngân sách Q44, RAM đỉnh và thời gian CPU. |

Đo độ trễ tự động từ lúc gửi sự kiện tới khi Qt gửi khung hình. Ghi riêng kết quả bút thật. [Quy trình đo hiện tại](../NATIVE.md#verify-the-build) là điểm xuất phát. [Kết quả đo](VERIFICATION.md) được ghi riêng theo môi trường và phiên bản.

Kiểm tra bắt buộc gồm ngắt tiến trình khi đang ghi, đầy đĩa, mất quyền ghi, thay đổi tệp từ ngoài, đối chiếu thư viện đã chuyển đổi, phục hồi từ sao lưu, kiểm tra bản chia sẻ sạch và mở cùng tài liệu trên cả hai hệ điều hành. [Kế hoạch kiểm chứng](PLAN.md) mô tả dữ liệu thử và kết quả cần lưu.
