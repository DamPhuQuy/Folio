# Folio documentation

| Topic | Guide |
| --- | --- |
| Build, run and install | [Desktop setup](NATIVE.md#build-and-run) |
| Write, organize, import and share | [Using Folio](NATIVE.md#save-and-reopen-notes) |
| Verify rendering and measure input latency | [Tests and benchmarks](NATIVE.md#verify-the-build) |
| Standalone documents, legacy PNGs and editable archives | [Note format](FORMAT.md) |
| Components and design decisions | [Architecture](ARCHITECTURE.md) |
| C++26 and memory measurements (Vietnamese) | [Kiểm tra bộ nhớ](CPP26_MEMORY.md) |
| Automated checks | [Testing a staged installation](AUTOMATION.md) |
| Handwriting terminology | [Glossary](../GLOSSARY.md) |

## Diagrams and navigation · v0.6.0

[Label shapes, connect them with arrows and group or lock objects](NATIVE.md#insert-and-edit)
on a canvas or paper page. [Find typed text](NATIVE.md#find-typed-text) with
`Ctrl+F` or use the [minimap](NATIVE.md#write-on-a-canvas) to move around a
canvas. Use Folio 0.6.0 or later to preserve the [editing rules](FORMAT.md#groups-locks-and-connectors)
when changing a diagram.

## Canvas and pen input · v0.5.0

New notes open on a [continuous canvas](NATIVE.md#write-on-a-canvas).
Choose **New paper note** to write on pages. See [sharing a note](NATIVE.md#share-a-page-or-note)
for whole-canvas exports and [the file format](FORMAT.md#standalone-document)
for compatibility with earlier versions. The [writing guide](NATIVE.md#try-writing)
explains how Folio smooths handwriting while showing ink at the latest contact.

## Editing handwritten notes · v0.4.0

These Vietnamese documents cover the changes in Folio v0.4.0.
The [Linux baseline](editing/VERIFICATION.md#m0--đối-chứng-linux) records
the initial measurements and outstanding issues before feature work.
The [M1 checks](editing/VERIFICATION.md#m1--sao-chép-cắt-và-phục-hồi) cover
selection sharing, source recovery and a repeat of the dense-page benchmark.
The [M2 checks](editing/VERIFICATION.md#m2--dán-nhóm-giữa-trang-và-tab) cover
editable paste, recovery during destination writes and OpenGL measurements.
The [M3–M6 checks](editing/VERIFICATION.md#m3m6--chỉnh-sửa-và-tích-hợp-trên-linux)
cover rotation, stylus buttons, on-page text, Vietnamese input and the
round trip through Folio v0.3.1 on Linux.
The [OpenGL measurements](editing/PERFORMANCE.md) explain how to compare
the two versions and distinguish Qt submission from Wayland presentation.
The [package checks](editing/VERIFICATION.md#m8--appimage-linux-x86-64)
cover the Linux AppImage, compatibility with v0.3.1 and the Windows ZIP.
See the [remaining limitations](editing/VERIFICATION.md#v39--lỗi-và-giới-hạn-còn-lại)
for hardware and input methods that still need testing.

- [Khảo sát tính năng còn thiếu ở v0.3.1](FEATURE_GAPS.md)
- [Đặc tả chỉnh sửa ghi chú · Q01–Q43](editing/SPEC.md)
- [Kế hoạch triển khai · M0–M8](editing/PLAN.md)
- [Ma trận nghiệm thu · V01–V40](editing/VERIFICATION.md)

## Standalone document workflow

The development build uses `.folio` files. The following Vietnamese documents
record the agreed behavior, implementation milestones and measured results.

- [Đặc tả tài liệu và không gian viết · Q01–Q45](documents/SPEC.md)
- [Kế hoạch triển khai và nghiệm thu · M0–M8](documents/PLAN.md)
- [Kết quả kiểm chứng trên Linux](documents/VERIFICATION.md)

## Personal settings

These Vietnamese documents cover the agreed design, implementation and
acceptance checks for the development build. See [Using Settings](NATIVE.md#personalize-folio)
for the desktop controls.

- [Đặc tả Settings · Q01–Q50](settings/SPEC.md)
- [Kiến trúc và lưu cấu hình](settings/ARCHITECTURE.md)
- [Kế hoạch triển khai · M0–M8](settings/PLAN.md)
- [Ngưỡng và cách đo hiệu năng](settings/PERFORMANCE.md)
- [Ma trận nghiệm thu](settings/VERIFICATION.md)

[Project overview](../README.md)
