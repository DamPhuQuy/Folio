# Nét thư pháp mảnh trên OpenGL

Folio và `ink-benchmark` chỉ dùng OpenGL khi chạy đồ họa. Các số liệu
Vulkan trong tài liệu này được đo trước khi chốt OpenGL.

**Nét thư pháp mảnh vẫn hiển thị khi bật bộ nhớ đệm.** Khi Folio
chuyển từ 127 sang 128 nét và bắt đầu lưu lớp mực vào bộ nhớ đệm, màn hình
vẫn hiển thị đủ 15 nét thư pháp mảnh. Trên OpenGL llvmpipe, ảnh từ
`QQuickWindow::grabWindow()` thiếu nét trước khi lưu lớp. Không tái hiện được
sai lệch này trên Radeon 780M. Chưa đủ bằng chứng để quy lỗi cho Qt hay
trình điều khiển.

**Phạm vi kết quả hiệu năng.** Điểm cuối của các phép đo bên dưới là lúc
Qt gửi khung hình. [Thử tải Vulkan trên trang dày](VULKAN_STRESS.md) đo
thêm thời gian chờ của từng mẫu bút và phản hồi trình chiếu từ Wayland.
Kết quả 80/80 ở Full HD không dự đoán được hiện tượng khựng khi viết ở 4K.

## Đối chiếu với màn hình

Ngày 29/12/2026, Linux x86-64, Qt 6.12.1, Mesa llvmpipe, XWayland, cửa sổ
1180 × 800, tỷ lệ màn hình 100%, thu phóng trang 80%. Bảng ghi giá trị
kênh đỏ của hai pixel cạnh nhau tại (284, 143) và (285, 143) trên nét đầu tiên.
Giấy trắng ở vị trí này có giá trị 255.

| Cách lấy ảnh | 127 nét | 128 nét |
|---|---|---|
| Màn hình sau khi trình chiếu, `QScreen::grabWindow()` | 197, 197 | 197, 197 |
| Ảnh kiểm thử cũ, `QQuickWindow::grabWindow()` | 255, 255 | 197, 197 |
| Ảnh kiểm thử mới, `contentItem()->grabToImage()` | 197, 197 | 197, 197 |

Trong vùng 253 × 70 pixel bắt đầu tại (278, 106), bao trọn thân 15 nét,
ảnh kiểm thử mới khớp từng pixel RGB với ảnh màn hình ở cả hai thời điểm.
Phép đo cũ còn tính cả đường kẻ lề là mực. Lấy giấy chưa viết làm mốc
giúp phát hiện cả trường hợp hai ảnh cùng mất toàn bộ nét.

## Kiểm chứng trên AMD Radeon 780M

Ngày 29/12/2026, Qt 6.12.1, Mesa 26.3.1, MSAA 4×. Sway dùng màn hình ảo
1920 × 1080 ở 60 Hz. Qt báo OpenGL `radeonsi` và Vulkan `RADV PHOENIX`.
Trong cả tám lần chạy `ink-tests`, bộ đếm `drm-engine-gfx` của tiến trình
ghi nhận hoạt động trên `amdgpu` tại `0000:03:00.0`.

| Bộ kiểm thử | OpenGL | Vulkan |
|---|---|---|
| Wayland và XWayland, Debug và Release, sau tối ưu | 20/20 mỗi lượt | 20/20 mỗi lượt |
| Nét mảnh, lề giấy và tẩy nét, Release, Wayland và XWayland | 16/16 cấu hình | 16/16 cấu hình |

Mỗi API chạy ba ca trên ở tỷ lệ 100%, 125%, 150% và 200%, với cả
`QSG_RENDER_LOOP=basic` và `QSG_RENDER_LOOP=threaded`.

Ở tỷ lệ hiển thị 100% và thu phóng trang 80%, `grim` chụp đầu ra của Sway
sau khi trình chiếu. Trên cả hai hệ cửa sổ và cả hai API, đếm được 15 nét
ở cả mốc 127 và 128. Vùng thân nét 253 × 70 pixel khớp từng giá trị RGB
giữa hai mốc và với cả hai cách lấy ảnh của Qt. Vùng này bắt đầu tại
(278, 106) trên XWayland và (648, 106) trên Wayland.

### Độ trễ trước khi tối ưu

[Bộ đo của Folio](../app/benchmarks/ink_benchmark.cpp) phát sự kiện bút
mô phỏng ở tần số danh định 200 Hz. Thời gian đo kết thúc khi Qt phát
`frameSwapped()`, chưa bao gồm thời gian màn hình vật lý hiển thị nét.
Trên Wayland, bản Release đạt cả 12 lượt `ink-benchmark --resume-ui` cho
mỗi API. Sau khi nghỉ 1–2 giây, lần đặt bút chậm nhất mất 4,45 ms trên
OpenGL và 1,75 ms trên Vulkan, cùng dưới ngưỡng 33,3 ms.

Chạy thêm `ink-benchmark` hai lần cho mỗi API. Mỗi lượt gồm 20 ca.
Ngưỡng đạt là P99 ≤ 33,3 ms và khoảng cách cập nhật lớn nhất ≤ 50 ms,
tính cả thời gian từ khi đặt bút đến khung đầu tiên.

| Kết quả | OpenGL lần 1 | OpenGL lần 2 | Vulkan lần 1 | Vulkan lần 2 |
|---|---:|---:|---:|---:|
| Số ca đạt | 19/20 | 18/20 | 18/20 | 19/20 |
| Đặt bút với thước kẻ trên trang dày (ms) | **56,86** | **60,41** | **51,25** | 21,15 |
| Bắt đầu nét dài trên trang trắng (ms) | 35,42 | 33,29 | **53,96** | **50,29** |
| P99 khi viết ngay sau khi tẩy một phần nét (ms) | 22,52 | **45,19** | 17,66 | 18,05 |

Các số in đậm vượt ngưỡng. Khi dùng thước, ba lần chậm đều mất 41,6–44,6 ms
ở bước đồng bộ cảnh. Bộ đo gửi nét đầu ngay sau khi bật thước, nên chưa tách
được chi phí vẽ thước khỏi các tác vụ đồng bộ khác. Với nét dài trên trang
trắng, Vulkan mất 46,3–49,0 ms ở bước chuẩn bị dựng hình. Cả hai API đều
đạt 37/40 ca. Hai lượt đo chưa đủ để kết luận API nào nhanh hơn.

### Thay đổi trong bộ dựng hình

- [Thước kẻ](../app/src/canvas/canvas.cpp) dùng phông mặc định. Ứng dụng
  yêu cầu Qt tra phông khi khởi động để lần vẽ nhãn đầu tiên không phải chờ.
- [Giấy kẻ dòng](../app/src/canvas/render/scene.cpp) thường có một dải
  đồng màu giữa hai lề trên từng hàng. Khi ảnh dùng bảng màu và mọi hàng
  đều thỏa điều kiện này, ứng dụng chỉ tải 256 cột mỗi bên lên GPU rồi kéo
  giãn phần giữa. Với giấy Letter ở độ phân giải gốc, chiều rộng ảnh tải lên
  giảm từ 2.500 xuống 512 pixel. Ảnh dùng để lưu và xuất tài liệu giữ nguyên.
- [Nét lưu đệm](../app/src/canvas/render/page_node.h) được chia thành các
  nhóm theo dải 64 mã nét gốc. Khi tẩy, ứng dụng cập nhật phần bị cắt ngay
  và chờ bút nghỉ 200 ms trước khi gộp thêm nét mới. Trong thời gian này,
  các nét mới vẫn hiển thị bên trên lớp lưu đệm và dưới văn bản.

### Độ trễ sau khi tối ưu

Chạy lại cùng bộ đo Release trên Radeon 780M với Wayland 1920 × 1080,
60 Hz, MSAA 4×. Giữ nguyên dữ liệu và ngưỡng của cả 20 ca. Mỗi lượt đều
ghi nhận bộ đếm `drm-engine-gfx` tăng trong tiến trình đo.

| Kết quả | OpenGL lần 1 | OpenGL lần 2 | Vulkan lần 1 | Vulkan lần 2 |
|---|---:|---:|---:|---:|
| Số ca đạt | 20/20 | 20/20 | 20/20 | 20/20 |
| Đặt bút với thước kẻ trên trang dày (ms) | 12,15 | 11,32 | 10,13 | 12,70 |
| Bắt đầu nét dài trên trang trắng (ms) | 12,35 | 13,09 | 10,57 | 12,29 |
| P99 khi viết ngay sau khi tẩy một phần nét (ms) | 17,31 | 15,91 | 15,94 | 16,26 |
| P99 cao nhất trong 20 ca (ms) | 17,52 | 17,35 | 17,05 | 16,62 |
| Khoảng cách cập nhật lớn nhất (ms) | 28,07 | 28,33 | 17,85 | 20,38 |

Trong bản thử chỉ chia nhóm nét, P99 sau khi tẩy trên Vulkan vẫn có lần
lên tới 51,71 ms. Hai lượt đo cuối đã bao gồm thay đổi hoãn gộp lớp.
Với `--resume-ui`, cả hai API đạt 12/12 ca. Lần đặt bút chậm nhất sau khi
nghỉ mất 3,19 ms trên OpenGL và 1,58 ms trên Vulkan.
Các số đo này chỉ phản ánh máy và tải hệ thống trong thời gian thử.

## Vì sao hai ảnh có thể khác nhau

Folio yêu cầu khử răng cưa đa mẫu (MSAA) 4× cho cả [cửa sổ](../app/src/canvas/canvas.cpp)
và [lớp mực lưu sẵn](../app/src/canvas/render/scene.cpp). Qt có thể bỏ qua
[`layer.samples`](https://doc.qt.io/qt-6.12/qml-qtquick-item.html#layer.samples-prop)
nếu thiết bị thiếu hỗ trợ. Với Qt 6.12.1, hai cách lấy ảnh xử lý mẫu khác nhau.

- **`QQuickWindow::grabWindow()`** vẽ lại một khung riêng rồi bỏ qua bước đưa
  khung đó lên màn hình (`SkipPresent`), cả khi Qt vẽ trên [luồng giao diện](https://github.com/qt/qtdeclarative/blob/v6.12.1/src/quick/scenegraph/qsgrenderloop.cpp#L803-L828)
  lẫn [luồng riêng](https://github.com/qt/qtdeclarative/blob/v6.12.1/src/quick/scenegraph/qsgthreadedrenderloop.cpp#L400-L420).
  Qt [đọc bộ đệm sau của cửa sổ](https://github.com/qt/qtdeclarative/blob/v6.12.1/src/quick/scenegraph/qsgrhisupport.cpp#L1317-L1327).
  Với OpenGL, Qt trông cậy vào [`glReadPixels` để gộp các mẫu](https://github.com/qt/qtbase/blob/v6.12.1/src/gui/rhi/qrhigles2.cpp#L3921-L3964).
- **`contentItem()->grabToImage()`** vẽ toàn bộ nội dung vào [một lớp riêng theo mật độ điểm ảnh của cửa sổ](https://github.com/qt/qtdeclarative/blob/v6.12.1/src/quick/items/qquickitemgrabresult.cpp#L277-L308).
  Khi có hỗ trợ MSAA, lớp này [kế thừa số mẫu của cửa sổ và gộp chúng vào một texture đơn mẫu](https://github.com/qt/qtdeclarative/blob/v6.12.1/src/quick/scenegraph/qsgrhilayer.cpp#L256-L330)
  trước khi [đọc lại điểm ảnh](https://github.com/qt/qtdeclarative/blob/v6.12.1/src/quick/scenegraph/qsgrhilayer.cpp#L502-L522).
  Các lần chụp vì thế dùng cùng cách gộp mẫu, kể cả khi Folio chưa lưu lớp mực.

## Cách kiểm chứng

[Phép thử `cachedCalligraphyKeepsThinStrokes`](../app/tests/canvas/ink_tests.cpp)
vẽ 15 nét dọc ở mức thu phóng 80%. Chụp giấy trống, trang có 127 mục và trang
có 128 mục. Chờ [`ready()`](https://doc.qt.io/qt-6.12/qquickitem.html#grabToImage)
mỗi lần. Nếu Wayland vừa đổi kích thước cửa sổ, chụp lại giấy trống trước
khi vẽ. Trên cùng một hàng điểm ảnh, tổng độ giảm kênh đỏ so với giấy phải
dương. Tổng chênh lệch tuyệt đối trước và sau khi lưu lớp phải dưới 5% giá trị
đó. Không đưa thao tác chụp vào đường xử lý bút vì Qt phải sao chép ảnh về CPU.

Khi nghi ngờ mất nét trên màn hình, đối chiếu thêm bằng
[`QScreen::grabWindow(window->winId())`](https://doc.qt.io/qt-6.12/qscreen.html#grabWindow)
trên X11 khi cửa sổ không bị che. [`frameSwapped()`](https://doc.qt.io/qt-6.12/qquickwindow.html#frameSwapped)
chỉ báo khung đã vào hàng đợi trình chiếu. Ảnh chụp lớp riêng không kiểm tra bước này.

Trong phiên đồ họa Linux, có thể chạy riêng ca này sau khi [build](NATIVE.md#build-and-run).

```sh
./out/app/ink-tests cachedCalligraphyKeepsThinStrokes
```

Bản Release đạt cả 16 tổ hợp OpenGL trên XWayland và Wayland, với
`QSG_RENDER_LOOP` là `basic` hoặc `threaded` và `QT_SCALE_FACTOR` là
`1`, `1.25`, `1.5` hoặc `2`. Bộ `ink-tests` chạy riêng trên XWayland đạt
18/18 ở cả Debug và Release cho OpenGL llvmpipe và Vulkan Lavapipe.

## Lựa chọn OpenGL

- **OpenGL** dùng ít GTT hơn trong [thử nghiệm 4K trên Radeon 780M](VULKAN_STRESS.md).
  Sau khi tối ưu bộ đệm theo ô, mức cao nhất quan sát được là 478 MiB
  với OpenGL và 933 MiB với Vulkan. Trung vị P99 tới Wayland của hai
  API đều gần 32 ms.
- **Qt Quick Shapes** có [`Shape.CurveRenderer`](https://doc.qt.io/qt-6.12/qml-qtquick-shapes-shape.html#rendererType-prop)
  với shader khử răng cưa độc lập với MSAA. Qt vẫn [xử lý đường vẽ trên CPU](https://doc.qt.io/qt-6.12/qml-qtquick-shapes-shape.html#asynchronous-prop).
  Nếu nét thực sự mất trên màn hình khi thiếu MSAA, có thể thử dựng
  [đường bao theo độ rộng bút](../app/src/ink/path.h) bằng cách này rồi
  so sánh với [cách cập nhật từng đoạn hiện tại](../app/src/canvas/render/stroke_node.cpp)
  trên nét dài đang viết. Chưa có lý do đổi cách dựng nét từ kết quả chụp ảnh trên.
