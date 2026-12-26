# Desktop architecture

Folio is a single [Qt Quick application](adr/0003-native-qt-quick.md).
The build definition lives in [app/CMakeLists.txt](../app/CMakeLists.txt).

## From pen contact to page

[main.cpp](../app/main.cpp) starts Qt, loads [Main.qml](../app/Main.qml)
and reopens the last library. The startup smoke test exits before opening it.
The QML interface provides the toolbar, page viewport, dialogs and keyboard
shortcuts.

[Canvas](../app/canvas.cpp) handles tablet events before Qt Quick can
convert them to mouse events. [Stroke](../app/stroke.cpp) filters the
path, adjusts the nib to direction and pressure and generates the geometry
for each mark. The [ink model](adr/0002-single-ink-engine.md) stores a
position and radius per sample. Edits operate on individual objects even
when the application caches the rendered page.

## From page to library

[WritingSheet](../app/writingsheet.cpp) coordinates the active page,
undoable edits, navigation, replay and background saves.
[Library](../app/library.cpp) validates folders, indexes and page paths.
Importing an older library creates a [separate copy](adr/0004-copy-library-on-import.md).

[Page](../app/page.cpp) reads and writes the [editable PNG format](FORMAT.md).
[Exchange](../app/exchange.cpp) handles editable note archives.
[Export](../app/export.cpp) renders pictures and PDFs.
[Replay](../app/replay.cpp) records session edits and handles saved GIFs.

See [verification](NATIVE.md#verify-the-build) for the automated tests and
[desktop targets](adr/0001-native-desktop-migration.md) for the reference hardware.
