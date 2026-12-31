# Desktop architecture

Folio is a [Qt Quick application](adr/0003-native-qt-quick.md).
[main.cpp](../app/src/main.cpp) loads [Main.qml](../app/qml/Main.qml),
then opens a requested file, resumes the last document or leaves a new
draft ready for input. The smoke test uses a temporary file.

## Where to make a change

Start with the domain under `app/src`, then choose the folder for the task.
Keep each header beside its implementation. Use paths relative to `app/src`
for local includes, as in `#include "page/format/codec.h"`. A type shared by
several tasks, such as [Page](../app/src/page/page.h), lives at the domain root.

| Task | Start here |
| --- | --- |
| Handle a pen event or change a tool | [canvas/input](../app/src/canvas/input/), [canvas/tools](../app/src/canvas/tools/) |
| Edit a selection or insert an object | [canvas/editing](../app/src/canvas/editing/), [page/editing](../app/src/page/editing/), [page/objects](../app/src/page/objects/) |
| Draw the page or change its background | [canvas/render](../app/src/canvas/render/), [page/paper](../app/src/page/paper/) |
| Open a tab, autosave or restore a session | [sheet/session](../app/src/sheet/session/) |
| Move pages or update thumbnails | [sheet/pages](../app/src/sheet/pages/) |
| Export a selection or merge PDFs | [sheet/output](../app/src/sheet/output/) captures the selection, [sharing/output](../app/src/sharing/output/) writes the files |
| Read an older library or import an archive | [library/storage](../app/src/library/storage/), [library/pages](../app/src/library/pages/), [page/format](../app/src/page/format/), [sharing/archive](../app/src/sharing/archive/) |
| Back up, restore or convert documents | [workspace/recovery](../app/src/workspace/recovery/) |
| Validate or persist preferences | [settings/profile](../app/src/settings/profile/) |

## Build targets

The [C++ build](../app/src/CMakeLists.txt) defines seven static libraries
that can run independently of Qt Quick.

| Module | Responsibility | CMake target |
| --- | --- | --- |
| [settings](../app/src/settings/) | User preferences, validation, theme files and portable profiles | `folio_settings` |
| [ink](../app/src/ink/) | Pen pressure, stroke geometry, hit testing, cutting and painting | `folio_strokes` |
| [page](../app/src/page/) | Paper, objects, selection, edit history and the [editable PNG format](FORMAT.md) | `folio_page` |
| [document](../app/src/document/) | SQLite schema, revision checks, file identity, named snapshots and filename rules | `folio_document` |
| [workspace](../app/src/workspace/) | Migration, local history, backup and restore | `folio_workspace` |
| [library](../app/src/library/) | Notes, folders, page order, file validation and storage | `folio_library` |
| [sharing](../app/src/sharing/) | Image and PDF exports, editable archive import and export | `folio_sharing` |

Settings, workspace and sharing use [FunctionRef](../app/src/support/function_ref.h)
to borrow synchronous callbacks for the duration of a call. Where available,
`std::function_ref` avoids an owning copy of the callable. Queued work
captures the data it needs by value.

The [Qt Quick target](../app/CMakeLists.txt) registers the UI-facing QML types.
[Canvas](../app/src/canvas/) handles input, gestures and scene graph updates.
[WritingSheet](../app/src/sheet/) coordinates document sessions, page navigation and background saves.
[QML files](../app/qml/) own the viewport, toolbars, shortcuts and dialogs.

## From pen contact to page

[Tablet events](../app/src/canvas/input/input.cpp) reach the canvas before Qt Quick
can convert them to mouse events. The [ink model](adr/0002-single-ink-engine.md)
stores a position, radius and optional pressure per sample. Drawing and erasing share the same
[path geometry](../app/src/ink/path.h). A gesture commits one edit to
[session history](../app/src/sheet/session/document_history.cpp).
The render cache never replaces the editable strokes.

The [pen button handler](../app/src/canvas/input/input.cpp) reconciles the
reported button mask with individual transitions. This covers a side button
released in the same packet as the pen tip. It defers temporary tool changes
until the next stroke and clears held buttons when the window loses focus.

### Editing a selection

[Selection tools](../app/qml/SelectionTools.qml) operate on the active
canvas. The [page transforms](../app/src/page/editing/selection.cpp) compute
the size and position of the whole group before replacing any objects. A
rotation uses the original samples at the start of the gesture. The
[text editor](../app/qml/TextEditor.qml) keeps its draft outside the page
until Apply and uses the same [line breaks](FORMAT.md#text-wrapping-in-schema-1)
for display, export and older readers.

The [clipboard owner](../app/src/sheet/output/output.cpp) keeps editable
objects in a process-local MIME data instance. The public format of a
selection is a transparent PNG. The [renderer](../app/src/page/objects/paint.cpp)
paints objects in their usual order, subtracting coverage from unselected
objects. Replacing the clipboard, even with the same PNG, drops the editable
selection. Before cutting, Folio writes and verifies a source page in
`History/Cuts`. This copy survives clipboard changes and process exit.

### Rendering and ownership

On page load the [scene graph](../app/src/canvas/render/scene.cpp) sizes the paper
texture for the current zoom and device pixel ratio. A small view can use a
filtered preview. Zooming beyond its resolution replaces it with the original
image once. The document keeps the original pixels for saving and export.
When two pages have identical indexed paper, Folio reuses the texture if
the palette, pixel data, display resolution, reduction and adaptive colors
match. The reference image shares pixels with the active page.

Paper sits below a separate ink layer. At a zoom that fits the cache, a
whole-page drag moves the ink texture. A large paste of ink over an existing
page can move its own cached layer. Other selections transform individual
nodes. On oversized pages and cropped pages of short strokes, visible
tiles use the inverse transform to identify
strokes entering each tile. On release, Folio rebuilds the affected geometry
from the committed samples. The [stroke renderer](../app/src/canvas/render/stroke_node.cpp)
shares indexed vertices across adjacent strips and within each round cap.
Only the last chunk of a growing stroke needs rebuilding. Completed chunks
retain their triangles as new samples arrive.

On Wayland, the canvas marks each tablet edit dirty immediately. If another
window update arrives while Qt is submitting the ink frame, the canvas
requests a single update after `afterFrameEnd`. A 20 ms timer retries an
outstanding tip update when the compositor callback is late.

The [highlighter](../app/src/canvas/render/stroke_node.cpp) keeps the settled stroke
and a display image for each active tile. While writing, these images grow
in 128-pixel steps within each 256-pixel tile, clipped at the page edge.
Only the region touched by the previous tip, the new tip and the newly
settled segment needs resampling.
Qt uploads a replacement texture only when the tile changes. Pen lift releases
the working images.

Qt parents own the canvas tools and laser beams. A `QPointer` tracks the
current beam and the active input device across destruction. Scene graph nodes
own their children, and image nodes own their textures. The stroke index
borrows node pointers on the render thread. A `std::unique_ptr` owns the
library lock. Paper edits share the same snapshot with undo history so that
swapping the paper also updates the snapshot used for redo.

## Settings and window sessions

[Main.qml](../app/qml/Main.qml) connects the local [profile](../app/src/settings/settings.cpp)
to the workspace and writing surface. It loads the [settings dialog](../app/qml/settings/SettingsDialog.qml)
on demand. The canvas caches pen and cursor parameters, defers changes until
the end of contact, and retains the original stroke geometry. Adaptive display
colors are confined to the canvas and page previews.

The profile and custom themes live under `Settings/` in Folio's local data
directory. Writers lock the profile, merge changed fields and publish with
`QSaveFile`. Backup preferences and recent documents remain in QSettings.
The [session store](../app/src/sheet/session/session_store.cpp) holds paths, page
identifiers, tools and viewport positions separately. A process lock reserves
the session for the primary window. Only the selected tab needs a decoded page.
Safe mode and direct file launches skip automatic restoration.

When the user [switches between open tabs](../app/src/sheet/session/documents.cpp),
Folio saves edits before leaving the source tab. It retains each viewport in
memory and batches the settings writes about 250 ms after the last switch,
waiting for pen lift. Closing a tab or finishing the session flushes pending
positions. A crash during the delay can leave the previous position or
startup document in settings.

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
256 MiB history budget counts edits across open tabs. In older libraries
the same limit applies to the current page. Both paths use the same
[size estimates](../app/src/page/editing/history.cpp) for strokes and images.
A move that shares pixels between the two states counts those pixels once.
[Workspace](../app/src/workspace/workspace.cpp)
watches files and drives [history and backup jobs](../app/src/workspace/jobs.cpp).

[Export](../app/src/sheet/output/exporter.cpp) captures the active page and
selected order before launching a [batch](../app/src/sharing/output/batch.cpp).
It publishes complete files independently and withholds an incomplete
merged PDF. The UI can keep editing while the worker renders.

## Checking changes

[Tests](../app/tests/) are grouped by domain. The
[dependency test](../app/tests/dependencies.cmake) checks the direction of
local C++ includes. For example, sharing can use the library, but the library
cannot include sharing or the UI. See [verification](NATIVE.md#verify-the-build)
for CTest, GPU comparisons and the [ink benchmark](../app/benchmarks/ink_benchmark.cpp).
