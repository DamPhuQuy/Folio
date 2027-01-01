# Testing a staged installation

After a [Release build](NATIVE.md#build-and-run), run these checks from the
repository root. Use an empty staging directory to catch missing files.

```sh
cmake --build out/app --config Release --target ink_qmllint
ctest --test-dir out/app -C Release --output-on-failure --no-tests=error
cmake --install out/app --config Release --prefix out/stage
```

Run the installed program with `--smoke-test` and check for exit code zero.
The check loads QML and the app icon, verifies JPEG read and write support,
then saves a temporary SQLite document and checks that it reopens as a canvas.
Use a fresh profile when testing file associations. Windows accepts paths through Open With.
The Linux desktop entry accepts a local path via `%f`. The Linux install includes a shared MIME
definition in `share/mime/packages`. An AppImage by itself leaves desktop
registration to the user or their integration tool.

| Platform | Command |
| --- | --- |
| Linux | `./out/stage/bin/folio --smoke-test` |
| Windows | `.\out\stage\bin\folio.exe --smoke-test` |

For GPU checks and frame timing, follow the [local test guide](NATIVE.md#verify-the-build).

When running a nested Linux desktop for benchmarks, set `XDG_RUNTIME_DIR`
to a private directory created with `mktemp -d` **before** starting
`dbus-run-session`. Unset the host's `DISPLAY` and `WAYLAND_DISPLAY` first.
Setting these inside the test script is too late. Services started by the
new bus can replace the desktop's AT-SPI socket and break accessibility
for other applications.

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

CI also compiles and tests a Release build with GCC 16. This job checks
that the standard library provides both `std::inplace_vector` and
`std::function_ref`. To run it locally, use

```sh
docker build -f packaging/linux/Dockerfile --target cpp26 \
  --build-arg BUILD_IMAGE=gcc:16-trixie --build-arg COMPILER=g++ .
```

The AppImage dynamically links Qt 6.12.1. Its [source archives](https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/)
cover qtbase, qtdeclarative, qtsvg and qtwayland. To inspect the bundled
licenses and Qt component lists, use `--appimage-extract` and open
`squashfs-root/usr/share/doc/folio/`.

## Windows ZIP

The workflow builds with Qt 6.12.1 and uses vcpkg for SQLite 3.37+, libzip
and zlib. The [packaging script](../packaging/windows.sh) stages Folio with
its Qt dependencies. The Windows job extracts the portable ZIP and runs
the startup check with the Qt SDK removed from the search path. Windows ZIPs are unsigned.

## Publishing a release

The [desktop workflow](../.github/workflows/desktop.yml) builds pull
requests, pushes to `main` and version tags. Manual runs also produce
a Windows x64 ZIP and a Linux x86-64 AppImage, each with a SHA-256 checksum.
To publish, update the project version in
[`app/CMakeLists.txt`](../app/CMakeLists.txt), commit it on `main`, then
push an annotated tag named `vMAJOR.MINOR.PATCH` at that commit.
Only tag pushes trigger automatic publication. Both packages must pass
their tests. The release job checks the filenames against the tag and
verifies SHA-256 checksums before uploading all packages together.
