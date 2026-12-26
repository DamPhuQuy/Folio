add_library(folio_strokes STATIC
    ink/stroke.cpp ink/path.cpp ink/eraser.cpp ink/painter.cpp)
target_include_directories(folio_strokes PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(folio_strokes PUBLIC Qt6::Gui)
