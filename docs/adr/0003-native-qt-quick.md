# Qt Quick and C++26

Qt Quick provides the desktop window, controls and graphics backend. C++
handles tablet input, history, stroke geometry and files. QML lays out the
controls and the page. CMake builds the application and embeds its QML.

Use C++26 mode across the desktop builds. Qt 6.12.1 provides the scene
graph APIs for reusing vertex storage while a stroke grows. Keep the file
format and ownership of the autosave snapshot independent of the renderer.

Measure writing with autosave and replay enabled so that pauses caused by
background work appear in the benchmark.
