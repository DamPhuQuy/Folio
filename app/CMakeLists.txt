cmake_minimum_required(VERSION 3.21)
project(Folio LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/utf-8 /permissive- /Zc:__cplusplus)
endif()
find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 QuickDialogs2 Concurrent)
find_package(ZLIB REQUIRED)
find_package(GIF 5.1 REQUIRED)
find_package(libzip CONFIG REQUIRED)
qt_standard_project_setup(REQUIRES 6.5)

add_subdirectory(src)

set(qml_files
    qml/Main.qml qml/PageView.qml qml/WritingTools.qml qml/InkColorButton.qml
    qml/LibraryBar.qml qml/FileAction.qml qml/OrganizeDialog.qml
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
    RESOURCES resources/folio.png
    SOURCES
        src/canvas/canvas.h src/canvas/canvas.cpp
        src/canvas/input.cpp src/canvas/tools.cpp src/canvas/gesture.cpp
        src/canvas/objects.cpp src/canvas/shapes.cpp src/canvas/selection.cpp
        src/canvas/scene.cpp src/canvas/stroke_node.cpp
        src/canvas/stencil.cpp src/canvas/laser_trail.cpp
        src/playback/replay.h src/playback/replay.cpp
        src/sheet/writingsheet.h src/sheet/writingsheet.cpp
        src/sheet/organization.cpp src/sheet/autosave.cpp src/sheet/output.cpp
)
# Qt's generated type registration includes QML element headers by basename.
target_include_directories(ink PRIVATE src/canvas src/playback src/sheet)
target_link_libraries(ink
    PUBLIC Qt6::Quick folio_library folio_replay
    PUBLIC ZLIB::ZLIB libzip::zip GIF::GIF Qt6::QuickControls2 Qt6::QuickDialogs2 Qt6::Concurrent folio_sharing)

qt_add_executable(folio WIN32 MACOSX_BUNDLE src/main.cpp)
target_link_libraries(folio PRIVATE inkplugin ink)
set_target_properties(folio PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME Folio
    MACOSX_BUNDLE_GUI_IDENTIFIER org.writecanvas.native)

install(TARGETS folio BUNDLE DESTINATION . RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# Use the distribution's Qt on Linux. Its input plugins may lack relocatable RPATHs.
if(WIN32 OR APPLE)
    qt_generate_deploy_qml_app_script(TARGET folio OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR)
    install(SCRIPT ${deploy_script})
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(ink-tests tests.cpp)
    target_link_libraries(ink-tests PRIVATE inkplugin ink Qt6::Test)
    add_test(NAME ink COMMAND ink-tests)
    foreach(unit library page exchange organization replay export)
        qt_add_executable(${unit}-tests ${unit}_tests.cpp)
        target_link_libraries(${unit}-tests PRIVATE ink Qt6::Test)
        add_test(NAME ${unit} COMMAND ${unit}-tests)
    endforeach()
    find_package(Qt6Pdf QUIET)
    if(TARGET Qt6::Pdf)
        target_link_libraries(export-tests PRIVATE Qt6::Pdf)
    endif()
    set_tests_properties(ink organization page replay export PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
    qt_add_executable(ink-benchmark benchmarks/ink_benchmark.cpp)
    target_link_libraries(ink-benchmark PRIVATE ink)
endif()
