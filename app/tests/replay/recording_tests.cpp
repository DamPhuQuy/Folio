#include "replay/recording.h"
#include "page/objects/objects.h"

#include <QtTest>

class RecordingTests : public QObject {
    Q_OBJECT

private slots:
    void pictureRolloverKeepsOnlyEncodedDataAndRestoresCurrentBounds()
    {
        QImage image(20, 20, QImage::Format_RGB32);
        image.fill(Qt::red);
        QBuffer png;
        QVERIFY(png.open(QIODevice::WriteOnly));
        QVERIFY(image.save(&png, "PNG"));
        Stroke photo;
        const auto data = QString::fromLatin1("data:image/png;base64," + png.data().toBase64());
        QVERIFY(makeObject(photo, {{"x", 20}, {"y", 10}, {"w", 20}, {"h", 20}, {"data", data}}));
        photo.bounds = {35, 50, 75, 80};
        Recording session;
        QVERIFY(session.capture({}, {{1, photo}}, 75));
        for (int i = 0; i < 400; ++i)
            QVERIFY(session.capture({}, {{i + 2, Stroke{}}}, 40));
        QCOMPARE(session.frames.size(), 400);
        QVERIFY(session.initial.first().picture.isNull());
        QMap<int, Stroke> shown;
        QVERIFY(session.begin(shown));
        QCOMPARE(shown.first().bounds, photo.bounds);
        QCOMPARE(shown.first().picture, photo.picture);
        session.initial.first().object["data"] = "data:image/png;base64,!";
        QVERIFY(!session.begin(shown));
    }

    void capturesEditsAndBoundsDelays()
    {
        Recording session;
        const QMap<int, Stroke> mark{{7, Stroke{}}};
        QVERIFY(!session.capture({}, {}, 500));
        QVERIFY(session.frames.isEmpty());
        QVERIFY(session.capture({}, mark, 500));
        QVERIFY(session.capture(mark, {}, 1));
        QVERIFY(session.capture({}, mark, 9000));
        QCOMPARE(session.frames.at(0).delay, 120);
        QCOMPARE(session.frames.at(1).delay, 40);
        QCOMPARE(session.frames.at(2).delay, 2500);

        auto shown = session.initial;
        session.frames.at(0).apply(shown);
        QVERIFY(shown.contains(7));
        session.frames.at(1).apply(shown);
        QVERIFY(shown.isEmpty());
    }
};

QTEST_APPLESS_MAIN(RecordingTests)
#include "recording_tests.moc"
