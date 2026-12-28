ARG BUILD_IMAGE=ubuntu:24.04
FROM ${BUILD_IMAGE} AS build
ARG DEBIAN_FRONTEND=noninteractive
ARG COMPILER=g++-14
RUN apt-get update && apt-get install -y --no-install-recommends \
    "$COMPILER" ninja-build libzip-dev zipcmp zipmerge ziptool zlib1g-dev libsqlite3-dev \
    libgl1-mesa-dev libegl1-mesa-dev libxkbcommon-dev libxkbcommon-x11-0 libfontconfig1 \
    libdbus-1-3 libxcb-cursor0 libxcb-icccm4 libxcb-image0 libxcb-keysyms1 libxcb-render-util0 \
    libxcb-shape0 libxcb-xinerama0 libxcb-xkb1 libx11-xcb1 libsm6 libglib2.0-0t64 \
    libwayland-client0 libwayland-cursor0 libwayland-egl1 libwayland-server0 \
    fonts-dejavu-core python3-venv ca-certificates curl file imagemagick desktop-file-utils \
    && rm -rf /var/lib/apt/lists/*
ENV PATH=/opt/tools/bin:${PATH} CXX=${COMPILER}
RUN python3 -m venv /opt/tools && pip install --no-cache-dir aqtinstall==3.3.0 cmake==4.5.1

ARG QT_VERSION=6.12.1
RUN aqt install-qt linux desktop "$QT_VERSION" linux_gcc_64 -O /opt/Qt \
    --archives qtbase qtdeclarative qtsvg qtwayland icu
ENV QT_ROOT=/opt/Qt/${QT_VERSION}/gcc_64 LANG=C.UTF-8
ENV PATH=${QT_ROOT}/bin:${PATH} CMAKE_PREFIX_PATH=${QT_ROOT} LD_LIBRARY_PATH=${QT_ROOT}/lib

WORKDIR /src
COPY app app
RUN cmake -S app -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build --parallel 4
RUN ctest --test-dir build --output-on-failure --no-tests=error \
    && cmake --install build --prefix /AppDir/usr

FROM build AS cpp26
RUN echo 'static_assert(__cpp_lib_inplace_vector && __cpp_lib_function_ref);' | \
    "$CXX" -std=c++26 -include version -x c++ -fsyntax-only -

FROM build AS package
RUN curl -fL --retry 3 https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-x86_64.AppImage -o /usr/local/bin/linuxdeploy \
    && curl -fL --retry 3 https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/1-alpha-20250213-1/linuxdeploy-plugin-qt-x86_64.AppImage -o /usr/local/bin/linuxdeploy-plugin-qt \
    && curl -fL --retry 3 https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64 -o /tmp/runtime \
    && curl -fL --retry 3 https://raw.githubusercontent.com/unicode-org/icu/release-73-2/icu4c/LICENSE -o ICU-LICENSE \
    && echo "c20cd71e3a4e3b80c3483cef793cda3f4e990aca14014d23c544ca3ce1270b4d  /usr/local/bin/linuxdeploy" | sha256sum -c - \
    && echo "15106be885c1c48a021198e7e1e9a48ce9d02a86dd0a1848f00bdbf3c1c92724  /usr/local/bin/linuxdeploy-plugin-qt" | sha256sum -c - \
    && echo "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d  /tmp/runtime" | sha256sum -c - \
    && echo "f3005e195ff74d8812cc1f182a1c446fab678d70a10e3dada497585befee5416  ICU-LICENSE" | sha256sum -c - \
    && chmod +x /usr/local/bin/linuxdeploy*
COPY packaging/linux/folio.desktop LICENSE ./
RUN mkdir -p /dist /AppDir/usr/share/doc/folio \
    && cp LICENSE ICU-LICENSE app/resources/nunito/OFL.txt "$QT_ROOT"/sbom/*-"$QT_VERSION".spdx /usr/share/common-licenses/*GPL-3 /AppDir/usr/share/doc/folio/ \
    && convert app/resources/folio.png -resize 256x256 folio.png \
    && version=$(/AppDir/usr/bin/folio --version) \
    && APPIMAGE_EXTRACT_AND_RUN=1 EXTRA_QT_MODULES=waylandcompositor QML_SOURCES_PATHS=/src/app/qml \
       EXTRA_PLATFORM_PLUGINS="libqoffscreen.so;libqwayland.so" \
       LDAI_RUNTIME_FILE=/tmp/runtime LDAI_OUTPUT="/dist/Folio-${version#Folio }-x86_64.AppImage" \
       linuxdeploy --appdir /AppDir -d folio.desktop -i folio.png --plugin qt --output appimage

FROM ubuntu:24.04 AS verify
# Use the desktop's OpenGL dispatcher so it matches the installed graphics driver.
RUN apt-get update && apt-get install -y --no-install-recommends \
    libgl1 libegl1 libopengl0 libfontconfig1 libxkbcommon0 libdbus-1-3 fonts-dejavu-core
WORKDIR /dist
COPY --from=package /dist/ ./
ENV LANG=C.UTF-8 APPIMAGE_EXTRACT_AND_RUN=1 QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software
RUN version=$(./Folio-*.AppImage --version) \
    && file="Folio-${version#Folio }-x86_64.AppImage" \
    && "./$file" --smoke-test \
    && sha256sum "$file" > "$file.sha256"

FROM scratch
COPY --from=verify /dist/ /
