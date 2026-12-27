#!/usr/bin/env bash
set -euo pipefail

vcpkg_root=${VCPKG_INSTALLATION_ROOT:-/usr/local/share/vcpkg}
cmake --install out/app --config Release --prefix "$PWD/out/stage"

version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' out/app/CMakeCache.txt | tr -d '\r')
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
name="Folio-$version-$PLATFORM"
mkdir -p out/dist out/check out/stage/licenses
cp LICENSE app/resources/nunito/OFL.txt out/stage/licenses/
for port in libzip giflib zlib sqlite3; do
    cp "$vcpkg_root/installed/$TRIPLET/share/$port/copyright" "out/stage/licenses/$port-LICENSE"
done
for license in GPL-3.0-only.txt LGPL-3.0-only.txt; do
    curl -fsSL --retry 3 "https://raw.githubusercontent.com/qt/qtbase/c07c2d5a527a644d36e7853d55132ae38921682f/LICENSES/$license" \
        -o "out/stage/licenses/$license"
done

# Test the platform plugin shipped in the package.
unset QT_QPA_PLATFORM QT_PLUGIN_PATH QML2_IMPORT_PATH QML_IMPORT_PATH DYLD_FRAMEWORK_PATH DYLD_LIBRARY_PATH
export QT_QUICK_BACKEND=software
if [[ $RUNNER_OS == Windows ]]; then
    file="$name.zip"
    (cd out/stage && cmake -E tar cf "../dist/$file" --format=zip .)
    (cd out/check && cmake -E tar xf "../dist/$file")
    test -f out/check/msvcp140.dll
    test -f out/check/vcruntime140.dll
    PATH="/usr/bin" out/check/folio.exe --smoke-test
else
    file="$name.dmg"
    codesign --force --deep --sign - out/stage/folio.app
    ln -s /Applications out/stage/Applications
    # DiskImages can briefly return "Resource busy" on hosted macOS runners.
    for attempt in 1 2 3; do
        hdiutil create -ov -fs HFS+ -volname Folio -srcfolder out/stage "out/dist/$file" && break
        if [[ $attempt == 3 ]]; then exit 1; fi
        sleep 5
    done
    hdiutil attach -readonly -nobrowse -mountpoint "$PWD/out/check" "out/dist/$file"
    trap 'hdiutil detach "$PWD/out/check"' EXIT
    lipo out/check/folio.app/Contents/MacOS/folio -verify_arch "${PLATFORM#macOS-}"
    codesign --verify --deep --strict out/check/folio.app
    out/check/folio.app/Contents/MacOS/folio --smoke-test
fi
(cd out/dist && cmake -E sha256sum "$file" > "$file.sha256")
