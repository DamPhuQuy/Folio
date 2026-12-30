# Kiểm tra độ trễ bút của Folio trên Radeon 780M

**Bản hiện tại chỉ dùng OpenGL.** Các bảng so sánh được đo trên các bản
còn cho phép chọn Vulkan. Các lệnh dưới đây chạy OpenGL trên bản hiện tại.

Ngày 29/12/2026. Bản Release dùng Qt 6.12.1, Mesa 26.3.1, MSAA 4×,
Vulkan RADV và OpenGL radeonsi. Sway chạy trên GPU vật lý với đầu ra
Wayland ảo 60 Hz. Mọi kết quả dưới đây chỉ áp dụng cho cấu hình này.

## Bộ đo mới và bộ đệm theo ô

[`ink-benchmark`](../app/benchmarks/ink_benchmark.cpp) đặt trước hạn phát
cách nhau 5 ms, tính thời gian chờ trước khi gửi sự kiện và kiểm tra từng
lần đặt bút. Mỗi ca đạt nếu P99 và lần đặt bút chậm nhất đến khi Qt gửi
khung đều ≤ 33,3 ms và khoảng ngắt lớn nhất ≤ 50 ms. Cột `dispatch_p99`
vẫn dùng mốc cũ để đối chiếu. Cờ `--presentation` bật thêm
[phản hồi Wayland](../app/benchmarks/presentation.h). Nếu thiếu phản hồi,
bộ đo báo dữ liệu chưa đủ và trả mã lỗi. Ngưỡng chấm điểm áp dụng cho Qt.

Từ 128 mục trên trang, [`Canvas`](../app/src/canvas/render/scene.cpp) lưu
cả lớp nếu mỗi chiều ≤ 4.096 pixel và cả lớp ≤ 8 triệu pixel. Với trang lớn
có nhiều nét, Folio chia mực cũ thành các ô 1.024 × 1.024 pixel. Một ô
chỉ được tạo khi vừa nằm trong cửa sổ vừa giao với vùng bao của ít nhất
một nét mực cũ. Giấy và ảnh nằm dưới các ô. Nét mới vẫn nằm
trên mực đã lưu, dưới văn bản. Khi cuộn, Folio giữ lại các ô còn trong
tầm nhìn. Khi thu phóng, Folio dựng lại các ô theo mật độ điểm ảnh mới.

Để thử lại, dùng cửa sổ phủ đầu ra 3840 × 2160, tỷ lệ 100%. Kiểm tra
tên GPU, kích thước, DPR và MSAA trong log.

```sh
QT_QPA_PLATFORM=wayland QSG_INFO=1 ./out/app/ink-benchmark --stress --presentation
```

## Xử lý ba vấn đề sau khi chia ô

Các phép đo dùng cùng mã benchmark, lịch phát 200 Hz và các ngưỡng ở
trên. Bản đối chứng ở phần này đã chia ô. Cả hai bản chạy lần lượt trên
cùng đầu ra 4K, đảo thứ tự giữa các cặp. Mỗi lượt gồm 1.700 mẫu bút trên
trang có sẵn 1.000 nét, mỗi nét 200 mẫu.

### Bộ nhớ và lần chạm đầu

Folio bỏ qua ô trống và giải phóng ô khi người dùng chuyển hoặc xóa
nét cuối cùng trong ô. Trên Linux, cảnh 2D dùng vùng cắt chữ nhật thẳng
trục. Folio giữ MSAA 4× và bỏ bộ đệm độ sâu cùng stencil của
[lớp Qt Quick](https://github.com/qt/qtdeclarative/blob/v6.12.1/src/quick/scenegraph/qsgrhilayer.cpp#L261-L314).
Cần kiểm tra lại nếu thêm vùng cắt xoay hoặc nội dung 3D.

Khi vừa dựng lại các ô, bản đo dưới đây gửi một yêu cầu vẽ sớm cho lần đặt bút
đầu trên Wayland. Qt có thể đồng bộ thêm một lần nếu yêu cầu thông thường
vẫn đang chờ. Bản thử gửi yêu cầu cho mọi nét khiến khung cuối một số
ca bị bỏ qua và bộ đo báo thiếu phản hồi trong cả ba lượt. Bản chính chỉ
gửi một lần cho mỗi lần dựng lại lưới ô. Đến [M7 của v0.4.0](editing/PERFORMANCE.md#lần-chạm-ngay-sau-khi-tạo-bộ-đệm),
Folio đã bỏ yêu cầu này sau khi đo số lần cấp thêm bộ đệm màn hình.

Mỗi API có cùng số lượt trước và sau. Cột GTT là đỉnh quan sát được
trong `drm-memory-gtt` của tiến trình, lấy mẫu khoảng 230 ms một lần.
Con số gồm cả tài nguyên của trình điều khiển. Hai cột lần chạm đầu là
trung vị của `dense-long` ngay sau khi tạo trang dày. Cột cuối là trung
vị P99 tới Wayland của cả ba ca ở mọi lượt.

| API | Lượt | Đạt theo Qt | GTT cao nhất | Chạm đầu đến Qt | Chạm đầu đến Wayland | P99 đến Wayland |
|---|---:|---:|---:|---:|---:|---:|
| Vulkan trước | 4 | 12/12 | 1.350 MiB | 5,22 ms | 16,12 ms | 32,102 ms |
| Vulkan sau | 4 | 12/12 | 933 MiB | 1,22 ms | 8,31 ms | 32,075 ms |
| OpenGL trước | 2 | 6/6 | 758 MiB | 8,68 ms | 23,64 ms | 31,766 ms |
| OpenGL sau | 2 | 6/6 | 478 MiB | 1,10 ms | 7,00 ms | 31,964 ms |

Thời gian chạm đầu đến Wayland trên Vulkan trước sửa là 8,76, 8,13,
23,47 và 23,85 ms. Sau sửa là 8,53, 8,91, 5,05 và 8,09 ms. Số lần
chờ hơn một chu kỳ 60 Hz giảm từ 2/4 xuống 0/4. Bốn lượt chưa đủ để
loại trừ hoàn toàn các lần khựng hiếm. Trong 10.200 mẫu của bản mới,
một mẫu Vulkan trễ lịch 6,52 ms. Tất cả các ca đều có phản hồi trình
chiếu đầy đủ và P99 tới Wayland dưới 33,3 ms.

### Chuyển trang trong cửa sổ viết

Đặt tỷ lệ hiển thị 200% trên cùng đầu ra 4K. Cửa sổ có kích thước
1.920 × 1.080 điểm logic, mức thu phóng trang 50%. Từ trang có 5.000
nét, bộ đo nghỉ 65 ms, 1 giây, 2 giây hoặc 5 giây rồi viết trên trang cũ
hoặc chuyển thẳng sang trang kế. Mỗi lần chạy có 16 ca, chia đều cho bút
thường và bút đánh dấu.

```sh
QT_SCALE_FACTOR=2 QT_QPA_PLATFORM=wayland QSG_INFO=1 ./out/app/ink-benchmark --dense --presentation
```

Folio kiểm tra các hàng đồng màu giữa hai lề trước khi thu nhỏ giấy
kẻ dòng. Bước này tránh chuyển toàn bộ trang sang RGB. Khi dựng lại
nét đánh dấu có vùng bao nhỏ, Folio vẽ đường viền vào ít ảnh hơn.
Nét đang viết vẫn cập nhật từng phần 256 × 256 pixel.

Một lượt đối chứng trước sửa có 6/8 ca sang trang với P99 tới Wayland
≤ 33,3 ms. Hai ca vượt ngưỡng là bút thường sau 65 ms (38,17 ms) và bút
đánh dấu sau 2 giây (34,84 ms). Lần này bút đánh dấu sau 5 giây đạt
31,39 ms. Ca này từng mất 39,62 ms ở đợt thử trước.

Sau sửa, chạy ba lượt Vulkan, trong đó một lượt dùng thư mục cache mới.
Cả 48/48 ca đạt theo Qt và có đủ phản hồi trình chiếu. Trong 24 ca sang
trang, P99 tới Wayland cao nhất là 32,21 ms. Có 4/2.400 mẫu gửi trễ lịch
hơn 5 ms, trễ nhất 8,17 ms. Bảng ghi khoảng giá trị của ba lượt cho hai
ca cần kiểm tra lại.

| Ca | Qt đồng bộ cảnh trước | Qt đồng bộ cảnh sau | P99 tới Wayland sau |
|---|---:|---:|---:|
| Bút thường, nghỉ 65 ms | 23,23 ms | 0,93–1,09 ms | 31,38–32,13 ms |
| Bút đánh dấu, nghỉ 5 giây | 16,51 ms | 6,90–9,86 ms | 31,32–31,76 ms |

Các mốc tính từ lịch phát bút mô phỏng. Phản hồi Wayland đánh dấu lúc
trình tổng hợp báo trình chiếu trên đầu ra ảo. Muốn đo từ ngòi bút tới
ánh sáng trên màn hình cần bút và thiết bị đo ngoài.

### Kiểm tra hồi quy

- Bộ benchmark đầy đủ ở 4K đạt 20/20 ca trên Vulkan và 20/20 ca trong
  cả hai lượt OpenGL. Bộ này đo đến lúc Qt gửi khung.
- Riêng `a0-resume` trên OpenGL có P99 26,11 và 26,48 ms. Khoảng ngắt
  lớn nhất là 39,21 và 39,04 ms, trong đó bước `swap` mất hơn 23 ms.
  Đối chứng trên bản cũ cũng có khoảng ngắt 41,92 ms, nhưng mất nhiều
  thời gian ở bước chuẩn bị khung. Cả ba lần đều trong ngưỡng 50 ms.
  Chưa đủ dữ liệu để kết luận các khoảng ngắt có cùng nguyên nhân.
  Trên Vulkan, P99 là 16,42 ms và khoảng ngắt lớn nhất là 17,77 ms.
- `ink-tests` đạt 21/21 ở tỷ lệ 100% trên cả hai API. Bốn ca kiểm tra
  nét thư pháp mảnh, giao điểm bốn ô, nét đánh dấu và lề giấy cũng đạt
  ở 125%, 150% và 200%. Ca giao điểm kiểm tra số ô khi cuộn qua vùng
  trống, kéo nét ra khỏi hai ô và hoàn tác.
- CTest đạt 21/21 bộ với cấu hình kiểm thử của dự án. Trên GPU, hai
  ca giao diện kiểm tra thước vẽ và màu lựa chọn đều đạt ở tỷ lệ 200%
  trên cả hai API. Bản Release chạy thành công `folio --smoke-test`.

## So sánh trước và sau khi chia ô ở 4K

Các số liệu dưới đây ghi lại lần triển khai chia ô đầu tiên, trước ba
thay đổi vừa nêu.

Dùng cùng mã benchmark mới cho cả hai bộ dựng hình. Bản đối chứng liên
kết với `libink.a` lưu trước thay đổi. Mỗi API chạy bốn cặp, đổi thứ tự
hai bản và hai API giữa các lượt. Mỗi lượt có 1.700 mẫu trên trang đã
có 1.000 nét. Tổng cộng 48 ca, 27.200 mẫu và 816 lần đặt bút. Các cột P99
là trung vị của P99 từng ca, tính từ hạn phát. Mỗi hàng gồm 12 ca.

| Cấu hình | Đạt | P99 đến Qt gửi khung | P99 đến Wayland trình chiếu | Mẫu trễ hơn 5 ms | Khoảng ngắt Qt lớn nhất |
|---|---:|---:|---:|---:|---:|
| Vulkan trước | 10/12 | 29,28 ms | 33,28 ms | 332/6.800 | 46,22 ms |
| Vulkan sau | 12/12 | 16,78 ms | 32,10 ms | 0/6.800 | 18,46 ms |
| OpenGL trước | 12/12 | 24,70 ms | 31,86 ms | 38/6.800 | 42,11 ms |
| OpenGL sau | 12/12 | 16,89 ms | 31,80 ms | 0/6.800 | 19,23 ms |

Với 40 nét ngắn liên tiếp, P99 đến trình chiếu trên Vulkan giảm ở cả
bốn cặp. Trung vị giảm từ 35,22 xuống 32,16 ms. Trên OpenGL, trung vị
thay đổi từ 31,73 lên 31,85 ms. Sau khi chia ô, mọi ca đều có P99 đến
trình chiếu dưới 33,3 ms. Chưa thấy lợi ích rõ rệt khi chuyển mặc định
từ OpenGL sang Vulkan.

**Chi phí ở bản chia ô đầu tiên**

- Bộ nhớ GTT cao nhất quan sát được theo tiến trình tăng từ 1.028 lên
  1.414 MiB trên Vulkan và từ 472 lên 746 MiB trên OpenGL. Lấy mẫu
  `drm-memory-gtt` khoảng 0,23 giây một lần. Số này bao gồm cả tài
  nguyên khác của trình điều khiển. Trong thí nghiệm lưu cả trang 4K
  trước đây, hai lượt Vulkan đạt 1.830 và 1.894 MiB.
- Với nét dài ngay sau khi tạo trang dày, Wayland báo lần đặt bút đầu
  tiên sau 7,99–8,73 ms trên Vulkan trước thay đổi. Sau chia ô, bốn lượt
  lần lượt mất 22,74, 24,17, 8,29 và 24,60 ms. Khoảng ngắt trong lúc
  viết giảm nhưng lần đặt bút đầu có thể chậm hơn.

Một lượt đối chứng ở loạt sơ bộ bị từ chối ngay khi khởi động. Wayland
đổi cửa sổ từ 1280 × 900 lên 4K trong khi vùng nhận bút giữ kích thước
ban đầu. Sau khi cho vùng này theo kích thước cửa sổ, chạy lại toàn bộ
16 lượt. Bảng trên chỉ dùng loạt chạy lại. Các lượt sơ bộ được lưu riêng.

### Kiểm tra bổ sung với bộ đo mới

- **Đối chứng 80 ms.** Chặn luồng giao diện ngay trước lần đặt bút đầu
  của ca nét ngắn trong bản thử riêng. P99 từ khi gửi sự kiện là 16,58 ms.
  P99 tính từ hạn phát là 71,00 ms. Lần đặt bút đầu mất 82,72 ms tới
  lúc Qt gửi khung và 84,21 ms tới lúc Wayland báo trình chiếu.
  Chương trình báo trượt và trả mã 1 như dự kiến.
- **Full HD.** Cả hai API đều đạt 3/3 ca `--stress --presentation`.
- **Bộ đầy đủ ở 4K.** Vulkan đạt 20/20. OpenGL đạt 19/20 ở lượt đầu.
  Ca `a0-resume` có P99 tới Qt 37,93 ms, trong đó khung gây khoảng
  ngắt dài nhất mất 31,98 ms ở bước chuẩn bị. Trang A0 chưa đủ 128 nét
  để bật bộ đệm. Chạy lại đủ 20 ca OpenGL đạt 20/20, P99 của
  `a0-resume` là 16,45 ms. Chưa xác định được nguyên nhân của lần khựng
  trước đó. Trong bộ đầy đủ, GTT Vulkan cao nhất là 1.772 MiB.
- **Cửa sổ viết ở 4K, tỷ lệ 200%.** Với `--dense --presentation`,
  Vulkan đạt 16/16 ca theo Qt trên tài liệu 5.000 nét ở mức thu phóng 50%.
  Sau khi nghỉ 65 ms và 5 giây, có hai ca sang trang với P99 đến trình
  chiếu lần lượt là 34,91 và 39,62 ms. Không có mẫu thiếu phản hồi.
- **Kiểm tra hình ảnh.** Cả Vulkan và OpenGL đạt 21/21 trong `ink-tests`
  ở 4K. Hai ca nét mảnh và giao điểm bốn ô đạt trên cả hai API ở 100%,
  125%, 150% và 200%. Ca giao điểm kiểm tra độ trong suốt khi cuộn, tẩy,
  hoàn tác, thu phóng và kéo vùng chọn. CTest đạt 21/21 bộ kiểm thử.

## Kết quả trước khi chia ô

Phần còn lại ghi lại lần điều tra ban đầu. Cách chấm cũ chỉ xét lần đặt
bút đầu tiên ở các ca giao diện và tính P99 từ lúc gửi sự kiện. Các lệnh
trên bản hiện tại dùng đồng hồ mới nên cần đo lại cả hai phiên bản khi
so sánh.

### Phép đo cũ bỏ sót gì?

- Bộ đo gốc bắt đầu tính khi luồng
  giao diện sắp gửi sự kiện bút. Nếu luồng này bận, [Qt có thể gộp các lần
  hẹn giờ quá hạn](https://doc.qt.io/qt-6/qtimer.html#accuracy-and-timer-resolution).
  Trong lượt Vulkan 4K đầu, 400 mẫu nét ngắn kéo dài 2.274,91 ms thay vì
  1.995 ms theo lịch 5 ms. Tải đầu vào tự giảm khi ứng dụng chậm.
- [`frameSwapped`](https://doc.qt.io/qt-6/qquickwindow.html#frameSwapped)
  đánh dấu lúc Qt đã xếp khung vào hàng chờ trình chiếu. Ở Full HD, trong
  3.544 khung Vulkan có mẫu mới, Wayland báo 3.125 khung được trình chiếu và
  419 khung bị bỏ qua. Mực có thể hiện trong khung sau. Số khung bị bỏ qua
  không cho biết số nét bị mất.
- `first_press` chỉ ghi lần đầu mỗi ca. Trong lượt nét ngắn 4K tệ nhất,
  lần đầu mất 0,77 ms tính từ lúc gửi sự kiện đến lúc Qt gửi khung.
  Trong 40 lần đặt bút, lần chậm nhất mất 71,87 ms từ hạn phát tới phản hồi
  trình chiếu. Ca `after-cut` bắt đầu sau thao tác tẩy.
- [Hai lượt Full HD trước](INK_RENDERING.md) đạt 80/80 ca. Việc chọn
  giá trị lớn nhất của năm chỉ số rồi đếm số chỉ số thấp hơn làm mất
  thông tin từng ca. Ghép 40 ca theo lượt và vị trí, Vulkan có thời gian
  đặt bút thấp hơn ở 15 ca, P99 thấp hơn ở 28 ca và khoảng ngắt lớn nhất
  thấp hơn ở 20 ca. Các ca trong cùng tiến trình có liên quan với nhau.

**Đối chứng đồng hồ.** Trong bản đo thử, chặn luồng giao diện 80 ms ngay
trước khi chuyển mẫu thứ nhất cho ứng dụng. Cách chấm cũ vẫn báo `PASS`,
với `first_press` 0,68 ms. Tính từ hạn phát, Qt gửi khung sau 80,81 ms và
Wayland báo trình chiếu sau 81,20 ms. Khi phát bù theo lịch cố định, ba số
lần lượt là 0,67, 80,83 và 81,37 ms. Hai lượt này chỉ kiểm tra bộ đo.

### So sánh theo cặp

Mỗi tiến trình khởi tạo trang có 1.000 nét, 200 mẫu mỗi nét. Ba ca liên tiếp
gồm một nét dài 1.200 mẫu, 40 nét ngắn mỗi nét 10 mẫu, rồi 10 nét mỗi nét
10 mẫu sau khi tẩy một phần nét cũ. Bản đo thử đặt hạn từng mẫu cách nhau
5 ms và phát bù khi trễ. Chạy lần lượt Vulkan rồi OpenGL ở cặp lẻ, đảo
thứ tự ở cặp chẵn. Mỗi API có 6 lượt Full HD và 4 lượt 4K, tỷ lệ 100%.
Mỗi API dùng lại thư mục cache của mình ở cùng độ phân giải.

| Đầu ra | API | Đạt ngưỡng cũ | P99 từ lúc gửi sự kiện đến Qt gửi khung | P99 từ hạn phát đến trình chiếu | Mẫu trễ lịch hơn 5 ms |
|---|---|---:|---:|---:|---:|
| 1920 × 1080 | Vulkan | 18/18 | 16,33 ms | 32,22 ms | 0/10.200 |
| 1920 × 1080 | OpenGL | 18/18 | 16,71 ms | 31,79 ms | 0/10.200 |
| 3840 × 2160 | Vulkan | 6/12 | 30,65 ms | 36,86 ms | 627/6.800 |
| 3840 × 2160 | OpenGL | 12/12 | 23,71 ms | 31,80 ms | 33/6.800 |

Mỗi cột P99 là trung vị của các P99 từng ca, các ca có trọng số bằng nhau. Ngưỡng cũ
đòi hỏi P99 đến lúc Qt gửi khung ≤ 33,3 ms và khoảng ngắt lớn nhất ≤ 50 ms.
Nếu xét riêng P99 từ hạn phát đến trình chiếu ở 4K, Vulkan vượt 33,3 ms
trong 8/12 ca và OpenGL trong 1/12 ca. Ở Full HD, chênh lệch trung vị theo
cặp của chỉ số này chỉ 0,40 ms, quá nhỏ để quyết định chọn API.

#### Nét ngắn trên trang dày ở 4K

| P99 từ hạn phát đến trình chiếu | Cặp 1 | Cặp 2 | Cặp 3 | Cặp 4 | Trung vị |
|---|---:|---:|---:|---:|---:|
| Vulkan (ms) | 85,48 | 47,18 | 38,05 | 51,89 | 49,53 |
| OpenGL (ms) | 31,82 | 31,82 | 31,64 | 31,77 | 31,80 |

Có 502/1.600 mẫu Vulkan trễ lịch hơn 5 ms, so với 3/1.600 mẫu OpenGL.
Trong cả bốn cặp, P99 tính đến lúc Qt gửi khung cũng cao hơn trên Vulkan.
Chênh lệch đã xuất hiện trước khi Wayland phản hồi.

### Đối chiếu với chương trình gốc và cửa sổ viết

Chạy lại `out/app/ink-benchmark` nguyên bản ở 4K với đủ 20 ca cho mỗi
lượt. Thứ tự là Vulkan, OpenGL, OpenGL, Vulkan. Giữa lượt một và hai có
thử riêng bộ đệm. Không gộp 80 ca này với bảng so sánh theo cặp.

| API và lượt | Đạt | Các ca vượt ngưỡng |
|---|---:|---|
| Vulkan 1 | 16/20 | Nét dài trên trang dày, nét ngắn trên trang dày, thước kẻ, bút laser |
| OpenGL 1 | 20/20 | Không có |
| OpenGL 2 | 20/20 | Không có |
| Vulkan 2 | 20/20 | Không có |

Bốn ca trượt ở Vulkan lượt đầu đều đạt ở lượt sau. Riêng 400 mẫu nét ngắn
ở lượt sau vẫn kéo dài 2.260,92 ms, tương đương khoảng 176 Hz. Vì vậy,
điểm đạt của chương trình gốc chưa chứng minh được khả năng giữ tải 200 Hz.

Ở lượt Vulkan đầu, khi viết nét dài trên trang dày, khoảng ngắt lớn nhất
là 68,01 ms dù P99 chỉ 16,58 ms. Khi dùng bút laser, khoảng ngắt lớn nhất
đạt 103,92 ms, trong đó Qt ghi 87,59 ms ở giai đoạn chuẩn bị vẽ.
Các dấu thời gian trên CPU chưa cho phép quy nguyên nhân cho trình điều khiển.

Kiểm tra thêm trên Vulkan trong cửa sổ viết, tính riêng theo ngưỡng của
bộ đo gốc. Các ca giao diện kiểm tra cả lần đặt bút đầu tiên ≤ 33,3 ms.

- Với đầu ra Full HD, `--dense` trên tài liệu 5.000 nét, mỗi nét 200 mẫu,
  đạt 16/16. Có 1.000 vị trí lặp lại năm lần. Khi chạy
  `--resume-documents --export --backup`, cả bản gốc và bản đo thử đều đạt
  18/18. Qt báo cửa sổ 1180 × 800 khi kiểm tra cấu hình ở ca xuất và sao lưu.
- Với đầu ra 4K ở tỷ lệ 200%, bản đo thử `--dense` đạt 15/16.
  Khi chuyển trang sau 65 ms, lần đặt bút đầu tiên mất 33,615 ms.
  Ở ca cuối, khung chứa mẫu cuối bị bỏ qua khi đóng cửa sổ. Không có
  khung kế tiếp để xác định thời điểm trình chiếu. Giữ kết quả Qt của ca
  này và để trống các thống kê trình chiếu chưa đủ dữ liệu.

### Kiểm tra vai trò của bộ đệm mực

Ở 4K, phiên bản cũ của `Canvas::refreshLayer` tính ra
lớp mực 3.841 × 4.969 pixel, lớn hơn giới hạn 4.096 pixel mỗi chiều và
8 triệu pixel cả lớp. Folio vẽ lại lớp này bằng vector. Trong bản thử riêng,
chỉ thay đổi quyết định bật bộ đệm cho đúng kích thước đó. Dùng cùng Vulkan,
cùng trang và thứ tự mặc định, bật, bật, mặc định.

| Cấu hình | P99 nét ngắn từ hạn phát đến trình chiếu | Mẫu nét ngắn trễ hơn 5 ms | GTT cao nhất quan sát được trong tiến trình |
|---|---:|---:|---:|
| Mặc định 1 | 36,34 ms | 59/400 | 1.028 MiB |
| Bật thử 1 | 32,07 ms | 0/400 | 1.830 MiB |
| Bật thử 2 | 32,01 ms | 0/400 | 1.894 MiB |
| Mặc định 2 | 61,29 ms | 168/400 | 1.028 MiB |

Cả hai lần bật thử đều giảm độ trễ nét ngắn. Số liệu GTT lấy từ
`drm-memory-gtt` mỗi khoảng 0,23 giây, phản ánh bộ nhớ do trình điều
khiển ghi nhận cho tiến trình. Hai lượt bật thử tốn thêm khoảng
801–865 MiB theo số liệu gốc. Chưa kiểm tra chất lượng nét hay mức dùng
bộ nhớ khi mở nhiều trang với giới hạn này. Giữ nguyên giới hạn trong ứng dụng.

### Phạm vi và cách kiểm tra lại lần đo cũ

- Folio Release, Qt 6.12.1, Mesa 26.3.1, MSAA 4×, Wayland, Sway với đầu
  ra ảo 60 Hz. Kiểm tra log chọn RADV PHOENIX hoặc radeonsi và bộ đếm
  `drm-engine-gfx` tăng trong chính tiến trình trên `amdgpu` tại
  `0000:03:00.0`. Không khóa xung hay kiểm soát toàn bộ tải nền.
- Bản đo thử ghi hạn phát, lúc bắt đầu xử lý và thời điểm Qt gửi khung
  cho mỗi mẫu. Gắn yêu cầu [phản hồi trình chiếu Wayland](https://wayland.app/protocols/presentation-time)
  trước khi gửi từng khung. Kiểm tra đồng hồ `CLOCK_MONOTONIC`, thứ tự
  phản hồi và tính lại P99 của Qt từ dấu thời gian thô. Gán mẫu cho khung
  đầu tiên được báo trình chiếu đã đồng bộ đến mẫu đó hoặc xa hơn.
  Đây là ước lượng theo thứ tự sự kiện, chưa xác nhận từng điểm ảnh.
- Sway trả `refresh=0`, `flags=0`. Thời điểm trình chiếu do phần mềm ước tính.
  Bút mô phỏng bỏ qua bộ số hóa và thời gian truyền sự kiện từ thiết bị.
  Chưa đo khoảng thời gian từ khi đầu bút chạm mặt kính đến khi điểm ảnh sáng.
- Để chạy bộ đầy đủ trên bản hiện tại, dùng cùng đầu ra
  Wayland 3840 × 2160, tỷ lệ 100%. Xác nhận kích thước cửa sổ, GPU,
  API và MSAA trong log. Mỗi lần chạy có thể trả mã 1 nếu trượt ngưỡng.

```sh
QT_QPA_PLATFORM=wayland QSG_INFO=1 ./out/app/ink-benchmark
```

Trong gói dữ liệu của lần đo, chạy `python analyze.py strict` rồi
`python summarize.py` để dựng lại `trials.csv` và `summary.csv`.
`pair-*` là các lượt so sánh chính. Đối chứng, thử bộ đệm và thử giao diện
được tổng hợp riêng. Hai lượt dò kích thước và lỗi ghi tệp của bản đo thử
được giữ riêng trong gói dữ liệu, ngoài bốn lượt thử bộ đệm hợp lệ.
Các lượt chạy chương trình gốc chỉ có log và bộ đếm GPU.
