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
sha256sum -c Folio-0.2.0-x86_64.AppImage.sha256
chmod +x Folio-0.2.0-x86_64.AppImage
./Folio-0.2.0-x86_64.AppImage
```

Folio uses your desktop's OpenGL libraries. If Ubuntu
reports a missing `libOpenGL.so.0`, install `libopengl0`.
If FUSE is unavailable, run the AppImage with
`--appimage-extract-and-run`. See [packaging and releases](docs/AUTOMATION.md#linux-appimage)
to build it locally.

## Build and run

Install these dependencies to build Folio and run its tests.

- CMake 4.3+ and a compiler with C++26 mode and `std::stop_token`
  (GCC 14+, Clang 17+ with a compatible standard library, Xcode 26+
  or MSVC with `/std:c++latest`)
- Qt 6.12.1+ with Quick, Quick Controls 2, Quick Dialogs, Quick Shapes,
  Concurrent, Test and the GIF and JPEG image plugins
- Development packages for SQLite 3.37+, zlib, libzip and giflib 5.1+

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

Folio 0.2.0 saves each note as a `.folio` document. If you're upgrading,
[convert your old library](#open-an-existing-library) and keep the originals.
Folio 0.1.3 and earlier cannot open `.folio` documents.

1. Start writing. After the first completed edit Folio saves a local draft.
2. Press `Ctrl+S` (`⌘S` on macOS) and choose a name and location. Each
   document is one `.folio` file. Subsequent edits save in the background.
3. Use the right margin to add pages. Click the page counter to rearrange,
   duplicate or move pages. Undo follows edits across pages.
4. Press `Ctrl+B` to browse drafts, recent files and pinned folders.
   Use `Ctrl+K` to find a document. Open another file with `Ctrl+O`.
5. Open **Settings** with `Ctrl+,` (`⌘,` on macOS) to try pen settings,
   choose a theme or cursor, and set up local backups.

## Open an existing library

Use the document title menu and **Convert old library…** for folders
containing `native.json` or `index.json`. Choose a separate destination.
Use **Import .wcanvas…** for archives. Check the conversion report and
keep the originals. See [recovery and backups](docs/NATIVE.md#save-and-reopen-notes).

## Share a page or note

**Export** (`Ctrl+E`) creates PDF, PNG or JPEG files. **Share editable copy…**
builds a new document without recorded replays or deleted objects.
Recipients can move a layer to reveal objects beneath it. Share a rendered
image instead when obscured material must stay private. **Save As…**
retains the complete document, including any saved recordings.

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
