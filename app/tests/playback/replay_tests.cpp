#include "playback/replay.h"
#include "sheet/writingsheet.h"

#include <QPainter>
#include <QQuickWindow>
#include <QtEndian>
#include <QtTest>
#include <zlib.h>

namespace {
Page whitePage()
{
    Page page;
    page.background = QImage(400, 300, QImage::Format_RGB32);
    page.background.fill(Qt::white);
    return page;
}

QColor pixel(Replay &replay, QPoint point = {100, 100})
{
    QImage image(replay.size().toSize(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    replay.paint(&painter);
    return image.pixelColor(point);
}

QByteArray gifChunk(const QByteArray &bytes)
{
    auto chunk = QByteArray("sINK") + bytes;
    const auto sum = crc32(0, reinterpret_cast<const Bytef *>(chunk.data()), chunk.size());
    const auto size = qToBigEndian<quint32>(bytes.size());
    const auto crc = qToBigEndian<quint32>(sum);
    return QByteArray(reinterpret_cast<const char *>(&size), 4) + chunk + QByteArray(reinterpret_cast<const char *>(&crc), 4);
}
}

class ReplayTests : public QObject {
    Q_OBJECT

private slots:
    void followsEditsWithoutChangingThePage()
    {
        QQuickWindow window;
        window.resize(200, 200);
        Canvas canvas(window.contentItem());
        canvas.loadPage(whitePage());
        canvas.setTool(Canvas::Pen);
        canvas.setInkColor(Qt::blue);
        Replay replay;
        replay.setSize({400, 300});
        replay.setSource(&canvas);
        QVERIFY(!replay.available());
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier, {35, 35});
        QVERIFY(replay.available());
        QTest::qWait(120);
        canvas.undo();
        QBuffer gif;
        gif.setData(replay.recording().encode(canvas.sheet()));
        QVERIFY(gif.data().startsWith("GIF89a"));
        QVERIFY(gif.open(QIODevice::ReadOnly));
        QImageReader reader(&gif, "gif");
        QCOMPARE(reader.read().pixelColor(100, 100), QColor(Qt::white));
        QCOMPARE(reader.nextImageDelay(), 120);
        QCOMPARE(reader.read().pixelColor(100, 100), QColor(Qt::blue));
        QCOMPARE(reader.read().pixelColor(100, 100), QColor(Qt::white));
        QVERIFY(!reader.canRead());
        canvas.setAdaptivePaper(true);
        replay.play();
        QVERIFY(pixel(replay).lightness() < 108);
        QCOMPARE(canvas.sheet().background.pixelColor(100, 100), QColor(Qt::white));
        canvas.setAdaptivePaper(false);
        QCOMPARE(pixel(replay), QColor(Qt::white));
        QTRY_COMPARE(pixel(replay), QColor(Qt::blue));
        QTRY_COMPARE(pixel(replay), QColor(Qt::white));
        QVERIFY(canvas.sheet().strokes.isEmpty());
        QVERIFY(canvas.canRedo());
        canvas.redo();
        // On edit 401 the first blue dot becomes the baseline for the remaining 400 edits.
        for (int i = 0; i < 199; ++i) {
            canvas.undo();
            canvas.redo();
        }
        replay.play();
        QCOMPARE(pixel(replay), QColor(Qt::blue));
        QTRY_COMPARE(pixel(replay), QColor(Qt::white));
        canvas.loadPage(whitePage());
        QVERIFY(!replay.available());
        QCOMPARE(pixel(replay).alpha(), 0);
    }

    void deletedPicturesDecodeOnlyDuringPlaybackAndGifExport()
    {
        QTemporaryDir tmp;
        const auto file = tmp.filePath("photo.png");
        QImage image(80, 80, QImage::Format_RGB32);
        image.fill(Qt::blue);
        QVERIFY(image.save(file));

        Canvas canvas;
        canvas.loadPage(whitePage());
        Replay replay;
        replay.setSize({400, 300});
        replay.setSource(&canvas);
        QVERIFY(canvas.insertPicture(QUrl::fromLocalFile(file), QPointF(100, 100) * pageScale).isEmpty());
        QVERIFY(!canvas.sheet().strokes.first().picture.isNull());
        QTest::qWait(140);
        canvas.deleteSelection();
        const auto recording = replay.recording();
        QCOMPARE(recording.frames.size(), 2);
        QVERIFY(recording.frames.first().changed.first().picture.isNull());
        canvas.setAdaptivePaper(true);
        replay.play();
        QVERIFY(pixel(replay).lightness() < 108);
        QCOMPARE(canvas.sheet().background.pixelColor(100, 100), QColor(Qt::white));
        canvas.setAdaptivePaper(false);
        QCOMPARE(pixel(replay), QColor(Qt::white));
        QTRY_COMPARE(pixel(replay), QColor(Qt::blue));
        QTRY_COMPARE(pixel(replay), QColor(Qt::white));
        replay.stop();

        QBuffer gif;
        gif.setData(recording.encode(canvas.sheet()));
        QVERIFY(gif.open(QIODevice::ReadOnly));
        QImageReader reader(&gif, "gif");
        for (auto color : {Qt::white, Qt::blue, Qt::white})
            QCOMPARE(reader.read().pixelColor(100, 100), QColor(color));
        QVERIFY(!reader.canRead());
        QVERIFY(canvas.sheet().strokes.isEmpty());

        canvas.undo();
        replay.setSource(nullptr);
        replay.setSource(&canvas);
        QVERIFY(replay.recording().initial.first().picture.isNull());
        canvas.redo();
        replay.play();
        QCOMPARE(pixel(replay), QColor(Qt::blue));
        QTRY_COMPARE(pixel(replay), QColor(Qt::white));
    }

    void recordingRequiresExplicitSaveAndSurvivesExchange()
    {
        QTemporaryDir tmp;
        const auto archive = QUrl::fromLocalFile(tmp.filePath("replay.wcanvas"));
        WritingSheet sheet;
        Replay replay;
        replay.setSource(&sheet);
        sheet.setTool(Canvas::Text);
        QVERIFY(sheet.putText(0, {80, 60}, {{"txt", "Một"}, {"size", 55}}).isEmpty());
        QVERIFY(sheet.save());
        QVERIFY(sheet.draft());
        QVERIFY(!replay.hasRecording());
        QVERIFY(sheet.createLibrary(QUrl::fromLocalFile(tmp.path()), "Ghi chú"));
        QVERIFY(!replay.hasRecording());
        QVERIFY(sheet.storeReplay(&replay, false));
        QVERIFY(sheet.busy());
        QVERIFY(!sheet.addPage());
        QTRY_VERIFY(!sheet.busy());
        QVERIFY2(replay.hasOriginal(), qPrintable(sheet.error()));
        const auto saved = sheet.sheet().metadata;
        QVERIFY(sheet.canUndo());
        sheet.undo();
        QVERIFY(sheet.save());
        QCOMPARE(sheet.sheet().metadata, saved);
        QVERIFY(sheet.storeReplay(&replay, false));
        QTRY_VERIFY(!sheet.busy());
        QVERIFY2(sheet.error().isEmpty(), qPrintable(sheet.error()));
        const auto replacement = sheet.sheet().metadata;
        QVERIFY(replacement != saved);
        QCOMPARE(replacement.count("sINK"), 1);
        QVERIFY(sheet.exportNote(archive));
        QVERIFY(sheet.addPage());
        QVERIFY(!replay.hasRecording());
        QVERIFY(sheet.select(0, 0));
        QVERIFY(!replay.available());
        QCOMPARE(sheet.sheet().metadata, replacement);
        const auto file = sheet.folder() + "/Scribble/" + Library::pageFile(2, 0);
        QVERIFY(QFile::rename(file, file + ".bak"));
        QVERIFY(sheet.storeReplay(&replay, true));
        QTRY_VERIFY(!sheet.busy());
        QVERIFY(!sheet.error().isEmpty());
        QCOMPARE(sheet.sheet().metadata, replacement);
        QVERIFY(QFile::rename(file + ".bak", file));
        QVERIFY(sheet.storeReplay(&replay, true));
        QTRY_VERIFY(!sheet.busy());
        QVERIFY(!replay.hasRecording());
        QVERIFY(sheet.importNote(archive));
        QVERIFY(replay.hasOriginal());
        QCOMPARE(sheet.sheet().metadata, replacement);
        QVERIFY(sheet.select(0, 0));
        QVERIFY(!replay.hasRecording());
    }

    void originalReplayIsSeparate()
    {
        auto page = whitePage();
        const auto gif = QByteArray::fromBase64(
            "R0lGODlhAQABAPAAAP///wAAACH/C05FVFNDQVBFMi4wAwEAAAAh+QQADwAAACwAAAAAAQABAAAC"
            "AkQBACH5BAAUAAAALAAAAAABAAEAgAAAAAAAAAICRAEAOw==");
        page.metadata = gifChunk(gif);
        bool stored = false;
        const auto view = replayGif(page.metadata, stored);
        QVERIFY(stored);
        QCOMPARE(view.size(), gif.size());
        QVERIFY(view.data() == page.metadata.constData() + 8);
        Canvas canvas;
        Replay replay;
        replay.setSize({400, 300});
        replay.setSource(&canvas);
        canvas.loadPage(page);
        QVERIFY(!replay.available());
        QVERIFY(replay.hasOriginal());
        replay.playOriginal();
        QCOMPARE(pixel(replay), QColor(Qt::white));
        QCOMPARE(pixel(replay, {0, 0}).alpha(), 0);
        QTRY_COMPARE(pixel(replay), QColor(Qt::black));
        replay.stop();
        QCOMPARE(canvas.sheet().metadata, page.metadata);
        QVERIFY(replay.hasOriginal());
        replay.playOriginal();
        QCOMPARE(pixel(replay), QColor(Qt::white));
        page.metadata = gifChunk(gif.sliced(0, 6) + QByteArray(4, char(0xff)) + gif.sliced(10));
        canvas.loadPage(page);
        QCOMPARE(pixel(replay).alpha(), 0);
        QVERIFY(!replay.hasOriginal());
        QVERIFY(replay.hasRecording());
        page.metadata = gifChunk(gif).chopped(5);
        canvas.loadPage(page);
        QVERIFY(!replay.hasOriginal());
        QVERIFY(!replay.hasRecording());
    }
};

QTEST_MAIN(ReplayTests)
#include "replay_tests.moc"
