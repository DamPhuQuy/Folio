cmake_minimum_required(VERSION 4.3)
project(Folio VERSION 0.2.1 LANGUAGES CXX)

# Qt's dependency probes run in separate CMake projects without our MSVC flag mapping.
find_package(Qt6 6.12.1 REQUIRED COMPONENTS Quick QuickControls2 QuickDialogs2 Widgets Concurrent)
find_package(SQLite3 3.37 REQUIRED)
find_package(ZLIB REQUIRED)
find_package(GIF 5.1 REQUIRED)
find_package(libzip CONFIG REQUIRED)
qt_standard_project_setup(REQUIRES 6.12)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" AND NOT CMAKE_CXX26_STANDARD_COMPILE_OPTION)
    # MSVC exposes its C++26 features through the latest language mode.
    set(CMAKE_CXX26_STANDARD_COMPILE_OPTION "/std:c++latest")
endif()
if(MSVC)
    add_compile_options(/utf-8 /permissive- /Zc:__cplusplus)
endif()

add_subdirectory(src)

set(qml_files
    qml/FocusControls.qml qml/FolioAppearance.qml qml/SettingsOverlay.qml
    qml/settings/SettingsDialog.qml qml/settings/SettingsCatalog.qml qml/settings/SettingField.qml
    qml/settings/WritingTrial.qml qml/settings/ThemeTools.qml
    qml/Main.qml qml/PageView.qml qml/WritingTools.qml qml/InkColorButton.qml
    qml/LibraryBar.qml qml/PageControls.qml qml/OrganizeDialog.qml
    qml/Explorer.qml qml/BackupDialog.qml qml/ExportDialog.qml
    qml/DocumentBar.qml qml/PagesPanel.qml
    qml/ActionButton.qml qml/Glyph.qml qml/FolioDialog.qml qml/FolioMenu.qml
    qml/PaperDialog.qml qml/TextDialog.qml qml/ReplayDialog.qml)
foreach(file IN LISTS qml_files)
    get_filename_component(name "${file}" NAME)
    set_source_files_properties("${file}" PROPERTIES QT_RESOURCE_ALIAS "${name}")
endforeach()
set_source_files_properties(resources/folio.png PROPERTIES QT_RESOURCE_ALIAS folio.png)

qt_add_qml_module(ink STATIC
    URI Folio
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Folio"
    QML_FILES ${qml_files}
    RESOURCES resources/folio.png resources/nunito/Nunito.ttf resources/nunito/OFL.txt
    SOURCES
        src/settings/settingsqml.h
        src/canvas/canvas.h src/canvas/canvas.cpp
        src/canvas/input/input.cpp src/canvas/input/gesture.cpp src/canvas/input/cursor.cpp
        src/canvas/tools/tools.cpp src/canvas/tools/writing.cpp
        src/canvas/tools/stencil.cpp src/canvas/tools/laser_trail.cpp
        src/canvas/editing/objects.cpp src/canvas/editing/shapes.cpp src/canvas/editing/selection.cpp
        src/canvas/render/scene.cpp src/canvas/render/stroke_node.cpp
        src/playback/replay.h src/playback/replay.cpp
        src/sheet/writingsheet.h src/sheet/writingsheet.cpp
        src/sheet/session/documents.cpp src/sheet/session/document_history.cpp
        src/sheet/session/session_store.cpp src/sheet/session/autosave.cpp
        src/sheet/pages/document_pages.cpp src/sheet/pages/organization.cpp
        src/sheet/pages/preview.h src/sheet/pages/preview.cpp
        src/sheet/output/exporter.h src/sheet/output/exporter.cpp src/sheet/output/output.cpp
        src/workspace/workspace.h src/workspace/workspace.cpp src/workspace/jobs.cpp
)
# Qt's generated type registration includes QML element headers by basename.
target_include_directories(ink PRIVATE
    src src/canvas src/playback src/settings src/sheet src/sheet/pages src/sheet/output src/workspace)
target_link_libraries(ink
    PUBLIC Qt6::Quick folio_settings folio_library folio_replay folio_workspace
    PRIVATE Qt6::QuickControls2 Qt6::QuickDialogs2 Qt6::Widgets Qt6::Concurrent folio_sharing)

qt_add_executable(folio WIN32 src/main.cpp)
target_compile_definitions(folio PRIVATE FOLIO_VERSION="${PROJECT_VERSION}")
target_link_libraries(folio PRIVATE inkplugin ink Qt6::Widgets)

install(TARGETS folio RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(LINUX)
    install(FILES resources/folio.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/mime/packages)
endif()
if(MSVC)
    # A portable ZIP must work without running the Visual C++ installer.
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION "${CMAKE_INSTALL_BINDIR}")
    include(InstallRequiredSystemLibraries)
endif()
# Use the distribution's Qt on Linux. Its input plugins may lack relocatable RPATHs.
if(WIN32)
    qt_generate_deploy_qml_app_script(TARGET folio OUTPUT_SCRIPT deploy_script)
    install(SCRIPT ${deploy_script})
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
    qt_add_executable(ink-benchmark benchmarks/ink_benchmark.cpp)
    target_link_libraries(ink-benchmark PRIVATE inkplugin ink folio_sharing)
    if(WIN32)
        target_link_libraries(ink-benchmark PRIVATE psapi)
    endif()
endif()
