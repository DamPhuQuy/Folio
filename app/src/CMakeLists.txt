add_library(folio_strokes STATIC
    ink/stroke.cpp ink/path.cpp ink/eraser.cpp ink/painter.cpp)
target_include_directories(folio_strokes PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(folio_strokes PUBLIC Qt6::Gui)

add_library(folio_page STATIC
    page/history.cpp page/objects.cpp page/selection.cpp page/paint.cpp
    page/paper.cpp page/paper_edit.cpp
    page/codec.cpp page/metadata.cpp page/png.cpp page/vectors.cpp)
target_link_libraries(folio_page PUBLIC folio_strokes PRIVATE ZLIB::ZLIB)
