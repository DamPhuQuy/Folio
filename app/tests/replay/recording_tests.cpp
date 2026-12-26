#include "replay/recording.h"

#include <QtTest>

class RecordingTests : public QObject {
    Q_OBJECT

private slots:
    void capturesEditsAndBoundsDelays()
    {
        Recording session;
        const QHash<int, Stroke> mark{{7, Stroke{}}};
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
