#include "sharing/exchange.h"
#include "page/codec.h"
#include "page/page.h"

#include <QBuffer>
#include <QImage>
#include <QTemporaryDir>
#include <QtTest>
#include <zip.h>

class ExchangeTests : public QObject {
    Q_OBJECT

    QByteArray png;
    QString error;

private slots:
    void initTestCase()
    {
        QImage image(40, 60, QImage::Format_RGB32);
        image.fill(Qt::blue);
        QBuffer buffer(&png);
        QVERIFY(buffer.open(QIODevice::WriteOnly));
        QVERIFY(image.save(&buffer, "PNG"));
    }

    void roundTrip()
    {
        QTemporaryDir tmp;
        Library::Book book;
        QVERIFY2(Library::create(tmp.path(), book, error), qPrintable(error));
        const auto destination = tmp.filePath("Tập viết.wcanvas");
        const QJsonObject paper{{"size", "a4"}};
        const QJsonArray pages{QJsonObject{{"file", "2-1.png"}, {"paper", paper}},
                               QJsonObject{{"file", "2-2.png"}, {"blank", true}},
                               QJsonObject{{"file", "2-3.png"}}};
        const QJsonObject note{{"id", 2}, {"parent", 1}, {"type", "note"}, {"name", "Tập viết"},
                               {"tool", QJsonObject{{"type", "calligraphy"}}}, {"created", 1500000000000LL},
                               {"note", QJsonObject{{"pages", pages}}}};
        auto items = book.index["items"].toArray();
        items.append(note);
        book.index["items"] = items;
        book.index["nextId"] = 3;
        Page native;
        native.background = QImage::fromData(png);
        native.strokes[1].append({4, 8}, 0.8);
        const auto ink = writePage(native, error);
        QVERIFY(ink.contains("wcVe"));
        QVERIFY2(Library::savePng(book, "2-1.png", png, error), qPrintable(error));
        QVERIFY2(Library::savePng(book, "2-3.png", ink, error), qPrintable(error));
        QVERIFY2(Library::saveIndex(book, error), qPrintable(error));
        QVERIFY2(Exchange::exportNote(book, note, destination, error), qPrintable(error));
        QVERIFY(!Exchange::exportNote(book, note, destination, error));
        zip_t *zip = zip_open(destination.toUtf8(), ZIP_RDONLY, nullptr);
        QVERIFY(zip);
        zip_stat_t page;
        QCOMPARE(zip_stat(zip, "page-01.png", 0, &page), 0);
        QCOMPARE(page.comp_method, ZIP_CM_STORE);
        QCOMPARE(zip_get_num_entries(zip, 0), 3);
        zip_discard(zip);
        QVERIFY2(Exchange::importNote(book, destination, error), qPrintable(error));
        Library::Book reopened;
        QVERIFY2(Library::open(book.root, reopened, error), qPrintable(error));
        QCOMPARE(reopened.index, book.index);
        const auto copy = reopened.index["items"].toArray().last().toObject();
        QCOMPARE(copy["name"].toString(), "Tập viết 2");
        QCOMPARE(copy["project"].toString(), "My Notes");
        QCOMPARE(copy["tool"], note["tool"]);
        QCOMPARE(copy["created"], note["created"]);
        const auto copied = copy["note"]["pages"].toArray();
        QCOMPARE(copied.at(0)["paper"].toObject(), paper);
        QVERIFY(copied.at(1)["blank"].toBool());
        QByteArray result;
        QVERIFY2(Library::readPng(book, "3-1.png", result, error), qPrintable(error));
        QCOMPARE(result, png);
        QVERIFY2(Library::readPng(book, "3-2.png", result, error), qPrintable(error));
        QVERIFY(result.isEmpty());
        QVERIFY2(Library::readPng(book, "3-3.png", result, error), qPrintable(error));
        QVERIFY(result.contains("sVec"));
        Page reopenedInk;
        QVERIFY2(readPage(result, {}, reopenedInk, error), qPrintable(error));
        QCOMPARE(reopenedInk.strokes.size(), 1);
        QVERIFY2(Library::readPng(book, "2-3.png", result, error), qPrintable(error));
        QCOMPARE(result, ink);
    }

    void rejectUnsafeOrPartialImports()
    {
        QTemporaryDir tmp;
        Library::Book book;
        QVERIFY(Library::create(tmp.path(), book, error));
        const auto initial = book.index;
        const auto path = tmp.filePath("import.wcanvas");
        enum Fault { Traversal, Missing, Corrupt, InvalidBlank, Existing };
        for (const auto fault : {Traversal, Missing, Corrupt, InvalidBlank, Existing}) {
            QByteArray manifest = R"({"schemaVersion":1,"app":"writecanvas","kind":"note","name":"x","pages":[{"file":"a.png"},{"file":"b.png"}]})";
            if (fault == InvalidBlank)
                manifest.replace(R"("file":"a.png")", R"("file":null,"paper":{"size":"unknown"})");
            if (fault == Existing)
                QVERIFY(Library::savePng(book, "2-2.png", png, error));
            zip_t *zip = zip_open(path.toUtf8(), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
            QVERIFY(zip);
            const auto add = [&](const QByteArray &name, const QByteArray &data) {
                auto *src = zip_source_buffer(zip, data.constData(), data.size(), 0);
                QVERIFY(src && zip_file_add(zip, name, src, 0) >= 0);
            };
            add("manifest.json", manifest);
            add("a.png", png);
            if (fault == Traversal)
                add("../b.png", png);
            if (fault != Missing)
                add("b.png", fault == Corrupt ? manifest : png);
            QCOMPARE(zip_close(zip), 0);
            QVERIFY(!Exchange::importNote(book, path, error));
            QCOMPARE(book.index, initial);
            QVERIFY(!QFileInfo::exists(book.root + "/Scribble/2-1.png"));
            QVERIFY(!QFileInfo::exists(book.root + "/b.png"));
        }
        QByteArray result;
        QVERIFY(Library::readPng(book, "2-2.png", result, error));
        QCOMPARE(result, png);
    }
};

QTEST_GUILESS_MAIN(ExchangeTests)
#include "exchange_tests.moc"
