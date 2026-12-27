#include "sheet/writingsheet.h"
#include <QGuiApplication>
#include <QIcon>
#include <QImageReader>
#include <QImageWriter>
#include <QQmlApplicationEngine>
#include <QSettings>
#include <cstdio>
#include <cstring>

int main(int argc, char **argv)
{
    if (argc == 2 && std::strcmp(argv[1], "--version") == 0) {
        std::puts("Folio " FOLIO_VERSION);
        return EXIT_SUCCESS;
    }
    QGuiApplication app(argc, argv);
    Canvas::configureSurface();
    app.setOrganizationName("Folio");
    app.setApplicationVersion(FOLIO_VERSION);
    app.setApplicationDisplayName("Folio");
    app.setWindowIcon(QIcon(":/qt/qml/Folio/folio.png"));
    QQmlApplicationEngine engine;
    engine.loadFromModule("Folio", "Main");
    if (engine.rootObjects().isEmpty())
        return EXIT_FAILURE;
    auto *sheet = engine.rootObjects().first()->findChild<WritingSheet *>("ink");
    if (!sheet)
        return EXIT_FAILURE;
    // Verify the installed QML and image plugins without opening the last library.
    if (app.arguments().contains("--smoke-test")) {
        if (app.windowIcon().pixmap(32).isNull()) {
            qCritical("Cannot load the Folio icon.");
            return EXIT_FAILURE;
        }
        const auto formats = QImageReader::supportedImageFormats();
        if (!formats.contains("gif") || !formats.contains("jpeg") ||
            !QImageWriter::supportedImageFormats().contains("jpeg")) {
            qCritical("Folio requires the Qt GIF and JPEG image plugins.");
            return EXIT_FAILURE;
        }
        return EXIT_SUCCESS;
    }
    // Keep the library location saved before the application was renamed.
    QSettings settings("WriteCanvas", "writecanvas");
    const auto last = settings.value("nativeLibrary").toString();
    if (!last.isEmpty())
        sheet->openLibrary(QUrl::fromLocalFile(last));
    QObject::connect(sheet, &WritingSheet::documentChanged, &settings, [&] {
        settings.setValue("nativeLibrary", sheet->folder());
    });
    return app.exec();
}
