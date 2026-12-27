# Testing a staged installation

After a [Release build](NATIVE.md#build-and-run), run these checks from the
repository root. Use an empty staging directory to catch missing files.

```sh
cmake --build out/app --config Release --target ink_qmllint
ctest --test-dir out/app -C Release --output-on-failure --no-tests=error
cmake --install out/app --config Release --prefix out/stage
```

Run the installed program with `--smoke-test` and check for exit code zero.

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

The build runs CTest, bundles Qt with Folio and runs `--smoke-test` in a
separate Ubuntu 22.04 image without Qt. The AppImage and SHA-256 checksum
land in `out/dist/`. Run the AppImage with `--version` to check its version
without starting the GUI.

The AppImage dynamically links Qt 6.8.3. Its [source archives](https://download.qt.io/archive/qt/6.8/6.8.3/submodules/)
cover qtbase, qtdeclarative, qtsvg and qtwayland. To inspect the bundled
licenses and Qt component lists, use `--appimage-extract` and open
`squashfs-root/usr/share/doc/folio/`.

The [Linux AppImage workflow](../.github/workflows/appimage.yml) builds
pull requests, pushes to `main` and version tags. Manual runs also produce
an artifact. To publish, update the project version in
[`app/CMakeLists.txt`](../app/CMakeLists.txt), commit it on `main`, then
push an annotated tag named `vMAJOR.MINOR.PATCH` at that commit.
Only a tag push can create a public release. The release job checks
the filename against the tag and verifies the checksum before upload.
