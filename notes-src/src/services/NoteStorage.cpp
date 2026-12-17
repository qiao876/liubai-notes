#include "NoteStorage.h"
#include "NoteRepository.h"
#include <QDir>
#include <QFile>
#include <QLockFile>
#include <QSaveFile>
#include <QTemporaryFile>
namespace
{
bool copyAtomic(const QString &from, const QString &to, QString &error)
{
    QFile source(from);
    if (!source.open(QIODevice::ReadOnly))
    {
        error = source.errorString();
        return false;
    }
    const auto bytes = source.readAll();
    if (source.error() != QFileDevice::NoError)
    {
        error = source.errorString();
        return false;
    }
    QSaveFile target(to);
    if (!target.open(QIODevice::WriteOnly) || target.write(bytes) != bytes.size() ||
        !target.commit())
    {
        error = target.errorString();
        return false;
    }
    return true;
}
} // namespace
bool NoteStorage::prepare(const QString &directory, const QString &legacyDirectory, QString &error)
{
    error.clear();
    if (!QDir().mkpath(directory))
    {
        error = QStringLiteral("无法创建程序目录下的 data 文件夹，请将软件安装到可写入的位置。");
        return false;
    }
    QTemporaryFile probe(QDir(directory).filePath(".write-XXXXXX"));
    if (!probe.open())
    {
        error = QStringLiteral(
            "程序目录下的 data 文件夹不可写入，请检查安装目录权限。不会改用其他保存位置。");
        return false;
    }
    probe.close();
    const auto target = QDir(directory).filePath("notes.json");
    if (QFile::exists(target))
        return true;
    const auto legacy = QDir(legacyDirectory).filePath("notes.json");
    if (!QFile::exists(legacy))
        return NoteRepository(target).save({}, error);
    QLockFile legacyLock(QDir(legacyDirectory).filePath("app.lock"));
    legacyLock.setStaleLockTime(0);
    if (!legacyLock.tryLock(100))
    {
        error = QStringLiteral("请先从托盘完全退出旧版笔记，再启动新版以复制原有数据。");
        return false;
    }
    QList<Note> notes;
    if (!NoteRepository(legacy).load(notes, error))
        return false;
    const auto backup = target + ".bak";
    if (QFile::exists(legacy + ".bak") && !QFile::exists(backup) &&
        !copyAtomic(legacy + ".bak", backup, error))
        return false;
    return copyAtomic(legacy, target, error);
}
