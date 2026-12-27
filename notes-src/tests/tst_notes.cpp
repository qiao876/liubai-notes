#include "app/DesktopActions.h"
#include "services/MaterialSettings.h"
#include "services/NoteService.h"
#include "services/NoteStorage.h"
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>
#ifdef Q_OS_WIN
#include <windows.h>
#endif
class Tests : public QObject
{
    Q_OBJECT
  private slots:
    void globalHotkeyDispatch()
    {
#ifdef Q_OS_WIN
        DesktopActions actions({});
        if (!actions.setShortcuts(true))
            QSKIP("Global keys are in use");
        QSignalSpy opened(&actions, &DesktopActions::showRequested);
        QSignalSpy added(&actions, &DesktopActions::newNoteRequested);
        MSG message{};
        message.message = WM_HOTKEY;
        message.wParam = 0x1461;
        QVERIFY(actions.nativeEventFilter("windows_dispatcher_MSG", &message, nullptr));
        QCOMPARE(opened.count(), 1);
        QCOMPARE(added.count(), 0);
        message.wParam = 0x1462;
        QVERIFY(actions.nativeEventFilter("windows_dispatcher_MSG", &message, nullptr));
        QCOMPARE(opened.count(), 2);
        QCOMPARE(added.count(), 1);
        QVERIFY(actions.setShortcuts(false));
        QVERIFY(!actions.nativeEventFilter("windows_dispatcher_MSG", &message, nullptr));
#endif
    }
    void liveUpdateCheck()
    {
        if (!qEnvironmentVariableIsSet("NOTES_TEST_UPDATES"))
            QSKIP("Live GitHub test is opt-in");
        QCoreApplication::setApplicationVersion("1.0.0");
        DesktopActions actions({});
        QSignalSpy result(&actions, &DesktopActions::updateResult);
        actions.checkUpdates();
        QVERIFY(actions.checking());
        actions.checkUpdates();
        QTRY_COMPARE_WITH_TIMEOUT(result.count(), 1, 20000);
        QVERIFY(!actions.checking());
        QVERIFY2(result.first()[1].toBool(), qPrintable(result.first()[0].toString()));
    }
    void pausedTimersPersist()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("notes.json");
        NoteService service(path);
        const auto id = service.create();
        QVERIFY(!service.pause(id));
        QVERIFY(service.start(id, 3, 3));
        QVERIFY(service.flush());
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        auto data = QJsonDocument::fromJson(file.readAll()).object();
        file.close();
        auto notes = data["notes"].toArray();
        auto record = notes.first().toObject();
        record["deadline"] =
            QDateTime::currentDateTimeUtc().addSecs(-1).toString(Qt::ISODateWithMs);
        notes[0] = record;
        data["notes"] = notes;
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(data).toJson());
        file.close();
        NoteService running(path);
        QVERIFY(running.pause(id));
        const auto remaining = running.get(id)["pausedMs"].toLongLong();
        QVERIFY(remaining > 0 && remaining <= 180000);
        QCOMPARE(running.get(id)["deadline"].toLongLong(), 0);
        QCOMPARE(running.get(id)["completedCycles"].toInt(), 1);
        NoteService reopened(path);
        QVERIFY(reopened.writable());
        QSignalSpy due(&reopened, &NoteService::due);
        reopened.check(QDateTime::currentDateTimeUtc().addDays(2));
        QCOMPARE(due.count(), 0);
        QCOMPARE(reopened.get(id)["pausedMs"].toLongLong(), remaining);
        QVERIFY(reopened.resume(id));
        const auto deadline = reopened.get(id)["deadline"].toLongLong();
        QVERIFY(deadline > reopened.now());
        QCOMPARE(reopened.get(id)["pausedMs"].toLongLong(), 0);
        reopened.check(QDateTime::fromMSecsSinceEpoch(deadline, QTimeZone::UTC));
        QCOMPARE(due.count(), 1);
        QCOMPARE(reopened.get(id)["completedCycles"].toInt(), 2);
        QVERIFY(reopened.pause(id));
        QVERIFY(reopened.get(id)["pausedMs"].toLongLong() <= 180000);
        QVERIFY(reopened.remove(id));
        QVERIFY(reopened.restore(id));
        QCOMPARE(reopened.get(id)["pausedMs"].toLongLong(), 0);
        QVERIFY(!reopened.resume(id));
    }
    void themesAndUpdateMetadata()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("appearance.json");
        MaterialSettings settings(path);
        QCOMPARE(settings.theme(), "system");
        QVERIFY(settings.setTheme("dark"));
        QVERIFY(settings.setMode("frost"));
        QCOMPARE(MaterialSettings(path).theme(), "dark");
        QVERIFY(settings.setTheme("light"));
        QCOMPARE(MaterialSettings(path).mode(), "frost");
        QVERIFY(!settings.setTheme("invalid"));
        QCOMPARE(settings.theme(), "light");
        QCOMPARE(DesktopActions::latestVersion(
                     R"({"tag_name":"v1.10.0","draft":false,"prerelease":false})"),
                 "1.10.0");
        QVERIFY(DesktopActions::latestVersion(
                    R"({"tag_name":"v2.0.0","draft":false,"prerelease":true})")
                    .isEmpty());
        QVERIFY(DesktopActions::latestVersion(
                    R"({"tag_name":"v1.2.0/sub","draft":false,"prerelease":false})")
                    .isEmpty());
        QVERIFY(DesktopActions::latestVersion("invalid").isEmpty());
    }
    void mediaAndMarkdownRoundTrip()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("notes.json");
        const auto image = dir.filePath("sample.png");
        QImage bitmap(24, 32, QImage::Format_RGB32);
        bitmap.fill(Qt::blue);
        QVERIFY(bitmap.save(image));
        NoteService service(path);
        const auto id = service.create();
        QVERIFY(service.edit(id, "test", QStringLiteral("中文\n**bold**")));
        const auto url = QUrl::fromLocalFile(image);
        QVERIFY(service.insertMedia(id, url, 999).isEmpty());
        QVERIFY(!service.insertMedia(id, url, 0).isEmpty());
        const auto body = service.get(id)["body"].toString();
        QVERIFY(QFile::remove(image));
        const auto md = QUrl::fromLocalFile(dir.filePath("export.md"));
        const auto txt = QUrl::fromLocalFile(dir.filePath("export.txt"));
        const auto backup = QUrl::fromLocalFile(dir.filePath("export.json"));
        QVERIFY(service.exportText(id, md));
        QVERIFY(service.exportText(id, txt));
        QVERIFY(!service.exportText(id, md));
        QVERIFY(service.exportBackup(backup));
        const auto imported = service.importText(md);
        QVERIFY(!imported.isEmpty());
        QCOMPARE(service.get(imported)["body"].toString(), body);
        const auto plain = service.importText(txt);
        QCOMPARE(service.get(plain)["body"].toString(), body);
        NoteService reopened(path);
        const auto key = body.section("media/", 1).section(')', 0, 0);
        QVERIFY(!reopened.mediaUrl(imported, key).isEmpty());
        QVERIFY(reopened.mediaUrl(plain, key).isEmpty());
        QVERIFY(reopened.mediaUrl(id, "../notes.json").isEmpty());
        QVERIFY(reopened.edit(id, "test", "removed"));
        QVERIFY(reopened.mediaUrl(id, key).isEmpty());
        QVERIFY(reopened.edit(id, "test", body));
        QVERIFY(!reopened.mediaUrl(id, key).isEmpty());
        QCOMPARE(reopened.prepareRestore(backup), 1);
        QVERIFY(reopened.confirmRestore());
        QVERIFY(!reopened.mediaUrl(id, key).isEmpty());
        QFile invalid(dir.filePath("invalid.txt"));
        QVERIFY(invalid.open(QIODevice::WriteOnly));
        invalid.write(QByteArray::fromHex("ffff"));
        invalid.close();
        QVERIFY(reopened.importText(QUrl::fromLocalFile(invalid.fileName())).isEmpty());
        QVERIFY(reopened.insertMedia(id, QUrl::fromLocalFile(invalid.fileName()), 0).isEmpty());
        QVERIFY(reopened.importText(QUrl("https://example.com/remote.md")).isEmpty());
        QVERIFY(reopened.flush());
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        auto root = QJsonDocument::fromJson(file.readAll()).object();
        file.close();
        QCOMPARE(root["version"].toInt(), 4);
        auto entries = root["notes"].toArray();
        auto entry = entries[0].toObject();
        entry["media"] = QJsonObject{{key, "bad"}};
        entries[0] = entry;
        root["notes"] = entries;
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(root).toJson());
        file.close();
        QVERIFY(!NoteService(path).writable());
    }
    void manageNotesAndMigrateV2()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("notes.json");
        QFile source(path);
        QVERIFY(source.open(QIODevice::WriteOnly));
        source.write(
            R"({"version":2,"notes":[{"id":"old","title":"Z","body":"old body","updated":"2025-01-01T00:00:00Z","deadline":"","deleted":false,"notified":false,"durationSeconds":0,"totalCycles":1,"completedCycles":0,"preview":true}]})");
        source.close();
        NoteService service(path);
        QVERIFY(service.writable());
        QVERIFY(!service.get("old")["pinned"].toBool());
        QVERIFY(service.get("old")["tags"].toStringList().isEmpty());
        const auto id = service.create();
        QVERIFY(service.edit(id, "A", "first"));
        QVERIFY(service.setTags("old", QStringLiteral(" Git, git，工作 , C++ ")));
        QVERIFY(!service.setTags("old", QString(25, 'x')));
        QVERIFY(!service.setTags("old", "1,2,3,4,5,6,7,8,9,10,11,12,13"));
        QVERIFY(service.setPinned("old", true));
        QVERIFY(service.setSortMode("title"));
        QCOMPARE(service.notes().first().toMap()["id"].toString(), "old");
        NoteService reopened(path);
        QCOMPARE(reopened.sortMode(), "title");
        QCOMPARE(reopened.get("old")["tags"].toStringList(),
                 (QStringList{"Git", QStringLiteral("工作"), "C++"}));
        QVERIFY(reopened.get("old")["preview"].toBool());
        QVERIFY(reopened.get("old")["pinned"].toBool());
        QVERIFY(reopened.setPinned("old", false));
        QCOMPARE(reopened.notes().first().toMap()["id"].toString(), id);
        QVERIFY(reopened.setSortMode("updated"));
        QVERIFY(reopened.edit("old", "Z", "new body"));
        QCOMPARE(reopened.notes().first().toMap()["id"].toString(), "old");
        QVERIFY(reopened.setSortMode("created"));
        QCOMPARE(reopened.notes().first().toMap()["id"].toString(), id);
        QVERIFY(reopened.remove("old"));
        QVERIFY(!reopened.setTags("old", "test"));
        QVERIFY(reopened.restore("old"));
        QVERIFY(reopened.setTags("old", ""));
        QVERIFY(reopened.get("old")["tags"].toStringList().isEmpty());
    }
    void backupRestoreAndSafety()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("notes.json");
        const auto backup = QUrl::fromLocalFile(dir.filePath("export.json"));
        NoteService s(path);
        const auto id = s.create();
        QVERIFY(s.setPinned(id, true));
        QVERIFY(s.setTags(id, "git"));
        QVERIFY(s.edit(id, "title", "snapshot"));
        QVERIFY(s.exportBackup(backup));
        QVERIFY(!s.exportBackup(backup));
        QVERIFY(!s.exportBackup(QUrl::fromLocalFile(path)));
        QVERIFY(s.edit(id, "title", "draft"));
        QVERIFY(!s.exportBackup(QUrl("https://example.com/test.json")));
        QCOMPARE(s.prepareRestore(backup), 1);
        s.cancelRestore();
        QVERIFY(!s.confirmRestore());
        QCOMPARE(s.get(id)["body"].toString(), "draft");
        QCOMPARE(s.prepareRestore(backup), 1);
        QVERIFY(s.confirmRestore());
        QCOMPARE(s.get(id)["body"].toString(), "snapshot");
        const QDir history(s.backupFolder().toLocalFile());
        const auto files = history.entryList({"*.json"}, QDir::Files);
        QCOMPARE(files.size(), 1);
        QCOMPARE(NoteService(history.filePath(files.first())).get(id)["body"].toString(), "draft");
        QVERIFY(s.edit(id, "title", "latest"));
        QCOMPARE(s.prepareRestore(QUrl::fromLocalFile(path + ".bak")), 1);
        QVERIFY(s.confirmRestore());
        QCOMPARE(s.get(id)["body"].toString(), "draft");
        QVERIFY(s.get(id)["pinned"].toBool());
        QVERIFY(s.edit(id, "title", "protected"));
        QVERIFY(s.flush());
        QVERIFY(QFile::remove(path + ".bak"));
        QVERIFY(QDir().mkdir(path + ".bak"));
        QCOMPARE(s.prepareRestore(backup), 1);
        QVERIFY(!s.confirmRestore());
        QCOMPARE(s.get(id)["body"].toString(), "protected");
        QCOMPARE(NoteService(path).get(id)["body"].toString(), "protected");
        QFile damaged(path);
        QVERIFY(damaged.open(QIODevice::WriteOnly));
        damaged.write("damaged");
        damaged.close();
        NoteService readOnly(path);
        QVERIFY(!readOnly.writable());
        QCOMPARE(readOnly.prepareRestore(QUrl::fromLocalFile(path)), -1);
        QCOMPARE(readOnly.prepareRestore(backup), 1);
        QVERIFY(readOnly.confirmRestore());
        QVERIFY(readOnly.writable());
        QCOMPARE(readOnly.get(id)["body"].toString(), "snapshot");
        QCOMPARE(history.entryList({"*.damaged"}, QDir::Files).size(), 1);
    }
    void materialPreferencePersists()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("appearance.json");
        MaterialSettings settings(path);
        QCOMPARE(settings.mode(), QString("porcelain"));
        QVERIFY(!QFile::exists(path));
        QVERIFY(settings.setMode("frost"));
        MaterialSettings reopened(path);
        QCOMPARE(reopened.mode(), QString("frost"));
        QVERIFY(reopened.setMode("liquid"));
        MaterialSettings liquid(path);
        QCOMPARE(liquid.mode(), QString("liquid"));
        QVERIFY(!liquid.setMode("unknown"));
        QCOMPARE(liquid.mode(), QString("liquid"));
        QVERIFY(liquid.setTheme("light"));
        QVERIFY(liquid.setMode("fluorescent"));
        MaterialSettings restored(path);
        QCOMPARE(restored.mode(), QString("fluorescent"));
        QCOMPARE(restored.theme(), QString("light"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("broken");
        file.close();
        MaterialSettings broken(path);
        QCOMPARE(broken.mode(), QString("porcelain"));
        QVERIFY(!broken.error().isEmpty());
        QVERIFY(broken.setMode("porcelain"));
        QVERIFY(broken.error().isEmpty());
        MaterialSettings memory;
        QVERIFY(memory.setMode("liquid"));
        QCOMPARE(memory.mode(), QString("liquid"));
        MaterialSettings failure(dir.path());
        QVERIFY(!failure.setMode("frost"));
        QCOMPARE(failure.mode(), QString("porcelain"));
        QVERIFY(!failure.error().isEmpty());
    }
    void previewStatePersists()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("notes.json");
        NoteService service(path);
        const auto a = service.create(), b = service.create();
        const auto updated = service.get(a)["updated"];
        QVERIFY(service.setPreview(a, true));
        QCOMPARE(service.get(a)["updated"], updated);
        QVERIFY(!service.get(b)["preview"].toBool());
        QVERIFY(!service.setPreview("missing", true));
        QTRY_VERIFY(!service.dirty());
        NoteService reopened(path);
        QVERIFY(reopened.get(a)["preview"].toBool());
        QVERIFY(!reopened.get(b)["preview"].toBool());
        QVERIFY(reopened.remove(a));
        QVERIFY(reopened.restore(a));
        QVERIFY(reopened.get(a)["preview"].toBool());
        QVERIFY(reopened.setPreview(a, false));
        QVERIFY(reopened.flush());
        NoteService restored(path);
        QVERIFY(!restored.get(a)["preview"].toBool());
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        auto root = QJsonDocument::fromJson(file.readAll()).object();
        file.close();
        auto array = root["notes"].toArray();
        auto note = array[0].toObject();
        note.remove("preview");
        array[0] = note;
        root["notes"] = array;
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(QJsonDocument(root).toJson());
        file.close();
        NoteService legacy(path);
        QVERIFY(legacy.writable());
        QVERIFY(!legacy.get(note["id"].toString())["preview"].toBool());
        note["preview"] = "invalid";
        array[0] = note;
        root["notes"] = array;
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(QJsonDocument(root).toJson());
        file.close();
        NoteService invalid(path);
        QVERIFY(!invalid.writable());
        QVERIFY(!invalid.setPreview(a, true));
    }
    void repeatedTimers()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("notes.json");
        NoteService service(path);
        const auto id = service.create();
        QVERIFY(!service.start(id, 1, 0));
        QVERIFY(!service.start(id, 1, 101));
        QVERIFY(service.start(id, 1, 3));
        const auto first = QDateTime::fromMSecsSinceEpoch(service.get(id)["deadline"].toLongLong(),
                                                          QTimeZone::UTC);
        QSignalSpy spy(&service, &NoteService::due);
        service.check(first);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.first().at(1).toStringList(), QStringList{id});
        QCOMPARE(service.get(id)["completedCycles"].toInt(), 1);
        QVERIFY(!service.get(id)["notified"].toBool());
        service.check(first);
        QCOMPARE(spy.count(), 1);
        NoteService reopened(path);
        QCOMPARE(reopened.get(id)["totalCycles"].toInt(), 3);
        QCOMPARE(reopened.get(id)["completedCycles"].toInt(), 1);
        QSignalSpy replay(&reopened, &NoteService::due);
        reopened.check(first.addSecs(180));
        QCOMPARE(replay.count(), 1);
        QCOMPARE(reopened.get(id)["completedCycles"].toInt(), 3);
        QVERIFY(reopened.get(id)["notified"].toBool());
        reopened.check(first.addSecs(240));
        QCOMPARE(replay.count(), 1);
        QVERIFY(reopened.stop(id));
        QVERIFY(reopened.start(id, 5, 2));
        QCOMPARE(reopened.get(id)["completedCycles"].toInt(), 0);
    }
    void oldDataAndInvalidCounts()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("notes.json");
        NoteRepository repository(path);
        QString error;
        QList<Note> notes{
            {"old", "title", "body", QDateTime::currentDateTimeUtc(), {}, false, false}};
        QVERIFY(repository.save(notes, error));
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        auto root = QJsonDocument::fromJson(file.readAll()).object();
        file.close();
        root["version"] = 1;
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(QJsonDocument(root).toJson());
        file.close();
        NoteService migrated(path);
        QCOMPARE(migrated.get("old")["totalCycles"].toInt(), 1);
        QVERIFY(migrated.start("old", 1, 2));
        QVERIFY(file.open(QIODevice::ReadOnly));
        root = QJsonDocument::fromJson(file.readAll()).object();
        file.close();
        auto array = root["notes"].toArray();
        auto note = array[0].toObject();
        note["totalCycles"] = 1.5;
        array[0] = note;
        root["notes"] = array;
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(QJsonDocument(root).toJson());
        file.close();
        NoteService invalid(path);
        QVERIFY(!invalid.writable());
    }
    void permanentDeletion()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("notes.json");
        NoteService service(path);
        const auto active = service.create();
        QVERIFY(!service.purge(active));
        QVERIFY(!service.purge("missing"));
        const auto removed = service.create();
        QVERIFY(service.edit(removed, "trash title", "trash body"));
        QVERIFY(service.remove(removed));
        QVERIFY(service.purge(removed));
        QVERIFY(service.get(removed).isEmpty());
        QVERIFY(!service.restore(removed));
        QVERIFY(!service.get(active).isEmpty());
        NoteService reopened(path);
        QVERIFY(reopened.get(removed).isEmpty());
        QVERIFY(!reopened.get(active).isEmpty());
        NoteService backup(path + ".bak");
        QVERIFY(backup.writable());
        QVERIFY(backup.get(removed).isEmpty());
        QVERIFY(!backup.get(active).isEmpty());
    }
    void failedDeletionRetainsTrash()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("notes.json");
        NoteService service(path);
        const auto id = service.create();
        QVERIFY(service.edit(id, "keep me", "content"));
        QVERIFY(service.flush());
        QVERIFY(service.remove(id));
        QVERIFY(QFile::remove(path + ".bak"));
        QVERIFY(QDir().mkdir(path + ".bak"));
        QVERIFY(!service.purge(id));
        QVERIFY(!service.error().isEmpty());
        QCOMPARE(service.get(id)["body"].toString(), "content");
        QVERIFY(service.get(id)["deleted"].toBool());
        NoteService reopened(path);
        QVERIFY(reopened.get(id)["deleted"].toBool());
        QVERIFY(QDir().rmdir(path + ".bak"));
        QVERIFY(service.purge(id));
    }
    void batchOperations()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("notes.json");
        NoteService service(path);
        const auto a = service.create(), b = service.create(), other = service.create();
        QVERIFY(!service.applyBatch({a, "missing"}, "remove"));
        QVERIFY(!service.get(a)["deleted"].toBool());
        QVERIFY(!service.applyBatch({a, a}, "remove"));
        QVERIFY(!service.applyBatch({a, b}, "purge"));
        QVERIFY(service.applyBatch({a, b}, "remove"));
        QVERIFY(service.get(a)["deleted"].toBool());
        QVERIFY(service.get(b)["deleted"].toBool());
        QVERIFY(!service.get(other)["deleted"].toBool());
        QVERIFY(!service.applyBatch({a, other}, "restore"));
        QVERIFY(service.get(a)["deleted"].toBool());
        QVERIFY(service.applyBatch({a, b}, "restore"));
        QVERIFY(!service.get(a)["deleted"].toBool());
        QVERIFY(service.applyBatch({a, b}, "remove"));
        QVERIFY(QFile::remove(path + ".bak"));
        QVERIFY(QDir().mkdir(path + ".bak"));
        QVERIFY(!service.applyBatch({a, b}, "purge"));
        QVERIFY(service.get(a)["deleted"].toBool());
        QVERIFY(service.get(b)["deleted"].toBool());
        QVERIFY(QDir().rmdir(path + ".bak"));
        QVERIFY(service.applyBatch({a, b}, "purge"));
        NoteService reopened(path);
        QVERIFY(reopened.get(a).isEmpty());
        QVERIFY(reopened.get(b).isEmpty());
        QVERIFY(!reopened.get(other).isEmpty());
    }
    void installationDirectoryStorage()
    {
        QTemporaryDir dir;
        const auto oldDir = dir.filePath("legacy"), target = dir.filePath("install/data");
        QVERIFY(QDir().mkpath(oldDir));
        const auto oldPath = oldDir + "/notes.json";
        NoteService old(oldPath);
        const auto id = old.create();
        QVERIFY(old.edit(id, "old title", "old body"));
        QVERIFY(old.flush());
        QVERIFY(old.start(id, 25, 3));
        QString error;
        {
            QLockFile lock(oldDir + "/app.lock");
            QVERIFY(lock.tryLock());
            QVERIFY(!NoteStorage::prepare(target, oldDir, error));
            QVERIFY(!QFile::exists(target + "/notes.json"));
        }
        QVERIFY(NoteStorage::prepare(target, oldDir, error));
        NoteService migrated(target + "/notes.json");
        QCOMPARE(migrated.get(id)["body"].toString(), "old body");
        QCOMPARE(migrated.get(id)["totalCycles"].toInt(), 3);
        QVERIFY(QFile::exists(target + "/notes.json.bak"));
        QVERIFY(QFile::exists(oldPath));
        QVERIFY(migrated.edit(id, "new title", "new body"));
        QVERIFY(migrated.flush());
        QVERIFY(NoteStorage::prepare(target, oldDir, error));
        NoteService reopened(target + "/notes.json");
        QCOMPARE(reopened.get(id)["body"].toString(), "new body");
        NoteService unchanged(oldPath);
        QCOMPARE(unchanged.get(id)["body"].toString(), "old body");
        const auto fresh = dir.filePath("fresh/data");
        QVERIFY(NoteStorage::prepare(fresh, dir.filePath("missing"), error));
        QVERIFY(QFile::exists(fresh + "/notes.json"));
        NoteService blank(fresh + "/notes.json");
        QVERIFY(blank.notes().isEmpty());
    }
    void corruptMigrationPreservesOriginal()
    {
        QTemporaryDir dir;
        const auto oldDir = dir.filePath("legacy");
        QVERIFY(QDir().mkpath(oldDir));
        QFile f(oldDir + "/notes.json");
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("broken");
        f.close();
        QString error;
        const auto target = dir.filePath("install/data");
        QVERIFY(!NoteStorage::prepare(target, oldDir, error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!QFile::exists(target + "/notes.json"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("broken"));
        QFile blocked(dir.filePath("blocked"));
        QVERIFY(blocked.open(QIODevice::WriteOnly));
        blocked.close();
        QVERIFY(!NoteStorage::prepare(blocked.fileName() + "/data", oldDir, error));
    }
    void recoveryPrefersLocalBackup()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("notes.json");
        const auto oldDir = dir.filePath("legacy");
        QVERIFY(QDir().mkdir(oldDir));
        NoteService legacy(oldDir + "/notes.json");
        const auto oldId = legacy.create();
        QVERIFY(legacy.flush());
        NoteService backup(path + ".bak");
        const auto id = backup.create();
        QVERIFY(backup.edit(id, "local", "original body"));
        QVERIFY(backup.flush());
        QString error;
        bool recovered = false;
        QVERIFY(NoteStorage::prepare(dir.path(), oldDir, error, &recovered));
        QVERIFY(recovered);
        NoteService restored(path);
        QVERIFY(restored.writable());
        QVERIFY(restored.get(oldId).isEmpty());
        QCOMPARE(restored.get(id)["body"].toString(), "original body");
        QVERIFY(restored.edit(id, "changed", "new body"));
        QVERIFY(restored.flush());
        NoteService last(path + ".bak");
        QCOMPARE(last.get(id)["body"].toString(), "original body");
        QVERIFY(NoteStorage::prepare(dir.path(), oldDir, error, &recovered));
        QVERIFY(!recovered);
        QCOMPARE(NoteService(path).get(id)["body"].toString(), "new body");
    }
    void invalidBackupNeverCreatesEmptyFile()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("notes.json");
        QFile backup(path + ".bak");
        QVERIFY(backup.open(QIODevice::WriteOnly));
        backup.write("damaged");
        backup.close();
        QString error;
        QVERIFY(!NoteStorage::prepare(dir.path(), dir.filePath("missing"), error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!QFile::exists(path));
        QVERIFY(backup.open(QIODevice::ReadOnly));
        QCOMPARE(backup.readAll(), QByteArray("damaged"));
    }
    void damagedOriginalDoesNotOverwriteBackup()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("notes.json");
        NoteService service(path);
        const auto id = service.create();
        QVERIFY(service.flush());
        QVERIFY(service.start(id, 10));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("broken");
        file.close();
        QVERIFY(service.edit(id, "title", "unsaved"));
        QVERIFY(!service.flushForExit());
        QVERIFY(service.dirty());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray("broken"));
        NoteService backup(path + ".bak");
        QVERIFY(backup.writable());
        QVERIFY(!backup.get(id).isEmpty());
    }
    void failedTimerChangesKeepPreviousStateAndEdits()
    {
        QTemporaryDir dir;
        const auto path = dir.filePath("notes.json");
        const auto blocked = path + ".bak";
        NoteService service(path);
        const auto id = service.create();
        QVERIFY(service.flush());
        QVERIFY(QDir().mkdir(blocked));
        QVERIFY(!service.start(id, 5, 3));
        QVERIFY(!service.error().isEmpty());
        QVERIFY(!service.dirty());
        QCOMPARE(service.get(id)["deadline"].toLongLong(), 0);
        QVERIFY(QDir().rmdir(blocked));
        QVERIFY(service.start(id, 15, 4));
        const auto deadline = service.get(id)["deadline"];
        QVERIFY(QFile::remove(blocked));
        QVERIFY(QDir().mkdir(blocked));
        QVERIFY(service.edit(id, "edited", "keep this draft"));
        QVERIFY(!service.stop(id));
        QVERIFY(!service.start(id, 1, 2));
        QCOMPARE(service.get(id)["deadline"], deadline);
        QCOMPARE(service.get(id)["totalCycles"].toInt(), 4);
        QCOMPARE(service.get(id)["body"].toString(), "keep this draft");
        QVERIFY(service.dirty());
        QVERIFY(!service.flushForExit());
        QCOMPARE(NoteService(path).get(id)["deadline"], deadline);
        QVERIFY(QDir().rmdir(blocked));
        QVERIFY(service.flushForExit());
        QVERIFY(service.error().isEmpty());
        NoteService reopened(path);
        QCOMPARE(reopened.get(id)["deadline"], deadline);
        QCOMPARE(reopened.get(id)["body"].toString(), "keep this draft");
    }
    void persistence()
    {
        QTemporaryDir dir;
        auto p = dir.filePath("notes.json");
        QString id;
        {
            NoteService s(p);
            id = s.create();
            QVERIFY(s.edit(id, QStringLiteral("中文标题"), "a\nb"));
            QVERIFY(s.flush());
            QVERIFY(s.start(id, 25));
            QVERIFY(s.flush());
        }
        NoteService s(p);
        QCOMPARE(s.get(id)["body"].toString(), "a\nb");
        QVERIFY(s.get(id)["deadline"].toLongLong() > 0);
        QVERIFY(QFile::exists(p + ".bak"));
    }
    void catchup()
    {
        QTemporaryDir d;
        auto p = d.filePath("notes.json");
        NoteService s(p);
        auto id = s.create();
        QVERIFY(s.start(id, 1));
        QVERIFY(!s.start(id, 0));
        QSignalSpy spy(&s, &NoteService::due);
        s.check(QDateTime::currentDateTimeUtc().addSecs(61));
        QCOMPARE(spy.count(), 1);
        s.check(QDateTime::currentDateTimeUtc().addSecs(90));
        QCOMPARE(spy.count(), 1);
        NoteService reopened(p);
        QSignalSpy replay(&reopened, &NoteService::due);
        reopened.check(QDateTime::currentDateTimeUtc().addSecs(100));
        QCOMPARE(replay.count(), 0);
        QVERIFY(reopened.get(id)["notified"].toBool());
        QVERIFY(reopened.stop(id));
        QCOMPARE(reopened.get(id)["deadline"].toLongLong(), 0);
    }
    void trash()
    {
        QTemporaryDir d;
        NoteService s(d.filePath("notes.json"));
        auto id = s.create();
        s.start(id, 1);
        QVERIFY(s.remove(id));
        QVERIFY(!s.edit(id, "x", "y"));
        QVERIFY(s.restore(id));
        QVERIFY(!s.get(id)["deleted"].toBool());
        QCOMPARE(s.get(id)["deadline"].toLongLong(), 0);
    }
    void corruptProtection()
    {
        QTemporaryDir d;
        auto p = d.filePath("notes.json");
        QFile f(p);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("broken");
        f.close();
        NoteService s(p);
        QVERIFY(!s.writable());
        QVERIFY(s.create().isEmpty());
        QVERIFY(!s.flush());
        QVERIFY(s.flushForExit());
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("broken"));
    }
};
QTEST_GUILESS_MAIN(Tests)
#include "tst_notes.moc"
