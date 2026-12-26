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
