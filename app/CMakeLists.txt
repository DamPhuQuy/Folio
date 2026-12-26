cmake_minimum_required(VERSION 3.21)
project(Folio LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    add_compile_options(/utf-8 /permissive- /Zc:__cplusplus)
endif()
find_package(Qt6 6.5 REQUIRED COMPONENTS Quick)
find_package(ZLIB REQUIRED)
find_package(GIF 5.1 REQUIRED)
find_package(libzip CONFIG REQUIRED)
qt_standard_project_setup(REQUIRES 6.5)

qt_add_qml_module(ink STATIC
    URI Folio
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Folio"
    SOURCES canvas.h canvas.cpp stroke.h stroke.cpp
            page.h page.cpp library.h library.cpp exchange.h exchange.cpp
            replay.h replay.cpp
)
target_link_libraries(ink PUBLIC Qt6::Quick ZLIB::ZLIB libzip::zip GIF::GIF)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    foreach(unit library page exchange)
        qt_add_executable(${unit}-tests ${unit}_tests.cpp)
        target_link_libraries(${unit}-tests PRIVATE ink Qt6::Test)
        add_test(NAME ${unit} COMMAND ${unit}-tests)
    endforeach()
    set_tests_properties(page PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
endif()
