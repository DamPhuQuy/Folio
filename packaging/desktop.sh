#!/usr/bin/env bash
set -euo pipefail

vcpkg_root=${VCPKG_INSTALLATION_ROOT:-/usr/local/share/vcpkg}
vcpkg install --triplet "$TRIPLET" 'libzip[core]' giflib zlib
cmake -S app -B out/app -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$vcpkg_root/scripts/buildsystems/vcpkg.cmake" \
    -DVCPKG_TARGET_TRIPLET="$TRIPLET" -DCMAKE_INSTALL_BINDIR=.
cmake --build out/app --config Release --parallel 4
ctest --test-dir out/app -C Release --output-on-failure --no-tests=error
cmake --install out/app --config Release --prefix "$PWD/out/stage"

version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' out/app/CMakeCache.txt | tr -d '\r')
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
name="Folio-$version-$PLATFORM"
mkdir -p out/dist out/check
cp LICENSE out/stage/
for port in libzip giflib zlib; do
    cp "$vcpkg_root/installed/$TRIPLET/share/$port/copyright" "out/stage/$port-LICENSE"
done

unset QT_PLUGIN_PATH QML2_IMPORT_PATH QML_IMPORT_PATH DYLD_FRAMEWORK_PATH DYLD_LIBRARY_PATH
export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software
if [[ $RUNNER_OS == Windows ]]; then
    file="$name.zip"
    (cd out/stage && cmake -E tar cf "../dist/$file" --format=zip .)
    (cd out/check && cmake -E tar xf "../dist/$file")
    PATH="/usr/bin:$SYSTEMROOT/System32" out/check/folio.exe --smoke-test
else
    file="$name.dmg"
    codesign --force --deep --sign - out/stage/folio.app
    ln -s /Applications out/stage/Applications
    hdiutil create -fs HFS+ -volname Folio -srcfolder out/stage "out/dist/$file"
    hdiutil attach -readonly -nobrowse -mountpoint "$PWD/out/check" "out/dist/$file"
    trap 'hdiutil detach "$PWD/out/check"' EXIT
    lipo out/check/folio.app/Contents/MacOS/folio -verify_arch "${PLATFORM#macOS-}"
    codesign --verify --deep --strict out/check/folio.app
    out/check/folio.app/Contents/MacOS/folio --smoke-test
fi
(cd out/dist && cmake -E sha256sum "$file" > "$file.sha256")
