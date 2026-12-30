#include "settings/settings.h"

#include <QLockFile>
#include <QProcess>
#include <QtTest>
#include <cstdlib>

class SettingsTests : public QObject {
    Q_OBJECT

    static QByteArray bytes(const QString &file)
    {
        QFile input(file);
        return input.open(QIODevice::ReadOnly) ? input.readAll() : QByteArray{};
    }

private slots:
    void schema()
    {
        Settings settings;
        QCOMPARE(settings.value("theme").toString(), "System");
        QCOMPARE(settings.value("calligraphyPreset").toString(), "natural");
        QCOMPARE(settings.value("stylusPenContact").toBool(), false);
        const auto defaults = settings.defaults();
        for (const auto &[key, initial] : defaults.asKeyValueRange())
            QVERIFY2(Preferences::valid(key, QJsonValue::fromVariant(initial)), qPrintable(key));
        QVERIFY(settings.setValue("penWidth", .8));
        QVERIFY(!settings.setValue("penWidth", .81));
        QVERIFY(!settings.setValue("penWidth", std::numeric_limits<double>::infinity()));
        QVERIFY(!settings.setValue("penWidth", "0.8"));
        QVERIFY(!settings.setValue("defaultTool", 11));
        QVERIFY(!settings.setValue("highlighterOpacity", 81));
        QVERIFY(!settings.setValue("mousePenSize", 3));
        QVERIFY(!settings.setValue("theme", "../bad"));
        QVERIFY(!settings.setValue("lastTools", QVariantMap{{"path", "private"}}));
        QVERIFY(!settings.setValue("toolbarOrder", QStringList{"Writing", "History"}));
        QVERIFY(!settings.setValue("hiddenGroups", QStringList{"Writing", "Writing"}));
        QVERIFY(!settings.setValues({{"penWidth", 1.5}, {"wrongKey", true}}));
        QCOMPARE(settings.value("penWidth").toDouble(), .8);
        QVERIFY(settings.setValues({{"penWidth", .1}, {"calligraphyWidth", 4.0}, {"highlighterWidth", 20.0},
            {"highlighterOpacity", 80}, {"eraserWidth", 30.0}, {"penColor", "#aa1122"}}));
        QVERIFY(settings.setValue("penSensitivity", 200));
        QVERIFY(settings.reset("Writing"));
        QCOMPARE(settings.values(), defaults);
    }

    void legacyToolbar()
    {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("settings.json");
        const QJsonArray order{"History", "Extras", "Writing", "Editing"};
        const QJsonObject layout{{"toolbarOrder", order}, {"hiddenGroups", QJsonArray{"Editing", "Extras"}}};
        QJsonObject json{{"schemaVersion", 1}, {"values", layout}, {"themes", QJsonObject{}}};
        QVERIFY(Preferences::writeJson(path, json));
        const QStringList expected{"History", "Writing", "Editing"};
        Settings target(tmp.filePath("target"), false);
        QVERIFY(target.previewImport(QUrl::fromLocalFile(path)));
        QVERIFY(target.applyImport({"Layout"}, "replace"));
        QVERIFY(target.keep());
        QCOMPARE(target.value("toolbarOrder").toStringList(), expected);
        QCOMPARE(target.value("hiddenGroups").toStringList(), QStringList{"Editing"});

        const QJsonArray original{"Writing", "Editing", "History", "Extras"};
        const QJsonObject patch{{"old", original}, {"new", order}};
        json["undo"] = QJsonObject{{"values", QJsonObject{{"toolbarOrder", patch}}}};
        QVERIFY(Preferences::writeJson(path, json));
        Settings local(tmp.path(), false);
        QCOMPARE(local.value("toolbarOrder").toStringList(), expected);
        QVERIFY(local.undoImport());
        QCOMPARE(local.value("toolbarOrder").toStringList(), local.defaults()["toolbarOrder"].toStringList());
        QVERIFY(!local.setValue("hiddenGroups", QStringList{"Extras"}));
    }

    void layout()
    {
        QTemporaryDir tmp;
        {
            Settings settings(tmp.path(), false);
            QVERIFY(!settings.preview({{"scale", 151}}));
            QVERIFY(!settings.preview({{"theme", "Light"}}));
            QVERIFY(settings.preview({{"scale", 150}}));
            QVERIFY(settings.preview({{"layout", "Focus"}}));
            QCOMPARE(settings.value("scale").toInt(), 150);
            QVERIFY(settings.setValue("reduceMotion", true));
            QVERIFY(settings.retry());
            Settings second(tmp.path(), false);
            QCOMPARE(second.value("scale").toInt(), 100);
            QCOMPARE(second.value("layout").toString(), "Standard");
            QCOMPARE(second.value("reduceMotion").toBool(), true);
            settings.revert();
            QCOMPARE(settings.value("scale").toInt(), 100);
            QVERIFY(settings.preview({{"layout", "Minimal"}, {"scale", 110}}));
            QVERIFY(settings.keep());
        }
        Settings reopened(tmp.path(), false);
        QCOMPARE(reopened.value("scale").toInt(), 110);
        QCOMPARE(reopened.value("layout").toString(), "Minimal");
        QVERIFY(reopened.reset("Layout"));
        QCOMPARE(reopened.value("scale").toInt(), 100);
        QCOMPARE(reopened.value("reduceMotion").toBool(), true);
    }

    void concurrentEdits()
    {
        QTemporaryDir tmp;
        Settings first(tmp.path(), false), second(tmp.path(), false);
        QVERIFY(first.setValue("penWidth", 1.1));
        QVERIFY(second.setValue("penColor", "#223344"));
        QVERIFY(first.retry());
        QVERIFY(second.retry());
        QCOMPARE(second.value("penWidth").toDouble(), 1.1);
        QTRY_COMPARE(first.value("penColor").toString(), "#223344");
        QVERIFY(first.setValue("penWidth", 2.2));
        QVERIFY(second.setValue("penWidth", 3.3));
        QVERIFY(first.retry());
        second.reload();
        QCOMPARE(second.value("penWidth").toDouble(), 3.3);
        QVERIFY(second.retry());
        first.reload();
        QCOMPARE(first.value("penWidth").toDouble(), 3.3);
        QSignalSpy updated(&first, &Settings::valuesChanged);
        first.reload();
        QCOMPARE(updated.count(), 0);
    }

    void writeFailure()
    {
        QTemporaryDir tmp;
        Settings settings(tmp.path(), false);
        const auto file = tmp.filePath("settings.json");
        const auto initial = bytes(file);
        QLockFile block(tmp.filePath("settings.lock"));
        QVERIFY(block.tryLock());
        QVERIFY(settings.setValue("penWidth", 1.1));
        QVERIFY(!settings.retry());
        QVERIFY(!settings.error().isEmpty());
        QCOMPARE(settings.value("penWidth").toDouble(), 1.1);
        QCOMPARE(bytes(file), initial);
        block.unlock();
        QVERIFY(settings.retry());
        QVERIFY(settings.error().isEmpty());
        Settings second(tmp.path(), false);
        QCOMPARE(second.value("penWidth").toDouble(), 1.1);
    }

    void closeBeforeDelayedSave()
    {
        QTemporaryDir tmp;
        QLockFile busy(tmp.filePath("settings.lock"));
        {
            Settings settings(tmp.path(), false);
            QVERIFY(settings.setValue("penWidth", 2.3));
            QVERIFY(busy.tryLock());
            QVERIFY(!settings.savePending());
            QVERIFY(!settings.error().isEmpty());
            busy.unlock();
            QVERIFY(settings.savePending());
            QVERIFY(settings.error().isEmpty());
            QVERIFY(settings.setValue("penWidth", 3.1));
            QVERIFY(busy.tryLock());
            QVERIFY(!settings.savePending());
            settings.discardPending();
            busy.unlock();
        }
        Settings reopened(tmp.path(), false);
        QCOMPARE(reopened.value("penWidth").toDouble(), 2.3);
    }

    void pauseOnContact()
    {
        QTemporaryDir tmp;
        Settings active(tmp.path(), false), other(tmp.path(), false);
        QVERIFY(active.setValue("penWidth", 2.3));
        active.setWriting(true);
        QVERIFY(other.setValue("theme", "Dark"));
        QVERIFY(other.retry());
        QTest::qWait(250);
        QCOMPARE(active.value("theme").toString(), "System");
        QCOMPARE(other.value("penWidth").toDouble(), .6);
        active.setWriting(false);
        QTRY_COMPARE(active.value("theme").toString(), "Dark");
        QTRY_COMPARE(other.value("penWidth").toDouble(), 2.3);
    }

    void toolSaveWaitsForQuietAfterLift()
    {
        QTemporaryDir tmp;
        Settings active(tmp.path(), false);
        const auto file = tmp.filePath("settings.json");
        const auto before = bytes(file);
        const QVariantMap tools{{"defaultTool", 1}};
        QVERIFY(active.setValue("lastTools", tools));
        active.setWriting(true);
        QTest::qWait(100);
        active.setWriting(false);
        QTest::qWait(120);
        QCOMPARE(bytes(file), before);
        QTRY_VERIFY(bytes(file) != before);
        Settings reopened(tmp.path(), false);
        QCOMPARE(reopened.value("lastTools").toMap(), tools);
    }

    void failedWriteNeedsRetry()
    {
        QTemporaryDir tmp;
        Settings settings(tmp.path(), false);
        QLockFile block(tmp.filePath("settings.lock"));
        QVERIFY(block.tryLock());
        QVERIFY(settings.setValue("penWidth", 1.2));
        QTRY_VERIFY(!settings.error().isEmpty());
        block.unlock();
        settings.setWriting(true);
        settings.setWriting(false);
        QTest::qWait(250);
        Settings reader(tmp.path(), false);
        QCOMPARE(reader.value("penWidth").toDouble(), .6);
        QVERIFY(settings.retry());
        reader.reload();
        QCOMPARE(reader.value("penWidth").toDouble(), 1.2);
    }

    void migrate()
    {
        QTemporaryDir tmp;
        const auto file = tmp.filePath("settings.json");
        const QJsonObject fields{{"theme", "Light"}, {"penWidth", 3}, {"eraserWidth", "broken"}, {"newField", 33}};
        QVERIFY(Preferences::writeJson(file, {{"schemaVersion", 0}, {"values", fields}}));
        Settings settings(tmp.path(), false);
        QCOMPARE(settings.value("theme").toString(), "Light");
        QCOMPARE(settings.value("penWidth").toInt(), 3);
        QCOMPARE(settings.value("eraserWidth").toInt(), 4);
        QVERIFY(settings.setValue("eraserWidth", 15.5));
        QVERIFY(settings.retry());
        const auto json = Preferences::readJson(file);
        QCOMPARE(json["schemaVersion"].toInt(), 1);
        QCOMPARE(json["values"].toObject()["newField"].toInt(), 33);
        Settings again(tmp.path(), false);
        QCOMPARE(again.values(), settings.values());
        QVERIFY(Preferences::writeJson(file, {{"schemaVersion", 2}, {"values", fields}}));
        const auto future = bytes(file);
        Settings oldReader(tmp.path(), false);
        QVERIFY(!oldReader.error().isEmpty());
        QVERIFY(oldReader.setValue("penWidth", 2));
        QVERIFY(!oldReader.retry());
        QVERIFY(!oldReader.reset());
        QVERIFY(!oldReader.restore());
        QCOMPARE(bytes(file), future);
    }

    void legacyProfile()
    {
        QTemporaryDir tmp;
        QVERIFY(QDir().mkpath(tmp.filePath("Drafts")));
        QFile old(tmp.filePath("Drafts/legacy.folio"));
        QVERIFY(old.open(QIODevice::WriteOnly));
        QCOMPARE(old.write("old note"), 8);
        old.close();
        Settings upgraded(tmp.filePath("Settings"), false);
        QCOMPARE(upgraded.value("theme").toString(), "Light");
        QVERIFY(upgraded.setValue("theme", "System"));
        QVERIFY(upgraded.retry());
        Settings reopened(tmp.filePath("Settings"), false);
        QCOMPARE(reopened.value("theme").toString(), "System");
        QVERIFY(reopened.reset());
        QCOMPARE(bytes(old.fileName()), "old note");
    }

    void interruptedImport()
    {
        const auto phase = qEnvironmentVariable("FOLIO_TEST_SETTINGS_PHASE");
        if (!phase.isEmpty()) {
            const QDir root(qEnvironmentVariable("FOLIO_TEST_SETTINGS_ROOT"));
            Settings client(root.filePath("target"), false);
            QVERIFY(client.previewImport(QUrl::fromLocalFile(root.filePath("import.json"))));
            if (phase == "before")
                std::_Exit(47);
            QVERIFY(client.applyImport({"Appearance", "Themes", "Writing"}));
            std::_Exit(47);
        }
        QTemporaryDir tmp;
        Settings source(tmp.filePath("source"), false), target(tmp.filePath("target"), false);
        QVERIFY(source.setValues({{"penWidth", 3.7}, {"accent", "#aabbcc"}}));
        QVERIFY(source.saveTheme("Stage"));
        QVERIFY(source.exportSettings(QUrl::fromLocalFile(tmp.filePath("import.json"))));
        for (const QString point : {"before", "after"}) {
            QProcess child;
            auto environment = QProcessEnvironment::systemEnvironment();
            environment.insert("FOLIO_TEST_SETTINGS_PHASE", point);
            environment.insert("FOLIO_TEST_SETTINGS_ROOT", tmp.path());
            child.setProcessEnvironment(environment);
            child.setProcessChannelMode(QProcess::MergedChannels);
            child.start(QCoreApplication::applicationFilePath(), {"interruptedImport"});
            QVERIFY(child.waitForFinished());
            QVERIFY2(child.exitCode() == 47, child.readAll().constData());
            target.reload();
            QCOMPARE(target.value("penWidth").toDouble(), point == "before" ? .6 : 3.7);
            QCOMPARE(target.value("theme").toString(), point == "before" ? "System" : "Stage");
            QCOMPARE(target.themeNames().contains("Stage"), point != "before");
        }
    }

    void interruptedPublication()
    {
        QTemporaryDir tmp;
        Settings source(tmp.filePath("source"), false), target(tmp.filePath("target"), false);
        QVERIFY(source.saveTheme("New theme"));
        const auto file = QUrl::fromLocalFile(tmp.filePath("transfer.json"));
        QVERIFY(source.exportSettings(file));
        QVERIFY(target.previewImport(file));
        const auto before = bytes(tmp.filePath("target/settings.json"));
        // Fail between writing the theme and replacing the settings index.
        QVERIFY(QDir().mkdir(tmp.filePath("target/previous.json")));
        QVERIFY(!target.applyImport({"Themes", "Appearance"}));
        QCOMPARE(bytes(tmp.filePath("target/settings.json")), before);
        QVERIFY(QDir(tmp.filePath("target/themes")).isEmpty());
        Settings recovered(tmp.filePath("target"), false);
        QVERIFY(recovered.themeNames().isEmpty());
        QCOMPARE(recovered.value("theme").toString(), "System");
    }

    void recover()
    {
        QTemporaryDir tmp;
        const auto file = tmp.filePath("settings.json");
        {
            Settings settings(tmp.path(), false);
            QVERIFY(settings.setValue("theme", "Dark"));
            QVERIFY(settings.retry());
            QVERIFY(settings.setValue("theme", "Graphite"));
            QVERIFY(settings.retry());
        }
        QFile corrupt(file);
        QVERIFY(corrupt.open(QIODevice::WriteOnly));
        QCOMPARE(corrupt.write("{"), 1);
        corrupt.close();
        {
            Settings fallback(tmp.path(), false);
            QCOMPARE(fallback.value("theme").toString(), "Dark");
            QVERIFY(!fallback.error().isEmpty());
            QVERIFY(fallback.setValue("penWidth", 2.0));
            QVERIFY(!fallback.retry());
        }
        Settings recovery(tmp.path(), true);
        QCOMPARE(recovery.value("theme").toString(), "System");
        QVERIFY(!recovery.setValue("theme", "Paper"));
        QCOMPARE(bytes(file), "{");
        QVERIFY(recovery.restore());
        Settings restored(tmp.path(), false);
        QCOMPARE(restored.value("theme").toString(), "Dark");
        QCOMPARE(restored.value("penWidth").toDouble(), .6);
        QCOMPARE(QDir(tmp.path()).entryList({"damaged-*.json"}, QDir::Files).size(), 1);
    }

    void safeResetGroup()
    {
        QTemporaryDir tmp;
        Settings profile(tmp.path(), false);
        QVERIFY(profile.setValues({{"scale", 150}, {"penWidth", 2.3}, {"theme", "Paper"}}));
        QVERIFY(profile.retry());
        Settings safe(tmp.path(), true);
        QVERIFY(safe.reset("Layout"));
        QCOMPARE(safe.value("theme").toString(), "System");
        Settings reopened(tmp.path(), false);
        QCOMPARE(reopened.value("scale").toInt(), 100);
        QCOMPARE(reopened.value("penWidth").toDouble(), 2.3);
        QCOMPARE(reopened.value("theme").toString(), "Paper");
    }

    void themes()
    {
        QTemporaryDir tmp;
        Settings settings(tmp.filePath("Settings"), false);
        QVERIFY(settings.setValues({{"theme", "Graphite"}, {"desk", "#112233"}}));
        QVERIFY(!settings.saveTheme("Light"));
        QVERIFY(!settings.saveTheme("../name"));
        QVERIFY(settings.saveTheme("Mực"));
        QVERIFY(!settings.saveTheme("mực"));
        QVERIFY(settings.setValue("theme", "Paper"));
        QCOMPARE(settings.value("desk").toString(), "");
        QVERIFY(settings.setValue("theme", "Mực"));
        QCOMPARE(settings.value("desk").toString(), "#112233");
        QCOMPARE(settings.value("themeBase").toString(), "Graphite");
        QVERIFY(settings.renameTheme("Mực", "Đêm"));
        QVERIFY(!settings.deleteTheme("Graphite"));
        const auto file = QUrl::fromLocalFile(tmp.filePath("theme.json"));
        QVERIFY(settings.exportTheme(file, "Đêm"));
        QVERIFY(settings.deleteTheme("Đêm"));
        QCOMPARE(settings.value("theme").toString(), "Graphite");
        QVERIFY(settings.previewImport(file));
        QCOMPARE(settings.importGroups(), QStringList{"Themes"});
        QVERIFY(settings.applyImport({"Themes"}));
        QCOMPARE(settings.themeNames(), QStringList{"Đêm"});
        QVERIFY(settings.previewImport(file));
        QVERIFY(settings.applyImport({"Themes"}));
        QCOMPARE(settings.themeNames().size(), 2);
        QVERIFY(settings.undoImport());
        QCOMPARE(settings.themeNames(), QStringList{"Đêm"});
    }

    void editCustomTheme()
    {
        QTemporaryDir tmp;
        const auto folder = tmp.filePath("Settings");
        Settings first(folder, false);
        QVERIFY(first.setValue("theme", "Dark"));
        QVERIFY(first.saveTheme("Night"));
        QVERIFY(first.setValue("accent", "#319080"));
        const auto theme = QUrl::fromLocalFile(tmp.filePath("theme.json"));
        const auto package = QUrl::fromLocalFile(tmp.filePath("settings.json"));
        QVERIFY(first.exportTheme(theme, "Night"));
        QVERIFY(first.exportSettings(package));
        const auto colors = Preferences::readJson(theme.toLocalFile()).value("themes").toObject();
        QCOMPARE(colors.value("Night").toObject().value("accent").toString(), "#319080");
        QCOMPARE(Preferences::readJson(package.toLocalFile()).value("themes").toObject(), colors);
        QVERIFY(first.setValue("theme", "Light"));
        QVERIFY(first.savePending());
        QCOMPARE(first.value("accent").toString(), "");
        QVERIFY(first.setValue("theme", "Night"));
        QCOMPARE(first.value("accent").toString(), "#319080");
        QVERIFY(first.savePending());
        Settings second(folder, false);
        QCOMPARE(second.value("accent").toString(), "#319080");
        QVERIFY(first.setValue("desk", "#112233"));
        QVERIFY(second.setValue("sidebar", "#335577"));
        QVERIFY(first.savePending());
        QVERIFY(second.savePending());
        first.reload();
        QCOMPARE(first.value("desk").toString(), "#112233");
        QCOMPARE(first.value("sidebar").toString(), "#335577");
    }

    void replaceActiveTheme()
    {
        QTemporaryDir tmp;
        Settings source(tmp.filePath("from"), false), target(tmp.filePath("to"), false);
        QVERIFY(source.setValues({{"theme", "Graphite"}, {"accent", "#eeaadd"}}));
        QVERIFY(source.saveTheme("Fog"));
        const auto input = QUrl::fromLocalFile(tmp.filePath("input.json"));
        const auto output = QUrl::fromLocalFile(tmp.filePath("output.json"));
        QVERIFY(source.exportTheme(input, "Fog"));
        QVERIFY(target.setValues({{"theme", "Paper"}, {"accent", "#220044"}}));
        QVERIFY(target.saveTheme("Fog"));
        QVERIFY(target.previewImport(input));
        QSignalSpy updates(&target, &Settings::valuesChanged);
        QVERIFY(target.applyImport({"Themes"}, "replace"));
        QCOMPARE(updates.size(), 1);
        QCOMPARE(target.value("themeBase").toString(), "Graphite");
        QCOMPARE(target.value("accent").toString(), "#eeaadd");
        QVERIFY(target.exportTheme(output, "Fog"));
        QCOMPARE(Preferences::readJson(output.toLocalFile()), Preferences::readJson(input.toLocalFile()));
        QVERIFY(target.undoImport());
        QCOMPARE(target.value("themeBase").toString(), "Paper");
        QCOMPARE(target.value("accent").toString(), "#220044");
    }

    void penButtonsTransferOnlyWhenSelected()
    {
        QTemporaryDir tmp;
        Settings source(tmp.filePath("source"), false);
        QCOMPARE(source.value("button1Action").toString(), "eraser");
        QCOMPARE(source.value("button2Action").toString(), "lasso");
        QCOMPARE(source.value("button2Mode").toString(), "hold");
        QVERIFY(!source.setValue("button2Mode", "repeat"));
        QVERIFY(!source.setValue("button1Action", "delete"));
        QVERIFY(source.setValues({{"button1Action", "pan"}, {"button1Mode", "toggle"},
                                  {"button2Action", "undo"}, {"penWidth", 1.1}}));
        const auto file = QUrl::fromLocalFile(tmp.filePath("buttons.json"));
        QVERIFY(source.exportSettings(file));
        const auto local = tmp.filePath("target");
        {
            Settings target(local, false);
            QVERIFY(target.setValue("penSensitivity", 125));
            QVERIFY(target.previewImport(file));
            QVERIFY(target.importGroups().contains("Pen buttons"));
            QVERIFY(target.applyImport({"Writing"}));
            QCOMPARE(target.value("button1Action").toString(), "eraser");
            QVERIFY(target.applyImport({"Pen buttons"}));
            QVERIFY(target.retry());
        }
        Settings reopened(local, false);
        QCOMPARE(reopened.value("button1Action").toString(), "pan");
        QCOMPARE(reopened.value("button1Mode").toString(), "toggle");
        QCOMPARE(reopened.value("button2Action").toString(), "undo");
        QVERIFY(reopened.reset("Pen buttons"));
        QCOMPARE(reopened.value("button1Action").toString(), "eraser");
        QCOMPARE(reopened.value("button2Action").toString(), "lasso");
        QCOMPARE(reopened.value("penSensitivity").toInt(), 125);
        QCOMPARE(reopened.value("penWidth").toDouble(), 1.1);
    }

    void portableSettings()
    {
        QTemporaryDir tmp;
        Settings source(tmp.filePath("source"), false);
        const auto file = QUrl::fromLocalFile(tmp.filePath("package.json"));
        QVERIFY(source.setValues({{"settingsSection", "Writing"}, {"startup", "restore"},
            {"lastTools", QVariantMap{{"calligraphyWidth", 2.1}}}, {"penWidth", 3.5},
            {"penMinimum", 14}, {"scale", 125}, {"accent", "#112233"}}));
        QVERIFY(source.saveTheme("Slate"));
        QVERIFY(source.exportSettings(file));
        const auto contents = bytes(file.toLocalFile());
        for (const auto key : {"settingsSection", "startup", "lastTools", "previous.json", "session"})
            QVERIFY(!contents.contains(key));
        Settings target(tmp.filePath("target"), false);
        QVERIFY(target.saveTheme("Slate"));
        QVERIFY(target.previewImport(file));
        QVERIFY(target.importConflicts().contains("Slate"));
        auto selected = target.importGroups();
        QVERIFY(selected.removeOne("Calibration"));
        QVERIFY(target.applyImport(selected));
        QVERIFY(target.previewing());
        QCOMPARE(target.value("scale").toInt(), 125);
        QCOMPARE(target.value("penWidth").toDouble(), .6);
        target.revert();
        QCOMPARE(target.value("scale").toInt(), 100);
        QVERIFY(!target.canUndoImport());
        QVERIFY(target.applyImport(selected));
        QVERIFY(target.keep());
        QCOMPARE(target.value("penWidth").toDouble(), 3.5);
        QCOMPARE(target.value("penMinimum").toInt(), 0);
        QCOMPARE(target.value("theme").toString(), "Slate 2");
        QVERIFY(target.setValue("reduceMotion", true));
        QVERIFY(target.retry());
        Settings reopened(tmp.filePath("target"), false);
        QVERIFY(reopened.canUndoImport());
        QVERIFY(reopened.undoImport());
        QCOMPARE(reopened.value("scale").toInt(), 100);
        QCOMPARE(reopened.value("theme").toString(), "Slate");
        QCOMPARE(reopened.value("penWidth").toDouble(), .6);
        QCOMPARE(reopened.value("reduceMotion").toBool(), true);
        QCOMPARE(reopened.themeNames().size(), 1);
        QVERIFY(reopened.setValue("penWidth", .8));
        QVERIFY(reopened.previewImport(file));
        QVERIFY(reopened.applyImport({"Writing"}, "keep"));
        QCOMPARE(reopened.value("penWidth").toDouble(), .8);
        QVERIFY(reopened.applyImport({"Writing"}, "replace"));
        QCOMPARE(reopened.value("penWidth").toDouble(), 3.5);
        QVERIFY(reopened.setValue("penWidth", 1.1));
        QVERIFY(!reopened.undoImport());
        QCOMPARE(reopened.value("penWidth").toDouble(), 1.1);
    }

    void untrustedFiles()
    {
        QTemporaryDir tmp;
        Settings settings(tmp.filePath("profile"), false);
        const auto file = QUrl::fromLocalFile(tmp.filePath("foreign.json"));
        QVERIFY(!settings.exportSettings(QUrl::fromLocalFile(tmp.filePath("document.folio"))));
        QVERIFY(!settings.exportSettings(QUrl::fromLocalFile(tmp.filePath("profile/settings.json"))));
        QVERIFY(settings.setValue("penWidth", 3.5));
        QVERIFY(settings.retry());
        const auto original = bytes(tmp.filePath("profile/settings.json"));
        const auto rejected = [&](const QJsonObject &items, const QJsonObject &themes) {
            QVERIFY(Preferences::writeJson(file.toLocalFile(), {{"schemaVersion", 1}, {"values", items}, {"themes", themes}}));
            QVERIFY(!settings.previewImport(file));
            QVERIFY(!settings.applyImport({"Writing"}));
            QCOMPARE(settings.value("penWidth").toDouble(), 3.5);
            QCOMPARE(bytes(tmp.filePath("profile/settings.json")), original);
        };
        rejected({{"penWidth", 2}, {"lastTools", QJsonObject{}}}, {});
        rejected({{"penWidth", 2}, {"penColor", "file:///secret"}}, {});
        rejected({{"theme", "Missing"}}, {});
        rejected({}, {{"Bad", QJsonObject{{"script", "2+2"}}}});
        rejected({{"lastDocument", "secret.folio"}}, {});
    }
};

QTEST_GUILESS_MAIN(SettingsTests)
#include "settings_tests.moc"
