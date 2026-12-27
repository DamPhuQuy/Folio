#!/usr/bin/env bash
set -euo pipefail

cmake --install out/app --config Release --prefix "$PWD/out/stage"

version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' out/app/CMakeCache.txt | tr -d '\r')
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
file="Folio-$version-Windows-x86_64.zip"
mkdir -p out/dist out/check out/stage/licenses
cp LICENSE app/resources/nunito/OFL.txt out/stage/licenses/
for port in libzip giflib zlib sqlite3; do
    cp "$VCPKG_INSTALLATION_ROOT/installed/$TRIPLET/share/$port/copyright" "out/stage/licenses/$port-LICENSE"
done
for license in GPL-3.0-only.txt LGPL-3.0-only.txt; do
    curl -fsSL --retry 3 "https://raw.githubusercontent.com/qt/qtbase/c07c2d5a527a644d36e7853d55132ae38921682f/LICENSES/$license" \
        -o "out/stage/licenses/$license"
done

# Test the platform plugin shipped in the package.
unset QT_QPA_PLATFORM QT_PLUGIN_PATH QML2_IMPORT_PATH QML_IMPORT_PATH
export QT_QUICK_BACKEND=software
(cd out/stage && cmake -E tar cf "../dist/$file" --format=zip .)
(cd out/check && cmake -E tar xf "../dist/$file")
test -f out/check/msvcp140.dll
test -f out/check/vcruntime140.dll
PATH="/usr/bin" out/check/folio.exe --smoke-test
(cd out/dist && cmake -E sha256sum "$file" > "$file.sha256")
