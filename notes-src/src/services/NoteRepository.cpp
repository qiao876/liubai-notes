#include "NoteRepository.h"
#include "NoteMedia.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <algorithm>
namespace
{
QString stamp(const QDateTime &d)
{
    return d.isValid() ? d.toUTC().toString(Qt::ISODateWithMs) : QString{};
}
bool readNotes(QFile &f, QList<Note> &notes, QByteArray &bytes, QString &error)
{
    if (!f.open(QIODevice::ReadOnly))
    {
        error = f.errorString();
        return false;
    }
    bytes = f.readAll();
    if (f.error() != QFileDevice::NoError)
    {
        error = f.errorString();
        return false;
    }
    f.close();
    QJsonParseError e;
    auto doc = QJsonDocument::fromJson(bytes, &e);
    auto root = doc.object();
    auto fail = [&]
    {
        error =
            QStringLiteral("笔记文件无法读取，已停止写入。请检查 notes.json 或 notes.json.bak。");
        return false;
    };
    const int version = root["version"].toInt();
    if (e.error != QJsonParseError::NoError || !doc.isObject() || version < 1 || version > 5 ||
        !root["notes"].isArray())
        return fail();
    QList<Note> loaded;
    QSet<QString> ids;
    for (const auto &v : root["notes"].toArray())
    {
        if (!v.isObject())
            return fail();
        auto o = v.toObject();
        for (auto k : {"id", "title", "body", "updated", "deadline"})
            if (!o[k].isString())
                return fail();
        if (!o["notified"].isBool() || !o["deleted"].isBool())
            return fail();
        Note n{o["id"].toString(),
               o["title"].toString(),
               o["body"].toString(),
               QDateTime::fromString(o["updated"].toString(), Qt::ISODateWithMs),
               QDateTime::fromString(o["deadline"].toString(), Qt::ISODateWithMs),
               o["notified"].toBool(),
               o["deleted"].toBool()};
        if (n.id.isEmpty() || ids.contains(n.id) || n.title.size() > 200 ||
            n.body.size() > 200000 || !n.updated.isValid() ||
            (!o["deadline"].toString().isEmpty() && !n.deadline.isValid()) ||
            (n.notified && !n.deadline.isValid()))
            return fail();
        if (version >= 2)
        {
            for (const auto key : {"durationSeconds", "totalCycles", "completedCycles"})
            {
                if (!o[key].isDouble() || o[key].toDouble() != o[key].toInt(-1))
                    return fail();
            }
            n.durationSeconds = o["durationSeconds"].toInt();
            n.totalCycles = o["totalCycles"].toInt();
            n.completedCycles = o["completedCycles"].toInt();
            if (n.durationSeconds < 0 || n.durationSeconds > 604800 || n.totalCycles < 1 ||
                n.totalCycles > 100 || n.completedCycles < 0 || n.completedCycles > n.totalCycles ||
                (n.totalCycles > 1 && n.durationSeconds < 60) ||
                (n.notified && n.completedCycles != n.totalCycles) ||
                (!n.notified && n.completedCycles >= n.totalCycles))
                return fail();
        }
        else
        {
            n.completedCycles = n.notified ? 1 : 0;
        }
        if (o.contains("preview") && !o["preview"].isBool())
            return fail();
        n.preview = o["preview"].toBool(false);
        if (version >= 3)
        {
            if (!o["pinned"].isBool() || !o["tags"].isArray())
                return fail();
            n.pinned = o["pinned"].toBool();
            for (const auto &tag : o["tags"].toArray())
            {
                if (!tag.isString())
                    return fail();
                n.tags.append(tag.toString());
            }
            if (!Note::validTags(n.tags))
                return fail();
        }
        if (version == 5)
        {
            const auto value = o["pausedMs"];
            n.pausedMs = value.toInteger(-1);
            if (n.pausedMs < 0 || n.pausedMs > 604800000 ||
                (n.pausedMs && (n.deleted || n.notified || n.deadline.isValid() ||
                                (n.durationSeconds && n.pausedMs > n.durationSeconds * 1000))))
                return fail();
        }
        if (version >= 4)
        {
            if (!o["media"].isObject())
                return fail();
            const auto assets = o["media"].toObject();
            for (auto it = assets.begin(); it != assets.end(); ++it)
            {
                if (!it.value().isString() ||
                    it.value().toString().size() > NoteMedia::maxBytes * 4 / 3)
                    return fail();
                const auto bytes = QByteArray::fromBase64Encoding(
                    it.value().toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
                if (!bytes || !NoteMedia::valid(it.key(), bytes.decoded))
                    return fail();
                n.media.insert(it.key(), bytes.decoded);
            }
        }
        ids.insert(n.id);
        loaded.append(n);
    }
    if (!NoteMedia::fits(loaded))
        return fail();
    notes = loaded;
    return true;
}
} // namespace
bool Note::validTags(const QStringList &tags)
{
    if (tags.size() > 12)
        return false;
    QSet<QString> seen;
    for (const auto &tag : tags)
    {
        const auto key = tag.toCaseFolded();
        if (tag.isEmpty() || tag.size() > 24 || tag != tag.trimmed() || tag.contains(',') ||
            tag.contains(QChar(0xff0c)) || tag.contains('\n') || tag.contains('\r') ||
            tag.contains(QChar::Null) || seen.contains(key))
            return false;
        seen.insert(key);
    }
    return true;
}
bool NoteRepository::load(QList<Note> &notes, QString &error) const
{
    QFile f(m_path);
    QByteArray bytes;
    return !f.exists() || readNotes(f, notes, bytes, error);
}
bool NoteRepository::copyValidatedTo(const QString &destination, QString &error) const
{
    QFile source(m_path);
    QList<Note> checked;
    QByteArray bytes;
    if (!readNotes(source, checked, bytes, error))
        return false;
    QSaveFile target(destination);
    if (!target.open(QIODevice::WriteOnly) || target.write(bytes) != bytes.size() ||
        !target.commit())
    {
        error = target.errorString();
        return false;
    }
    return true;
}
bool NoteRepository::save(const QList<Note> &notes, QString &error, Backup backup) const
{
    QJsonArray a;
    const bool hasMedia =
        std::any_of(notes.begin(), notes.end(), [](const Note &n) { return !n.media.isEmpty(); });
    const bool paused =
        std::any_of(notes.begin(), notes.end(), [](const Note &n) { return n.pausedMs > 0; });
    for (const auto &n : notes)
    {
        QJsonObject record{{"id", n.id},
                           {"title", n.title},
                           {"body", n.body},
                           {"updated", stamp(n.updated)},
                           {"deadline", stamp(n.deadline)},
                           {"notified", n.notified},
                           {"deleted", n.deleted},
                           {"durationSeconds", n.durationSeconds},
                           {"totalCycles", n.totalCycles},
                           {"completedCycles", n.completedCycles},
                           {"preview", n.preview},
                           {"pinned", n.pinned},
                           {"tags", QJsonArray::fromStringList(n.tags)}};
        if (paused)
            record["pausedMs"] = n.pausedMs;
        if (hasMedia || paused)
        {
            QJsonObject assets;
            for (auto it = n.media.cbegin(); it != n.media.cend(); ++it)
                assets.insert(it.key(), QString::fromLatin1(it.value().toBase64()));
            record["media"] = assets;
        }
        a.append(record);
    }
    const auto bytes = QJsonDocument(QJsonObject{{"version", paused     ? 5
                                                             : hasMedia ? 4
                                                                        : 3},
                                                 {"notes", a}})
                           .toJson();
    QFile old(m_path);
    const bool hasOriginal = old.exists();
    if (backup != Backup::PreserveDamaged && (hasOriginal || backup == Backup::AfterPurge))
    {
        QByteArray previous;
        QList<Note> checked;
        if (hasOriginal && !readNotes(old, checked, previous, error))
            return false;
        // A successful purge must not reintroduce deleted notes during backup recovery.
        const auto &snapshot = backup == Backup::AfterPurge ? bytes : previous;
        QSaveFile bak(m_path + ".bak");
        if (!bak.open(QIODevice::WriteOnly) || bak.write(snapshot) != snapshot.size() ||
            !bak.commit())
        {
            error = QStringLiteral("备份失败，未覆盖原笔记。");
            return false;
        }
    }
    QSaveFile f(m_path);
    if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size() || !f.commit())
    {
        error = f.errorString();
        return false;
    }
    error.clear();
    return true;
}
