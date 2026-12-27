# Folio

<img src="app/resources/folio.png" alt="Folio" width="104">

Folio is a handwriting app for Linux, Windows and macOS. Write with a
stylus or mouse, add text and pictures, and organize notes into folders
on your computer. You can move a line of handwriting, erase part of a
stroke or [replay your edits](docs/NATIVE.md#replay).

## Download Folio

Choose your package and the matching `.sha256` file from the
[latest release](https://github.com/DamPhuQuy/Folio/releases/latest).
All packages include Qt.

| Desktop | Package | How to run |
| --- | --- | --- |
| Windows x64 | `Windows-x86_64.zip` | Extract the entire ZIP and open `folio.exe`. Keep the other files alongside it. |
| Mac with Apple silicon | `macOS-arm64.dmg` | Open the disk image and drag Folio into Applications. |
| Mac with Intel processor | `macOS-x86_64.dmg` | Open the disk image and drag Folio into Applications. |
| Linux x86-64 | `x86_64.AppImage` | Make the file executable and run it. |

Windows builds are unsigned. Mac builds use an ad hoc signature and have
not been notarized by Apple. Your operating system may block the first launch.

On Linux, run these commands in the download folder, using your version.

```sh
sha256sum -c Folio-0.1.2-x86_64.AppImage.sha256
chmod +x Folio-0.1.2-x86_64.AppImage
./Folio-0.1.2-x86_64.AppImage
```

Folio uses your desktop's OpenGL libraries. If Ubuntu
reports a missing `libOpenGL.so.0`, install `libopengl0`.
If FUSE is unavailable, run the AppImage with
`--appimage-extract-and-run`. See [packaging and releases](docs/AUTOMATION.md#linux-appimage)
to build it locally.

## Build and run

Install these dependencies to build Folio and run its tests.

- CMake 4.3+ and a compiler with C++26 mode (GCC 14+, Clang 17+,
  Apple Clang 16+ or MSVC with `/std:c++latest`)
- Qt 6.12.1+ with Quick, Quick Controls 2, Quick Dialogs, Quick Shapes,
  Concurrent, Test and the GIF and JPEG image plugins
- Development packages for zlib, libzip and giflib 5.1+

On Linux, run these commands from the repository root.

```sh
cmake -S app -B out/app -DCMAKE_BUILD_TYPE=Release
cmake --build out/app --config Release --parallel 4
./out/app/folio
```

To build just the app without Qt Test, add `-DBUILD_TESTING=OFF` to the
first command. For other platforms, see the
[build and installation guide](docs/NATIVE.md#build-and-run).

## Write and save your first note

1. Write on the temporary sheet. **Calligraphy** starts at 0.6 mm.
   Upstrokes stay fine and pressure broadens downstrokes. Choose **Pen**
   for a fixed width.
2. Press `Ctrl+S` (`⌘S` on macOS), name the note and choose a parent folder.
   The app creates a `Folio` folder, adding a number if needed. It saves
   subsequent edits automatically and reopens the library next time.
3. Choose **Add page** in the right margin to continue the note or
   **New note** beside the title to start another. Click the title to switch notes.
   Open **Library** with the books icon at the top left and choose
   **Page paper…** to switch to blank, dotted or graph paper.

Press `H` to highlight or `S` to select and move strokes. Press `E` to
switch between the eraser and your last pen. The eraser removes whole
strokes by default. Choose **Segment** to erase just part of a stroke.

## Open an existing library

- For a folder containing `native.json`, choose **Library → Open native library…**.
- For an older folder containing `index.json` and `Scribble/`, choose
  **Library → Import older library…** and pick a destination outside the
  source folder. Folio works on a separate copy and leaves the original intact.

## Share a page or note

Choose **Library → Export**. You can share a page before saving the sheet.
Save the note in a library to export it as a PDF or `.wcanvas` file.

| What to share | Export option |
| --- | --- |
| The current page | PNG, JPEG or **Copy page as picture** |
| All pages in order | **Note as PDF…** |
| An editable note with saved replays | **Editable .wcanvas…** |

**Saved replays can reveal deleted writing, text and pictures.** PDF, PNG
and JPEG exports include only the visible page content.

To import a `.wcanvas` file, open the destination library and choose
**Library → Import .wcanvas…**. To back up all your notes, copy the
[entire library folder](docs/FORMAT.md#library-layout).

## Verify the default build

```sh
cmake --build out/app --config Release --target ink_qmllint
ctest --test-dir out/app -C Release --output-on-failure --no-tests=error
cmake --install out/app --config Release --prefix out/stage
./out/stage/bin/folio --smoke-test
```

The [smoke test](docs/AUTOMATION.md) loads the interface and checks the
image plugins without opening your library. Run the
[graphics tests and ink benchmark](docs/NATIVE.md#verify-the-build) in a
graphical session to check rendering and frame timing.

Folio bundles [Nunito](https://github.com/google/fonts/tree/main/ofl/nunito) under the [SIL Open Font License](app/resources/nunito/OFL.txt).

[Desktop guide](docs/NATIVE.md) · [Architecture](docs/ARCHITECTURE.md) · [All documentation](docs/README.md) · [Apache 2.0 license](LICENSE)
