# Folio · Rà soát C++26 và rò rỉ bộ nhớ

## Kết quả sau khi sửa

Ngày 28/12/2026, Linux x86-64, GCC 16.2.1, Qt 6.12.1. Bảng dưới so với bản `3cf9289` trên cùng máy. Phần còn lại của báo cáo giữ nguyên bối cảnh và liên kết đến mã nguồn của bản cũ.

| Phép thử | Bản cũ | Sau khi sửa |
| --- | ---: | ---: |
| Heap đang cấp phát sau 410 lần sửa chữ, MiB | 242,41 | 144,44 |
| Heap sau khi đóng tab, MiB | 9,52 | 9,49 |
| Số ô khi nhấc bút tô chéo | 16 | 10 |
| Số ô trống trong số đó | 6 | 0 |

- **Dữ liệu cũ.** Đã bỏ tính năng ghi và phát lại. Tệp gốc, bản sao đầy đủ và bản sao lưu có thể còn [dữ liệu cũ](FORMAT.md#legacy-page-metadata). Dùng **Share editable copy** để loại dữ liệu này khỏi tệp chia sẻ.
- **Lịch sử.** [Undo và Redo](../app/src/page/editing/history.cpp) cùng dùng ngân sách ước tính 256 MiB cho trang thư viện cũ. Tài liệu độc lập tiếp tục dùng chung 256 MiB giữa các tab. Mức giảm gần 98 MiB trong phép thử sửa chữ là chênh lệch heap đang cấp phát, không phải RSS hay giới hạn RAM của ứng dụng.
- **Dựng hình.** [Bút và đường viền](../app/src/canvas/render/stroke_node.cpp) dùng chung bộ đệm theo luồng. Khi thu nhỏ đầu bút tô sáng, ô chỉ chứa đầu bút cũ được giải phóng. [Laser](../app/src/canvas/tools/laser_trail.cpp) giữ tối đa 32 đoạn, mỗi đoạn tối đa 256 điểm, hai đoạn liên tiếp chung điểm nối.
- **C++26.** Khi thư viện chuẩn hỗ trợ, `std::inplace_vector` chứa các đỉnh và danh sách khóa tài liệu. [`std::function_ref`](../app/src/support/function_ref.h) mượn hàm gọi đồng bộ. Trong phép thử riêng với lambda bắt bốn tham chiếu, đối tượng lambda rộng 32 byte. ASan đo thêm 32 byte heap trong lời gọi qua `std::function` và 0 byte qua `std::function_ref`. Đây là phép đo cấp phát cho một lambda cụ thể.
- **Tương thích.** [Kiểm thử hình học](../app/tests/canvas/ink_tests.cpp) so sánh dữ liệu đỉnh khi vẽ dần và khi dựng lại, cho hai loại nét ở bảy độ dài. Cả 14 trường hợp đều đạt trên nhánh C++26 và khi buộc dùng `std::vector`. [Quy trình CI](AUTOMATION.md#linux-appimage) kiểm tra GCC 16 riêng và giữ GCC 14 cho AppImage.

### Kiểm chứng bản sửa

- Bản Release dùng GCC 16.2.0 trong Docker đạt 21/21 nhóm CTest và kiểm tra macro của cả hai tính năng C++26. Tệp thực thi lấy từ bản này đã qua `--smoke-test` trên máy Linux dùng Qt 6.12.1.
- Sau 410 lần sửa chữ trong một trang thư viện cũ, thử hoàn tác đến hết rồi làm lại. Cả hai chiều đều thực hiện được 231 lần.
- Lặp 100 vòng mở, tạo ảnh thu nhỏ, chỉnh sửa, lưu và đóng cùng một tài liệu A8. Lịch sử và cache về 0 sau mỗi vòng. Từ vòng 10 đến 100, mọi mẫu heap lấy cách nhau 10 vòng đều là 2.506.577 byte.
- Bản Debug bật ASan và LSan, bỏ biến môi trường chọn bộ gõ trong tiến trình thử, không dùng quy tắc bỏ qua lỗi. CTest đạt 21/21 nhóm. QtTest đạt 235 mục, bỏ qua 8 mục cần GPU. Chạy riêng `ink-tests` với OpenGL và `QSG_RENDER_LOOP=basic` đạt đủ 18/18 mục. Kiểm tra khởi động và `ink_qmllint` đều đạt.
- Với `QSG_RENDER_LOOP=threaded`, 18/18 mục OpenGL đạt nhưng LeakSanitizer báo 2.840 byte trong 35 lần cấp phát khi thoát. [Chương trình đối chứng Qt](#cách-phân-biệt-cảnh-báo-từ-qt) tái hiện đúng số này với Nunito và Adwaita Sans. DejaVu Sans không tái hiện cảnh báo. Chưa chạy Windows, đo VRAM hay thử bút thật.

---

## Báo cáo trước khi sửa

Ngày 28/12/2026 · [Folio 0.2.1](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/CMakeLists.txt#L1-L5) · commit `3cf9289` · Linux x86-64, Qt 6.12.1.

### Kết luận lúc rà soát bản `3cf9289`

- **Giữ cách dùng C++26 hiện tại.** Bộ đệm đỉnh có kích thước tối đa tính được nên phù hợp với `std::inplace_vector`. [Bản dựng GCC 16 và cấu hình đóng gói GCC 14](#mức-độ-tận-dụng-c26) đi qua hai nhánh khác nhau. Chưa có phép đo chứng minh nhánh mới nhanh hơn.
- **Ưu tiên bộ nhớ của Replay.** Khi sửa cùng một đoạn chữ 410 lần, [bản có Replay giữ thêm khoảng 98 MiB trên heap](#ảnh-chữ-trong-replay). Chênh lệch giảm xuống khoảng 32 KiB sau khi đóng tab.
- **Chưa tìm thấy rò rỉ có thể quy cho mã Folio.** [LeakSanitizer đã báo lỗi](#kết-quả-sanitizer) khi thoát. Các chương trình Qt độc lập tái hiện được từng nhóm cảnh báo với số byte tương ứng. Ở cấp ứng dụng còn có [texture tô sáng trống và nét laser giữ tạm](#tô-sáng-và-laser).

## Mức độ tận dụng C++26

**Folio dùng C++26 có chọn lọc.** Qua 136 tệp `.cpp` và `.h` trong [mã ứng dụng](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src), [kiểm thử](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests) và [đo hiệu năng](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/benchmarks), điểm dùng trực tiếp C++26 xác định được là [`std::inplace_vector` khi dựng nét bút](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/canvas/render/stroke_node.cpp#L258-L290). Cấu hình đóng gói Linux hiện chọn nhánh dự phòng. Ưu tiên kiểm thử cả hai nhánh trước khi mở rộng việc dùng C++26.

[CMake](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/CMakeLists.txt#L12-L23) yêu cầu chuẩn 26, chặn tự hạ chuẩn và tắt phần mở rộng của trình biên dịch, phù hợp với [quyết định kiến trúc](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/docs/adr/0003-native-qt-quick.md). [Chế độ ngôn ngữ](https://cmake.org/cmake/help/latest/prop_tgt/CXX_STANDARD.html) và khả năng cung cấp từng API của thư viện chuẩn cần kiểm tra riêng. Folio đã làm điều này qua [`<version>` và `__cpp_lib_inplace_vector`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/canvas/render/stroke_node.cpp#L17-L21).

| Môi trường | Nhánh dựng nét và bằng chứng |
| --- | --- |
| Máy rà soát | GCC 16.2.1 và Clang 23.1.5 cùng dùng libstdc++ 16. Cả hai trả về `__cpp_lib_inplace_vector=202603L`, khớp [mã nguồn libstdc++ 16](https://raw.githubusercontent.com/gcc-mirror/gcc/releases/gcc-16/libstdc%2B%2B-v3/include/bits/version.h#L2269-L2277). Clang qua kiểm tra cú pháp riêng tệp dựng nét, với một cảnh báo về `is_trivial_v` trong header của libstdc++. |
| Linux CI và AppImage | [Dockerfile](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/packaging/linux/Dockerfile#L1-L24) chọn GCC 14. [GCC 14 có chế độ C++26](https://gcc.gnu.org/projects/cxx-status.html#cxx26), nhưng [libstdc++ 14](https://raw.githubusercontent.com/gcc-mirror/gcc/releases/gcc-14/libstdc%2B%2B-v3/include/bits/version.h) chưa định nghĩa macro này nên dùng `std::vector`. [GCC 16](https://gcc.gnu.org/gcc-16/changes.html) bổ sung `inplace_vector`. |
| Windows CI | [Workflow](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/.github/workflows/desktop.yml#L18-L58) dùng `windows-2025` và Qt cho MSVC 2022. [`/std:c++latest`](https://learn.microsoft.com/en-us/cpp/build/reference/std-specify-language-standard-version?view=msvc-170) bật những tính năng mà bộ công cụ đã triển khai. Chưa chạy Windows để xác nhận macro trên máy CI. |

Các tính năng hiện đại khác đã có từ [C++17 và C++20](https://gcc.gnu.org/onlinedocs/libstdc++/manual/status.html). Ví dụ, [`std::optional`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/ink/stroke.h#L13-L18) biểu diễn tùy chọn áp lực bút, [`std::stop_token`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sharing/output/export.cpp#L13) hỗ trợ hủy xuất ảnh, [`std::ranges` và `std::views::reverse`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sheet/pages/document_pages.cpp#L73-L91) xử lý thứ tự trang, [`std::bit_cast`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/document/objects.cpp#L159-L168) giữ mẫu bit khi ghi dữ liệu nét.

### Bộ đệm đỉnh của nét bút

[`walkPiece`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/ink/path.h#L34-L83) tạo tối đa hai dải kèm một đầu tròn hoặc sáu dải không có đầu tròn. [Mỗi dải có 6 đỉnh, mỗi đầu tròn có 60 đỉnh](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/canvas/render/stroke_node.cpp#L24-L62). Mỗi mẫu cần tối đa 72 đỉnh. [Khối lớn nhất](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/canvas/render/stroke_node.cpp#L260-L290) có 384 mẫu cộng một mẫu ở biên, nên bộ đệm chứa được **27.720 đỉnh**. Nếu thay đổi hình học làm vượt giới hạn này, [`push_back` hoặc `insert` có thể ném `std::bad_alloc`](https://eel.is/c++draft/inplace.vector.overview#4).

Trên máy thử, `readelf` báo đối tượng `mesh` của nhánh C++26 chiếm **221.764 byte (216,6 KiB)** trong vùng lưu trữ riêng của luồng (TLS). [Bộ đệm tồn tại theo vòng đời luồng](https://eel.is/c++draft/basic.stc.thread) và được dùng lại qua `mesh.clear()`. Kích thước này cố định theo luồng, không tăng theo số nét. [Chuẩn C++26](https://eel.is/c++draft/inplace.vector.overview) quy định các phần tử nằm trong chính bộ đệm. Cách này tránh cấp phát lại mảng đỉnh khi nét dài ra, đổi lại phải dành đủ chỗ cho trường hợp lớn nhất. Nhánh dự phòng có đối tượng TLS 24 byte, chưa tính vùng đỉnh cấp phát trên heap. Các số này không đo lượng RAM thường trú (RSS).

**Thử nghiệm độc lập đạt 14/14 trường hợp.** Dùng GCC 16.2.1 biên dịch [`StrokeNode::sync`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/canvas/render/stroke_node.cpp#L210) ở chế độ C++26 hai lần, lần thứ hai dùng header tạm để ẩn macro sau khi nạp `<version>`. Mỗi nhánh nhận nét zíc zắc 96, 97, 98, 384, 385, 386 và 769 mẫu. Mẫu thứ `i` tính từ 0 có tọa độ `(i, 80 × (i % 2))` và bán kính `1 + i % 5`. Với từng độ dài, dữ liệu đỉnh nối từ các nút sau khi thêm từng mẫu và nhấc bút khớp từng byte với khi dựng lại cả nét. Nét 385 mẫu tạo 27.708 đỉnh. Phép thử này kiểm tra hình học trên CPU, chưa đo độ trễ hay so sánh ảnh GPU giữa hai nhánh.

Có thể kiểm tra lại macro và kích thước TLS trên Linux với bản dựng chưa xóa bảng ký hiệu.

```sh
g++ -std=c++26 -dM -E -x c++ -include version /dev/null | grep -E '^#define (_GLIBCXX_RELEASE|__cpp_lib_inplace_vector) '
readelf -Ws -C out/app/folio | grep 'TLS.*StrokeNode::sync.*::mesh'
```

### Đề xuất tại thời điểm rà soát

1. **Giữ GCC 14 để kiểm tra khả năng tương thích và thêm một lượt dùng libstdc++ 16 có xác nhận macro.** Đưa ca 385–386 mẫu vào [`ink-tests`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/canvas/ink_tests.cpp#L455-L499) dưới dạng so sánh đỉnh chạy được trên CPU. [CTest mặc định chạy bằng phần mềm](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/CMakeLists.txt#L3-L8) nên bỏ qua hai ca so sánh ảnh GPU ở đây. Để đo riêng lợi ích của bộ đệm, so sánh hai nhánh trên cùng máy bằng [`ink-benchmark --resume-ui`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/docs/NATIVE.md#verify-the-build). [Số liệu cũ](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/docs/NATIVE.md#writing-after-a-pause) gộp nhiều thay đổi của bộ dựng nét.
2. **Chỉ cân nhắc [`std::function_ref`](https://eel.is/c++draft/func.wrap.ref) khi thư viện chuẩn trên các nền tảng đều hỗ trợ.** [`Output::pdf`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sharing/output/pdf.cpp#L134-L159) gọi hàm tải trang ngay trong vòng lặp, nên có thể mượn [hàm do nơi xuất hàng loạt truyền vào](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sharing/output/batch.cpp#L302-L318). Cần đo chi phí thực của [`std::function`](https://eel.is/c++draft/func.wrap.func.con#14) trước khi đổi. Giữ cách lưu dữ liệu theo giá trị cho [tác vụ chạy bất đồng bộ](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sheet/output/exporter.cpp#L195-L214) vì tác vụ có thể chạy sau khi hàm gọi đã trả về.

## Bộ nhớ còn được Folio giữ

### Ảnh chữ trong Replay

[Replay được gắn vào trang](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/qml/ReplayDialog.qml#L44) và [thu các lần sửa](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/playback/replay.cpp#L14-L40) ngay cả khi người dùng chưa bấm phát. [Mỗi lần sửa chữ](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/canvas/editing/objects.cpp#L37-L57) tạo [ảnh ARGB32 mới](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/page/objects/objects.cpp#L75-L119). Khi lưu trạng thái, [`snapshot()`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/replay/recording.cpp#L6-L20) bỏ ảnh đã giải mã của PNG/JPEG nhưng giữ ảnh chữ. [Giới hạn 400 lần sửa](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/replay/recording.cpp#L52-L65) đếm số khung, chưa giới hạn số byte. Những lần sửa cũ hơn được gộp vào trạng thái đầu.

**Thử đối chứng trên cùng bản dựng.** Tạo một `WritingSheet`, lưu thành tệp tạm, gọi `putText` 410 lần trên cùng một đối tượng tại (20, 20), cỡ 160 px, nội dung từ `Folio 001` đến `Folio 410`. Mỗi lần là một chỉnh sửa đã xác nhận. Cỡ chữ nằm trong [phạm vi hộp thoại](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/qml/TextDialog.qml#L23-L43). Chạy hai tiến trình, chỉ một bên gọi `replay.setSource(&ink)`. Cả hai giữ nguyên Undo và tự lưu. Đo số byte đang cấp phát bằng [`__sanitizer_get_current_allocated_bytes()`](https://github.com/llvm/llvm-project/blob/main/compiler-rt/include/sanitizer/allocator_interface.h), tính theo MiB.

| Mốc | Có Replay | Đối chứng | Chênh lệch |
| --- | ---: | ---: | ---: |
| Sau 100 lần | 67,82 | 67,82 | 0,01 |
| Sau 300 lần | 183,55 | 143,91 | 39,65 |
| Sau 410 lần và gọi `stop()` | 242,41 | 144,44 | **97,96** |
| Sau khi đóng tab | 9,52 | 9,49 | 0,03 |

Tính chênh lệch trước khi làm tròn. Sau lần 410, 400 khung và trạng thái đầu tham chiếu 401 ảnh chữ riêng biệt, tổng 232.743.776 byte (222 MiB) theo [`cacheKey()` và `sizeInBytes()`](https://doc.qt.io/qt-6/qimage.html#cacheKey). [Qt chia sẻ dữ liệu ảnh](https://doc.qt.io/qt-6/implicit-sharing.html) giữa các bản sao. Cộng 222 MiB vào [chi phí Undo](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sheet/session/document_history.cpp#L33-L44) sẽ đếm trùng. [`stop()`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/playback/replay.cpp#L118-L130) giữ bản ghi để phát lại theo [thiết kế](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/docs/NATIVE.md#replay). Khi đóng tab, số khung và số ảnh chữ trong bản ghi đều về 0. Đây là chi phí của phiên sửa dài trên cùng trang. Số đo không đại diện cho một trang viết tay thông thường.

**Đề xuất cũ, đã thay đổi sau khi bỏ Replay.** Thử giữ nội dung và định dạng chữ, dựng lại ảnh khi [`Frame::apply`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/replay/recording.cpp#L29-L49) cần hiển thị. Kiểm tra vị trí, tỉ lệ, màu, chữ tiếng Việt, [GIF xuất ra](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/replay/gif.cpp#L80-L123) và CPU lúc phát. Bổ sung trường hợp chữ qua mốc 400 vào [kiểm thử Replay](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/playback/replay_tests.cpp), tương tự [kiểm thử ảnh](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/replay/recording_tests.cpp#L10-L33).

### Tô sáng và laser

- **Tô sáng.** Dùng dữ liệu [ca nét chéo](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/canvas/ink_tests.cpp#L356-L374) trên trang 1.024 × 1.024, bán kính 8, alpha 61. Gọi `sync(true)` ở (20, 20), thêm thẳng (1.000, 1.000) trong khung kế rồi `sync(false)`. Cả OpenGL và phần mềm đều giữ 16 ô sau khi nhấc bút. Khi dựng lại cùng nét chỉ còn 10 ô. Trên phần mềm, quét alpha cho thấy 6 ô trong suốt hoàn toàn, chiếm **1.467.688 byte** pixel. Cập nhật từng bước 20 đơn vị giữ 10 ô và không có ô trống. Chưa đo bộ nhớ vật lý của GPU.
- [`Highlight::sync`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/canvas/render/stroke_node.cpp#L126-L152) chỉ lọc ô không giao với nét khi dựng lại. [`tiles.clear()`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/canvas/render/stroke_node.cpp#L186-L195) giải phóng ảnh làm việc, còn nút con vẫn giữ texture. Nên kiểm thử đường vẽ trực tiếp và thử bỏ qua **ô mới** không giao với cả phần nét đã ổn định lẫn đầu bút. Ô cũ vẫn phải cập nhật để xóa dấu đầu bút trước đó.
- **Laser.** Gọi [`begin` và `finish`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/canvas/tools/laser_trail.cpp#L20-L58) mỗi 100 ms. Sau 10, 20, 30 lượt có lần lượt 10, 20, 30 nút `Beam`. Sau khi nghỉ 1.900 ms còn 0. Nét mới khởi động lại hiệu ứng trước khi độ mờ bắt đầu đổi ở mốc 1.200 ms. Các nút có thể tăng trong chuỗi liên tục và được dọn khi hiệu ứng kết thúc, phù hợp với [kiểm thử đang có](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/canvas/editing_tests.cpp#L268-L305).

### Vòng đời tài nguyên

| Phạm vi | Bằng chứng từ mã nguồn và phép thử |
| --- | --- |
| Trang, ảnh thu nhỏ, Undo | [Cache](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sheet/pages/preview.cpp#L9-L33) tính chi phí tối đa 192 MiB cho trang và 64 MiB cho ảnh. [Undo/Redo](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sheet/session/session.h#L10-L24) có ngân sách riêng 256 MiB. [Đóng tab](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sheet/session/documents.cpp#L223-L244) gọi `forgetHistory` và xóa cache. Đây là [chi phí ước tính](https://doc.qt.io/qt-6/qcache.html#totalCost), không phải trần RSS. |
| Cây dựng hình | [Folio bật quyền sở hữu texture](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/canvas/render/scene.cpp#L157-L167). Khi thay texture, cả [Qt mặc định](https://github.com/qt/qtdeclarative/blob/v6.12.1/src/quick/scenegraph/util/qsgdefaultimagenode.cpp#L98-L105) và [Qt phần mềm](https://github.com/qt/qtdeclarative/blob/v6.12.1/src/quick/scenegraph/adaptations/software/qsgsoftwarepublicnodes.cpp#L33-L44) đều xóa texture cũ. [PageNode](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/canvas/render/page_node.h#L13-L58) gắn nút vào [cây có sở hữu](https://doc.qt.io/qt-6/qsgnode.html#Flag-enum). [Lớp trang cũ](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/canvas/canvas.cpp#L70-L89) được giữ tối đa một lớp khi chuyển trang trong lúc chạm bút. |
| Tác vụ nền | [WritingSheet](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sheet/writingsheet.cpp#L16-L21), [Workspace](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/workspace/jobs.cpp#L65-L70) và [Exporter](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sheet/output/exporter.cpp#L39-L45) đợi các công việc chính khi hủy. [Ảnh thu nhỏ](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sheet/pages/preview.cpp#L124-L186) và [xem trước xuất](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sheet/output/exporter.cpp#L195-L223) dùng tín hiệu hủy và callback gắn với đối tượng. Tác vụ đã xếp hàng có thể giữ bản sao tạm đến khi kiểm tra hủy. |
| Tệp và thư viện C | Đã kiểm tra cách giải phóng tài nguyên của [SQLite và câu lệnh](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/document/database.h#L7-L49), [SQLite backup](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/document/document.cpp#L229-L241), [ZIP đọc](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sharing/archive/import_note.cpp#L36-L55), [ZIP ghi](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sharing/archive/export_note.cpp#L14-L22) và [đóng gói](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/sharing/archive/export_note.cpp#L86-L90), [zlib](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/page/format/png.cpp#L81-L108), [bảng màu](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/replay/gif.cpp#L23-L45) và [GIF](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/replay/gif.cpp#L74-L125). Chưa thấy đường trả lỗi thông thường bỏ qua giải phóng. Chưa mô phỏng lỗi cấp phát. |

**Thử lặp trong một tiến trình.** Mở lại cùng tệp A8, đợi [ảnh thu nhỏ](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/sheet/documents_tests.cpp#L58-L85), chèn chữ, Undo, Redo, Undo, lưu và đóng tab. Cả 100 lần đều còn một tab trống, cache và lịch sử bằng 0, Replay không còn khung. Lấy mẫu sau mỗi 10 vòng từ vòng 10 đến 100, heap đang cấp phát giữ ở 2.509.022 byte. [Bộ đo 10 tệp × 1.000 trang](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/benchmarks/ink_benchmark.cpp#L285-L338) cũng báo `cache_bytes=0`, `undo_bytes=0` khi đóng hết. Vẫn còn ảnh nền trang trống 8.087.500 byte. Kết quả LeakSanitizer khi tiến trình thoát được tách riêng bên dưới.

## Kết quả sanitizer

Dựng mới bằng CMake 4.5.1, GCC 16.2.1, Qt 6.12.1, Debug `-O0 -g1 -fno-omit-frame-pointer -fsanitize=address`. [AddressSanitizer](https://gcc.gnu.org/onlinedocs/gcc/Instrumentation-Options.html#index-fsanitize_003daddress) kiểm tra truy cập bộ nhớ, [LeakSanitizer](https://clang.llvm.org/docs/LeakSanitizer.html) kiểm tra rò rỉ khi thoát. Không dùng danh sách loại trừ. Một chương trình đối chứng cố ý bỏ quên 73 byte đã bị báo đúng 73 byte. Dùng thư mục dữ liệu thử riêng. Không thay đổi bộ gõ hay trình kết xuất của phiên desktop.

| Lượt chạy | Kết quả chức năng | Khi tiến trình thoát |
| --- | --- | --- |
| [CTest](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/CMakeLists.txt), offscreen/software, `QT_IM_MODULE=fcitx` | 239 mục QtTest đạt, 8 mục GPU bỏ qua. CTest đạt 17/23 | `workspace`, `documents`, `exporter`, `editing`, `replay`, `ui` cùng báo 1.736 byte trong 21 lần cấp phát mỗi tiến trình |
| Cùng bản dựng, bỏ biến chọn bộ gõ trong tiến trình thử | **23/23 CTest đạt**, cùng 239 mục QtTest và 8 mục GPU bỏ qua | Không có báo cáo ASan/LSan |
| [`folio --smoke-test`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/src/main.cpp#L48-L85) với cả hai cấu hình bộ gõ | Đạt cả hai | Không có báo cáo ASan/LSan |
| [`ink-tests`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/tests/canvas/ink_tests.cpp), OpenGL, `threaded` | 15/15 mục QtTest, chạy đủ 8 mục GPU | Mã thoát 1, 2.840 byte trong 35 lần cấp phát |
| `ink-tests`, OpenGL, `basic` | 15/15 mục QtTest | Mã thoát 0, không có báo cáo ASan/LSan |
| [`ink-benchmark --documents --fixed`](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/benchmarks/ink_benchmark.cpp#L445-L457), OpenGL | Đóng hết các tab thử nghiệm, đạt các ngưỡng bộ đếm bộ nhớ | Hai lượt `threaded` cùng báo 5.680 byte/70 lần. Lượt `basic` báo 3.024 byte/37 lần. Cả ba trả mã 1 |

Các tổng QtTest tính cả khởi tạo và kết thúc. Các lượt OpenGL chạy offscreen trên AMD Radeon 780M, Mesa 26.3.1, không chọn Fcitx. Không dùng thời gian Debug có sanitizer để kết luận về độ trễ bản phát hành.

### Cách phân biệt cảnh báo từ Qt

1. **Bộ gõ.** Dấu vết chứa `libfcitx5platforminputcontextplugin.so` và `QFileSystemWatcher`. Chương trình chỉ có `QGuiApplication`, một `QWindow` và hẹn thoát sau 700 ms tái hiện 1.736 byte/21 lần với `fcitx5-qt 5.1.17`. Cùng chương trình khi bỏ `QT_IM_MODULE` hoặc chọn `compose` trả mã 0. Phép thử này tách phụ thuộc theo môi trường, không yêu cầu người dùng tắt bộ gõ.
2. **Phông chữ.** Dấu vết 2.840 byte gồm 48 byte trực tiếp từ QtGui và 2.792 byte gián tiếp, có `FT_Init_FreeType`. Trong [Qt 6.12.1](https://github.com/qt/qtbase/blob/v6.12.1/src/gui/text/freetype/qfontengine_ft.cpp#L106-L150), dữ liệu FreeType gắn với từng luồng. [Khi dọn dữ liệu phông biến thiên](https://github.com/qt/qtbase/blob/v6.12.1/src/gui/text/freetype/qfontengine_ft.cpp#L408-L415), mã lại gọi `qt_getFreetype()`. [Qt xử lý ô lưu trữ được tạo lại trong lúc hủy](https://github.com/qt/qtbase/blob/v6.12.1/src/corelib/thread/qthreadstorage.cpp#L133-L166). Đây là cơ chế phù hợp với dấu vết lúc luồng kết thúc.
3. **Đối chứng phông chữ.** Trong chương trình chỉ liên kết QtGui và QtCore, tạo `QThreadStorage<QRawFont *>` trước khi nạp phông. Mỗi luồng tạo một `QRawFont` trong đó, nạp phông cỡ 28 và gọi `alphaMapForGlyph` cho chữ a. Để Qt dọn khi luồng thoát tái hiện 2.840 byte với một luồng và 5.680 byte với hai luồng liên tiếp. [Nunito của Folio](https://github.com/DamPhuQuy/Folio/blob/3cf9289857a01eaa89270c278d3e259fde9c32a8/app/qml/Main.qml#L16-L19) và Adwaita Sans đều tái hiện, DejaVu Sans không tái hiện. Gọi `setLocalData(nullptr)` trước khi kết thúc luồng trong chương trình thử loại bỏ cảnh báo. Hai địa chỉ tương đối trong QtGui của ca một luồng khớp `ink-tests` (`0x6dec8e`, `0x6f3071`). Không suy ra số byte này tăng theo mỗi nét hoặc mỗi trang.
4. **Qt Quick.** 184 byte còn lại ở lượt `basic` của bộ đo tài liệu xuất phát từ `QSGDefaultRenderContext::initialize`. Một cửa sổ QML độc lập chỉ có `Window` và `Text`, chờ hiển thị rồi gọi `grabWindow()`, cũng báo 184 byte/2 lần ở `basic`, trả mã 0 ở `threaded`. Chưa xác định nguyên nhân sâu hơn của 184 byte này.

### Chạy lại trên Linux

Chạy tại gốc kho, trong một phiên có OpenGL. Mỗi lệnh thử độc lập. Giữ lại mã thoát và đầu ra lỗi, kể cả khi QtTest đã báo đủ số mục đạt.

```sh
d=$(mktemp -d)
cmake -S app -B "$d/build" -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS_DEBUG="-g1 -O0 -fno-omit-frame-pointer -fsanitize=address"
cmake --build "$d/build" --parallel 4
(
  mkdir -p "$d/home"
  export HOME="$d/home" XDG_CONFIG_HOME="$d/home/config" XDG_DATA_HOME="$d/home/data"
  export XDG_CACHE_HOME="$d/home/cache" XDG_STATE_HOME="$d/home/state"
  export ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 QT_FORCE_STDERR_LOGGING=1
  export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software
  unset LSAN_OPTIONS QT_QPA_PLATFORMTHEME QT_STYLE_OVERRIDE QT_IM_MODULE QT_IM_MODULES
  QT_IM_MODULE=fcitx "$d/build/folio" --smoke-test
  QT_IM_MODULE=fcitx ctest --test-dir "$d/build" -j 2 -V --no-tests=error
  ctest --test-dir "$d/build" -j 2 -V --no-tests=error
  "$d/build/folio" --smoke-test
  unset EGL_PLATFORM
  export QT_QUICK_BACKEND=rhi QSG_RHI_BACKEND=opengl
  for loop in threaded basic
  do
    QSG_RENDER_LOOP="$loop" "$d/build/ink-tests"
    QSG_RENDER_LOOP="$loop" "$d/build/ink-benchmark" --documents --fixed
  done
)
```

**Giới hạn.** Các phép thử đối chứng và lặp theo kịch bản trên dùng chương trình tạm riêng, chưa đưa vào CTest. Chưa chạy Windows, kiểm tra bút thật, theo dõi VRAM hoặc thử viết liên tục nhiều giờ. ASan chỉ được bật khi biên dịch dự án và chương trình đối chứng, không biên dịch lại Qt hay trình điều khiển. Kết quả sạch ở một cấu hình chỉ áp dụng cho các đường chạy đã thử.
