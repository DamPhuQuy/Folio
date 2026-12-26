# Desktop architecture

Folio is a [Qt Quick application](adr/0003-native-qt-quick.md).
[main.cpp](../app/src/main.cpp) loads [Main.qml](../app/qml/Main.qml),
then reopens the last library. The smoke test exits before opening a library.

## Where to make a change

The [C++ build](../app/src/CMakeLists.txt) defines five static libraries.
They use Qt Core and Gui types and can run independently of Qt Quick.
Headers live beside their implementations. Local includes start at
`app/src`, as in `#include "page/codec.h"`.

| Module | Responsibility | CMake target |
| --- | --- | --- |
| [ink](../app/src/ink/) | Pen pressure, stroke geometry, hit testing, cutting and painting | `folio_strokes` |
| [page](../app/src/page/) | Paper, objects, selection, edit history and the [editable PNG format](FORMAT.md) | `folio_page` |
| [library](../app/src/library/) | Notes, folders, page order, file validation and storage | `folio_library` |
| [sharing](../app/src/sharing/) | Image and PDF exports, editable archive import and export | `folio_sharing` |
| [replay](../app/src/replay/) | Recording edits, applying frames and encoding GIFs | `folio_replay` |

The [Qt Quick target](../app/CMakeLists.txt) registers three QML types.
[Canvas](../app/src/canvas/) handles input, gestures and scene graph updates.
[WritingSheet](../app/src/sheet/) coordinates library navigation and background
work. [Replay](../app/src/playback/) plays live edits and saved recordings.
[QML files](../app/qml/) own the viewport, toolbars, shortcuts and dialogs.

## From pen contact to page

[Tablet events](../app/src/canvas/input.cpp) reach the canvas before Qt Quick
can convert them to mouse events. The [ink model](adr/0002-single-ink-engine.md)
stores a position and radius per sample. Drawing and erasing share the same
[path geometry](../app/src/ink/path.h). A gesture commits one edit to
[history](../app/src/page/history.cpp) and signals the change to the recorder.
The render cache never replaces the editable strokes.

### Rendering and ownership

On page load the [scene graph](../app/src/canvas/scene.cpp) sizes the paper
texture for the current zoom and device pixel ratio. A small view can use a
filtered preview. Zooming beyond its resolution replaces it with the original
image once. The document keeps the original pixels for saving and export.

The [highlighter](../app/src/canvas/stroke_node.cpp) keeps the settled stroke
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

## From page to library

[Autosave](../app/src/sheet/autosave.cpp) gives the worker a snapshot so
writing can continue. The [page store](../app/src/library/page_store.cpp)
saves the PNG before the index. Navigation and [PDF export](../app/src/sharing/pdf.cpp)
use the same page loader. Importing an older library creates a
[separate copy](adr/0004-copy-library-on-import.md).

## Checking changes

[Tests](../app/tests/) follow the source directories. The
[dependency test](../app/tests/dependencies.cmake) checks the direction of
local C++ includes. For example, sharing can use the library, but the library
cannot include sharing or the UI. See [verification](NATIVE.md#verify-the-build)
for CTest, GPU comparisons and the [ink benchmark](../app/benchmarks/ink_benchmark.cpp).
