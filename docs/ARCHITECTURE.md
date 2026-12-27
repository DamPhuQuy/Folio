# Desktop architecture

Folio is a [Qt Quick application](adr/0003-native-qt-quick.md).
[main.cpp](../app/src/main.cpp) loads [Main.qml](../app/qml/Main.qml),
then opens a requested file, resumes the last document or leaves a new
draft ready for input. The smoke test uses a temporary file.

## Where to make a change

The [C++ build](../app/src/CMakeLists.txt) defines seven static libraries.
They use Qt Core and Gui types and can run independently of Qt Quick.
Headers live beside their implementations. Local includes start at
`app/src`, as in `#include "page/format/codec.h"`.

| Module | Responsibility | CMake target |
| --- | --- | --- |
| [settings](../app/src/settings/) | User preferences, validation, theme files and portable profiles | `folio_settings` |
| [ink](../app/src/ink/) | Pen pressure, stroke geometry, hit testing, cutting and painting | `folio_strokes` |
| [page](../app/src/page/) | Paper, objects, selection, edit history and the [editable PNG format](FORMAT.md) | `folio_page` |
| [document](../app/src/document/) | SQLite schema, revision checks, file identity, named snapshots and filename rules | `folio_document` |
| [workspace](../app/src/workspace/) | Migration, local history, backup and restore | `folio_workspace` |
| [library](../app/src/library/) | Notes, folders, page order, file validation and storage | `folio_library` |
| [sharing](../app/src/sharing/) | Image and PDF exports, editable archive import and export | `folio_sharing` |
| [replay](../app/src/replay/) | Recording edits, applying frames and encoding GIFs | `folio_replay` |

The [Qt Quick target](../app/CMakeLists.txt) registers the UI-facing QML types.
[Canvas](../app/src/canvas/) handles input, gestures and scene graph updates.
[WritingSheet](../app/src/sheet/) coordinates document sessions, page navigation and background saves. [Replay](../app/src/playback/) plays live edits and saved recordings.
[QML files](../app/qml/) own the viewport, toolbars, shortcuts and dialogs.

## From pen contact to page

[Tablet events](../app/src/canvas/input/input.cpp) reach the canvas before Qt Quick
can convert them to mouse events. The [ink model](adr/0002-single-ink-engine.md)
stores a position, radius and optional pressure per sample. Drawing and erasing share the same
[path geometry](../app/src/ink/path.h). A gesture commits one edit to
[session history](../app/src/sheet/session/document_history.cpp) and signals the change to the recorder.
The render cache never replaces the editable strokes.

### Rendering and ownership

On page load the [scene graph](../app/src/canvas/render/scene.cpp) sizes the paper
texture for the current zoom and device pixel ratio. A small view can use a
filtered preview. Zooming beyond its resolution replaces it with the original
image once. The document keeps the original pixels for saving and export.

The [highlighter](../app/src/canvas/render/stroke_node.cpp) keeps the settled stroke
and a display image for each active tile. Only the region touched by the
previous tip, the new tip and the newly settled segment needs resampling.
Qt uploads a replacement texture only when the tile changes. Pen lift releases
the working images.

Qt parents own the canvas tools and laser beams. A `QPointer` tracks the
current beam and the active input device across destruction. Scene graph nodes
own their children, and image nodes own their textures. The stroke index
borrows node pointers on the render thread. Outside that tree, the library lock
and replay decoder each have one owner through `std::unique_ptr`. Paper edits
share the same snapshot with undo history so that swapping the paper also
updates the snapshot used for redo.

## Settings and window sessions

[Main.qml](../app/qml/Main.qml) connects the local [profile](../app/src/settings/settings.cpp)
to the workspace and writing surface. It loads the [settings dialog](../app/qml/settings/SettingsDialog.qml)
on demand. The canvas caches pen and cursor parameters, defers changes until
the end of contact, and retains the original stroke geometry. Adaptive display
colors are confined to the canvas, page previews and live replay.

The profile and custom themes live under `Settings/` in Folio's local data
directory. Writers lock the profile, merge changed fields and publish with
`QSaveFile`. Backup preferences and recent documents remain in QSettings.
The [session store](../app/src/sheet/session/session_store.cpp) holds paths, page
identifiers, tools and viewport positions separately. A process lock reserves
the session for the primary window. Only the selected tab needs a decoded page.
Safe mode and direct file launches skip automatic restoration.

## From pen lift to disk

[Autosave](../app/src/sheet/session/autosave.cpp) passes a stable page and file
revision to a background writer. A later edit marks the active page dirty
again. Navigation flushes before replacing the active page. On failure the
latest page stays in memory and the writer attempts a local recovery draft.
[SQLite](../app/src/document/document.cpp) checks each write against
the selected file. The old [page store](../app/src/library/pages/page_store.cpp)
and [archive reader](../app/src/sharing/archive/import_note.cpp) remain available
to the [converter](../app/src/workspace/recovery/migration.cpp).

Each tab owns its lock and undo history. The [viewport](../app/qml/PageView.qml)
uses one active canvas. Visible neighbors and thumbnails use a low-priority
worker and [bounded caches](../app/src/sheet/pages/preview.cpp). The independent
history budget counts edits across open tabs. [Workspace](../app/src/workspace/workspace.cpp)
watches files and drives [history and backup jobs](../app/src/workspace/jobs.cpp).

[Export](../app/src/sheet/output/exporter.cpp) captures the active page and
selected order before launching a [batch](../app/src/sharing/output/batch.cpp).
It publishes complete files independently and withholds an incomplete
merged PDF. The UI can keep editing while the worker renders.

## Checking changes

[Tests](../app/tests/) follow the source directories. The
[dependency test](../app/tests/dependencies.cmake) checks the direction of
local C++ includes. For example, sharing can use the library, but the library
cannot include sharing or the UI. See [verification](NATIVE.md#verify-the-build)
for CTest, GPU comparisons and the [ink benchmark](../app/benchmarks/ink_benchmark.cpp).
