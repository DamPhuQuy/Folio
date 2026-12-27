# Testing a staged installation

After a [Release build](NATIVE.md#build-and-run), run these checks from the
repository root. Use an empty staging directory to catch missing files.

```sh
cmake --build out/app --config Release --target ink_qmllint
ctest --test-dir out/app -C Release --output-on-failure --no-tests=error
cmake --install out/app --config Release --prefix out/stage
```

Run the installed program with `--smoke-test` and check for exit code zero.
The check loads QML, checks the image formats and exercises creation, saving,
reopening and decoding of a temporary SQLite document. Use a fresh profile
when testing file associations. Windows accepts paths through Open With,
macOS declares the document type in the bundle, and the Linux desktop
entry accepts a local path via `%f`. The Linux install includes a shared MIME
definition in `share/mime/packages`. An AppImage by itself leaves desktop
registration to the user or their integration tool.

| Platform | Command |
| --- | --- |
| Linux | `./out/stage/bin/folio --smoke-test` |
| Windows | `.\out\stage\bin\folio.exe --smoke-test` |
| macOS | `./out/stage/folio.app/Contents/MacOS/folio --smoke-test` |

For GPU checks and frame timing, follow the [local test guide](NATIVE.md#verify-the-build).

## Linux AppImage

On an x86-64 machine with Docker BuildKit, run this from the repository root.

```sh
docker build -f packaging/linux/Dockerfile --output type=local,dest=out/dist .
```

The build uses GCC 14 and CMake 4.5.1 on Ubuntu 24.04. It runs CTest,
bundles Qt with Folio and runs `--smoke-test` in a separate Ubuntu 24.04
image without Qt. The AppImage and SHA-256 checksum
land in `out/dist/`. Run the AppImage with `--version` to check its version
without starting the GUI.

The AppImage dynamically links Qt 6.12.1. Its [source archives](https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/)
cover qtbase, qtdeclarative, qtsvg and qtwayland. To inspect the bundled
licenses and Qt component lists, use `--appimage-extract` and open
`squashfs-root/usr/share/doc/folio/`.

## Windows and macOS

The workflow builds with Qt 6.12.1 and uses vcpkg for SQLite 3.37+, libzip, giflib and
zlib. The [packaging script](../packaging/desktop.sh) stages Folio with
its Qt dependencies. The Windows job extracts the portable ZIP and runs
the startup check with the Qt SDK removed from the search path. Each Mac
job creates a disk image, mounts it read-only, checks the bundle signature
and runs the app's startup check from that image.

Windows ZIPs are unsigned. The Mac bundles use ad hoc signatures without
Apple notarization. These checks do not establish a verified publisher.

## Publishing a release

The [desktop workflow](../.github/workflows/desktop.yml) builds pull
requests, pushes to `main` and version tags. Manual runs also produce
four artifacts. To publish, update the project version in
[`app/CMakeLists.txt`](../app/CMakeLists.txt), commit it on `main`, then
push an annotated tag named `vMAJOR.MINOR.PATCH` at that commit.
Only a tag push can create a public release. All four packages must pass
their tests. The release job checks the filenames against the tag and
verifies SHA-256 checksums before uploading all packages together.
