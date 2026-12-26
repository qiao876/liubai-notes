#include "NoteStorage.h"
#include "NoteRepository.h"
#include <QDir>
#include <QFile>
#include <QLockFile>
#include <QTemporaryFile>
bool NoteStorage::prepare(const QString &directory, const QString &legacyDirectory, QString &error,
                          bool *recovered)
{
    error.clear();
    if (recovered)
        *recovered = false;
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
    const auto backup = target + ".bak";
    if (QFile::exists(backup))
    {
        // Local backups take precedence over both legacy data and an empty first run.
        if (!NoteRepository(backup).copyValidatedTo(target, error))
        {
            error =
                QStringLiteral("无法从 data/notes.json.bak 恢复笔记，已保留备份并停止初始化。\n") +
                error;
            return false;
        }
        if (recovered)
            *recovered = true;
        return true;
    }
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
    // Never leave only the older backup in the new directory on interrupted migration.
    if (!NoteRepository(legacy).copyValidatedTo(target, error))
        return false;
    if (QFile::exists(legacy + ".bak") &&
        !NoteRepository(legacy + ".bak").copyValidatedTo(backup, error))
    {
        error =
            QStringLiteral("已迁移主文件，旧备份无法复制，仍保留在原目录。请重新启动。\n") + error;
        return false;
    }
    return true;
}
