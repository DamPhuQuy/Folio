#include "sheet/writingsheet.h"
#include "settings/settings.h"
#include <QStandardPaths>
#include <QFileOpenEvent>
#include <QApplication>
#include <QTemporaryDir>
#include <QPointer>
#include <QIcon>
#include <QImageReader>
#include <QImageWriter>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <cstdio>
#include <cstring>

class FolioApplication : public QApplication {
public:
    using QApplication::QApplication;
    QPointer<WritingSheet> sheet;
    QStringList requested;

    bool event(QEvent *event) override
    {
        if (event->type() != QEvent::FileOpen)
            return QApplication::event(event);
        const auto path = static_cast<QFileOpenEvent *>(event)->file();
        if (sheet)
            sheet->openDocument(path);
        else
            requested << path;
        return true;
    }
};

int main(int argc, char **argv)
{
    if (argc == 2 && std::strcmp(argv[1], "--version") == 0) {
        std::puts("Folio " FOLIO_VERSION);
        return EXIT_SUCCESS;
    }
    FolioApplication app(argc, argv);
    Canvas::configureSurface();
    app.setOrganizationName("Folio");
    app.setApplicationVersion(FOLIO_VERSION);
    app.setApplicationDisplayName("Folio");
    app.setWindowIcon(QIcon(":/qt/qml/Folio/folio.png"));
    const auto smoke = app.arguments().contains("--smoke-test");
    if (smoke) {
        app.setApplicationName("folio-smoke-" + QString::number(app.applicationPid()));
        QStandardPaths::setTestModeEnabled(true);
    } else {
        // Only headless package checks may select Qt Quick's software renderer.
        QQuickWindow::setSceneGraphBackend("rhi");
        Settings::enablePersistence();
    }
    QQmlApplicationEngine engine;
    engine.loadFromModule("Folio", "Main");
    if (engine.rootObjects().isEmpty())
        return EXIT_FAILURE;
    auto *sheet = engine.rootObjects().first()->findChild<WritingSheet *>("ink");
    if (!sheet)
        return EXIT_FAILURE;
    // Verify the installed QML and image plugins without opening the last library.
    if (smoke) {
        if (app.windowIcon().pixmap(32).isNull()) {
            qCritical("Cannot load the Folio icon.");
            return EXIT_FAILURE;
        }
        if (!QImageReader::supportedImageFormats().contains("jpeg") ||
            !QImageWriter::supportedImageFormats().contains("jpeg")) {
            qCritical("Folio requires the Qt JPEG image plugin.");
            return EXIT_FAILURE;
        }
        QTemporaryDir temp;
        Document::File file;
        Page page;
        QString reason;
        const auto path = temp.filePath("smoke.folio");
        if (!temp.isValid() || !Document::create(file, path, sheet->sheet(), reason) ||
            !Document::save(file, 0, sheet->sheet(), reason) || !Document::open(file, path, reason) ||
            !Document::load(file, 0, page, reason) || !page.isCanvas() || page.documentSize() != sheet->sheet().documentSize()) {
            qCritical() << "Cannot write and reopen a Folio document" << reason;
            return EXIT_FAILURE;
        }
        return EXIT_SUCCESS;
    }
    auto *window = engine.rootObjects().first();
    auto *settings = window->findChild<Settings *>("settings");
    if (!settings)
        return EXIT_FAILURE;
    app.sheet = sheet;
    for (const auto &arg : app.arguments().sliced(1))
        if (arg.endsWith(".folio", Qt::CaseInsensitive))
            app.requested << arg;
    if (app.requested.isEmpty() && !settings->safeMode()) {
        const auto folder = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if (!folder.isEmpty())
            sheet->beginSession(folder + "/Settings/session.json", settings->value("startup").toString(), window);
        QObject::connect(&app, &QCoreApplication::aboutToQuit, sheet, [=] {
            if (!sheet->storeSession(window))
                qWarning() << sheet->error();
        });
    }
    for (const auto &path : std::as_const(app.requested))
        sheet->openDocument(path);
    return app.exec();
}
