qt_add_library(folio_settings STATIC
    settings/settings.cpp settings/themes.cpp settings/transfer.cpp
    settings/profile/schema.cpp settings/profile/store.cpp)
target_include_directories(folio_settings PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(folio_settings PUBLIC Qt6::Gui)

add_library(folio_strokes STATIC
    ink/stroke.cpp ink/path.cpp ink/eraser.cpp ink/painter.cpp)
target_include_directories(folio_strokes PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(folio_strokes PUBLIC Qt6::Gui)

add_library(folio_page STATIC
    page/editing/history.cpp page/editing/selection.cpp
    page/objects/objects.cpp page/objects/paint.cpp
    page/paper/paper.cpp page/paper/paper_edit.cpp
    page/format/codec.cpp page/format/metadata.cpp page/format/png.cpp page/format/vectors.cpp)
target_link_libraries(folio_page PUBLIC folio_strokes PRIVATE ZLIB::ZLIB)

add_library(folio_document STATIC
    document/document.cpp document/objects.cpp document/names.cpp)
target_link_libraries(folio_document PUBLIC folio_page PRIVATE SQLite3::SQLite3)

add_library(folio_library STATIC
    library/library.cpp library/catalog.cpp
    library/pages/pages.cpp library/pages/page_store.cpp
    library/storage/index.cpp library/storage/storage.cpp)
target_link_libraries(folio_library PUBLIC folio_page)

add_library(folio_sharing STATIC
    sharing/archive/import_note.cpp sharing/archive/export_note.cpp
    sharing/output/export.cpp sharing/output/pdf.cpp sharing/output/batch.cpp)
target_link_libraries(folio_sharing PUBLIC folio_library folio_document PRIVATE libzip::zip)

add_library(folio_workspace STATIC
    workspace/recovery/migration.cpp workspace/recovery/backup.cpp)
target_link_libraries(folio_workspace PUBLIC folio_sharing Qt6::Concurrent)

add_library(folio_replay STATIC replay/recording.cpp replay/gif.cpp)
target_link_libraries(folio_replay PUBLIC folio_page PRIVATE GIF::GIF)
