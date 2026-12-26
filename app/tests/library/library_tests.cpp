#include "library/library.h"

#include <QtTest>

using namespace Library;

class LibraryTests : public QObject {
    Q_OBJECT

    const QByteArray png = QByteArray::fromBase64(
        "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII=");
    const QByteArray index = R"({"version":1,"nextId":4,"items":[
        {"id":1,"type":"folder","parent":0,"name":"My Notes"},
        {"id":2,"type":"folder","parent":1,"name":"School"},
        {"id":3,"type":"note","parent":2,"name":"Tiếng Việt","project":"VN",
         "note":{"pages":[{"file":"copy-01.png","paper":{"size":"a4"}},{}],"currentPage":1}}]})";

    void write(const QString &path, const QByteArray &data)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(data), data.size());
    }

    QByteArray read(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

private slots:
    void copySaveAndReopen()
    {
        QTemporaryDir tmp;
        const auto source = tmp.filePath("source");
        QVERIFY(QDir().mkpath(source + "/Scribble"));
        write(source + "/index.json", index);
        write(source + "/Scribble/copy-01.png", png);

        Book book;
        QString error;
        QVERIFY(!Library::open(source, book, error));
        QVERIFY(!importCopy(source, source + "/Scribble", book, error));
        QVERIFY2(importCopy(source, tmp.path(), book, error), qPrintable(error));
        const auto item = book.index["items"].toArray().last().toObject();
        QCOMPARE(item["name"].toString(), QStringLiteral("Tiếng Việt"));
        QCOMPARE(item["parent"].toInt(), 2);
        QCOMPARE(item["project"].toString(), "VN");
        const auto note = item["note"].toObject();
        QCOMPARE(note["currentPage"].toInt(), 1);
        const auto pages = note["pages"].toArray();
        QCOMPARE(pages[0].toObject()["paper"].toObject()["size"].toString(), "a4");

        QByteArray data;
        QVERIFY(readPng(book, "3-1.png", data, error));
        QCOMPARE(data, png);
        QVERIFY(readPng(book, "3-2.png", data, error));
        QVERIFY(data.isEmpty());
        QVERIFY(!savePng(book, "3-1.png", png, error, true));
        QVERIFY(savePng(book, "3-1.png", png + "changed", error));
        QVERIFY(savePng(book, "3-2.png", png, error, true));
        book.index["nextId"] = 5;
        QVERIFY(saveIndex(book, error));
        Book reopened;
        QVERIFY(Library::open(book.root, reopened, error));
        QCOMPARE(reopened.index, book.index);
        QVERIFY(readPng(reopened, "3-2.png", data, error));
        QCOMPARE(data, png);
        QVERIFY(readPng(reopened, "3-1.png", data, error));
        QCOMPARE(data, png + "changed");
        QCOMPARE(read(source + "/index.json"), index);
        QCOMPARE(read(source + "/Scribble/copy-01.png"), png);
        QVERIFY(!QFileInfo::exists(source + "/native.json"));
    }

    void missingAndCorruptPagesDoNotPublishPartialCopies()
    {
        QTemporaryDir tmp;
        const auto source = tmp.filePath("original");
        QVERIFY(QDir().mkpath(source + "/Scribble"));
        Book book;
        QString error;
        QVERIFY(create(tmp.path(), book, error));
        const auto original = book.root;
        QCOMPARE(QFileInfo(original).fileName(), QStringLiteral("Folio"));
        QDir parent(tmp.path(), {}, QDir::Name, QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot);
        const auto before = parent.entryList();
        write(source + "/index.json", index);
        QVERIFY(!importCopy(source, tmp.path(), book, error));
        write(source + "/Scribble/copy-01.png", "invalid");
        QVERIFY(!importCopy(source, tmp.path(), book, error));
        write(source + "/Scribble/copy-01.png", png);
        write(source + "/index.json", QByteArray(index).replace(",{}", ",{\"file\":\"../file.png\"}"));
        QVERIFY(!importCopy(source, tmp.path(), book, error));
        write(source + "/index.json", QByteArray(index).replace("\"parent\":1", "\"parent\":2"));
        QVERIFY(!importCopy(source, tmp.path(), book, error));
        QCOMPARE(book.root, original);
        parent.refresh();
        QCOMPARE(parent.entryList(), before);

        write(source + "/index.json", "{");
        write(source + "/index.json.bak", index);
        QVERIFY(importCopy(source, tmp.path(), book, error));
        QCOMPARE(QFileInfo(book.root).fileName(), QStringLiteral("Folio 2"));
        QCOMPARE(read(source + "/index.json"), "{");
        QCOMPARE(read(source + "/index.json.bak"), index);
    }

    void invalidSavesLeaveExistingFilesAlone()
    {
        QTemporaryDir tmp;
        Book book;
        QString error;
        QVERIFY(create(tmp.path(), book, error));
        const auto before = read(book.root + "/native.json");
        book.index.remove("nativeVersion");
        QVERIFY(!saveIndex(book, error));
        QCOMPARE(read(book.root + "/native.json"), before);
        book.index["nativeVersion"] = 1;
        QVERIFY(!savePng(book, "../2-1.png", png, error));
        QVERIFY(!savePng(book, "2-1.png", "invalid", error));
#ifndef Q_OS_WIN
        const auto target = tmp.filePath("unrelated.png");
        write(target, png);
        QVERIFY(QFile::link(target, book.root + "/Scribble/2-1.png"));
        QByteArray bytes;
        QVERIFY(!readPng(book, "2-1.png", bytes, error));
        QVERIFY(!savePng(book, "2-1.png", png + "changed", error));
        QCOMPARE(read(target), png);
#endif
    }

    void pageFilesMustBeUniqueAndBelongToTheirNote()
    {
        QTemporaryDir tmp;
        Book book;
        QString error;
        QVERIFY(create(tmp.path(), book, error));
        const auto original = read(book.root + "/native.json");
        for (const auto *bad : {"2-1.png", "3-1.png", "2-0.png", "2-12345.png", "2-../1.png"}) {
            const QJsonArray pages{QJsonObject{{"file", "2-1.png"}}, QJsonObject{{"file", bad}}};
            auto list = book.index["items"].toArray();
            list.append(QJsonObject{{"id", 2}, {"parent", 1}, {"type", "note"}, {"name", "Draft"},
                                    {"note", QJsonObject{{"pages", pages}}}});
            auto invalid = book;
            invalid.index["items"] = list;
            invalid.index["nextId"] = 3;
            QVERIFY(!saveIndex(invalid, error));
            QCOMPARE(read(book.root + "/native.json"), original);
        }
    }
};

QTEST_APPLESS_MAIN(LibraryTests)
#include "library_tests.moc"
