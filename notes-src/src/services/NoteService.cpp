#include "NoteService.h"
#include "NoteMedia.h"
#include <QCollator>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QSettings>
#include <QUuid>
#include <algorithm>
#include <utility>
namespace
{
QVariantMap map(const Note &n)
{
    return {{"id", n.id},
            {"title", n.title},
            {"body", n.body},
            {"updated", n.updated.toLocalTime().toString("MM-dd HH:mm")},
            {"deadline", n.deadline.isValid() ? n.deadline.toMSecsSinceEpoch() : qint64(0)},
            {"notified", n.notified},
            {"pausedMs", n.pausedMs},
            {"deleted", n.deleted},
            {"timerMinutes", n.durationSeconds / 60},
            {"totalCycles", n.totalCycles},
            {"completedCycles", n.completedCycles},
            {"preview", n.preview},
            {"pinned", n.pinned},
            {"tags", n.tags}};
}
} // namespace
NoteService::NoteService(QString path, bool demo, QObject *parent)
    : QObject(parent), m_repository(std::move(path)), m_demo(demo)
{
    if (!demo)
    {
        m_readable = m_repository.load(m_notes, m_error);
        const QSettings settings(preferencesPath(), QSettings::IniFormat);
        const auto mode = settings.value("sort").toString();
        if (mode == "updated" || mode == "title")
            m_sortMode = mode;
    }
    else
        m_notes.append({"demo-1",
                        QStringLiteral("给今天留一点空间"),
                        QStringLiteral("在这里记下想法、会议记录，或者一段还没整理好的灵感。\n\n为"
                                       "这条笔记开启 25 分钟倒计时，专注完成眼前的一件事。"),
                        QDateTime::currentDateTimeUtc(),
                        {},
                        false,
                        false});
    m_save.setSingleShot(true);
    m_save.setInterval(500);
    connect(&m_save, &QTimer::timeout, this, &NoteService::flush);
    m_clock.setInterval(1000);
    connect(&m_clock, &QTimer::timeout, this,
            [this]
            {
                check(QDateTime::currentDateTimeUtc());
                emit tick();
            });
    m_clock.start();
}
QVariantList NoteService::notes() const
{
    auto ordered = m_notes;
    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    collator.setNumericMode(true);
    std::stable_sort(ordered.begin(), ordered.end(),
                     [&](const Note &a, const Note &b)
                     {
                         if (a.deleted != b.deleted)
                             return !a.deleted;
                         if (!a.deleted && a.pinned != b.pinned)
                             return a.pinned;
                         if (m_sortMode == "updated")
                             return a.updated > b.updated;
                         if (m_sortMode == "title")
                             return collator.compare(a.title, b.title) < 0;
                         return false;
                     });
    QVariantList a;
    for (const auto &n : ordered)
        a.append(map(n));
    return a;
}
Note *NoteService::find(const QString &id)
{
    for (auto &n : m_notes)
        if (n.id == id)
            return &n;
    return nullptr;
}
QVariantMap NoteService::get(const QString &id) const
{
    for (const auto &n : m_notes)
        if (n.id == id)
            return map(n);
    return {};
}
void NoteService::commit()
{
    m_dirty = true;
    m_save.start();
    emit changed();
}
QString NoteService::create()
{
    if (!m_readable)
        return {};
    Note n{QUuid::createUuid().toString(),
           QStringLiteral("新笔记"),
           {},
           QDateTime::currentDateTimeUtc(),
           {},
           false,
           false};
    m_notes.prepend(n);
    commit();
    return n.id;
}
bool NoteService::edit(const QString &id, const QString &title, const QString &body)
{
    auto *n = find(id);
    if (!m_readable || !n || n->deleted || title.size() > 200 || body.size() > 200000)
        return false;
    if (n->title == title && n->body == body)
        return true;
    if (m_mediaNote != id)
    {
        m_undoMedia.clear();
        m_mediaNote = id;
    }
    if (!n->media.isEmpty() || !m_undoMedia.isEmpty())
    {
        const auto references = NoteMedia::references(body);
        const auto previous = n->media;
        const auto previousUndo = m_undoMedia;
        for (const auto &key : n->media.keys())
            if (!references.contains(key))
                m_undoMedia.insert(key, n->media.take(key));
        for (const auto &key : references)
            if (m_undoMedia.contains(key))
                n->media.insert(key, m_undoMedia.take(key));
        if (!NoteMedia::fits(m_notes))
        {
            n->media = previous;
            m_undoMedia = previousUndo;
            return false;
        }
    }
    n->title = title;
    n->body = body;
    n->updated = QDateTime::currentDateTimeUtc();
    commit();
    return true;
}
bool NoteService::setPreview(const QString &id, bool preview)
{
    auto *note = find(id);
    if (!m_readable || !note)
        return false;
    if (note->preview == preview)
        return true;
    note->preview = preview;
    // View preferences do not change the note's modification date.
    commit();
    return true;
}
QString NoteService::preferencesPath() const
{
    return QFileInfo(m_repository.path()).dir().filePath("preferences.ini");
}
bool NoteService::setSortMode(const QString &mode)
{
    if (mode != "created" && mode != "updated" && mode != "title")
        return false;
    if (m_sortMode == mode)
        return true;
    if (!m_demo)
    {
        QSettings settings(preferencesPath(), QSettings::IniFormat);
        settings.setValue("sort", mode);
        settings.sync();
        if (settings.status() != QSettings::NoError)
            return false;
    }
    m_sortMode = mode;
    emit sortChanged();
    emit changed();
    return true;
}
bool NoteService::setPinned(const QString &id, bool pinned)
{
    const auto previous = m_notes;
    auto *note = find(id);
    if (!m_readable || !note || note->deleted)
        return false;
    if (note->pinned == pinned)
        return true;
    note->pinned = pinned;
    return saveChange(previous);
}
bool NoteService::setTags(const QString &id, const QString &text)
{
    const auto previous = m_notes;
    auto *note = find(id);
    if (!m_readable || !note || note->deleted)
        return false;
    QStringList tags;
    QSet<QString> keys;
    QString input = text;
    input.replace(QChar(0xff0c), ',');
    for (const auto &part : input.split(','))
    {
        const auto tag = part.trimmed();
        if (tag.isEmpty() || keys.contains(tag.toCaseFolded()))
            continue;
        tags.append(tag);
        keys.insert(tag.toCaseFolded());
    }
    if (!Note::validTags(tags))
        return false;
    if (note->tags == tags)
        return true;
    note->tags = tags;
    return saveChange(previous);
}
QUrl NoteService::backupFolder() const
{
    return QUrl::fromLocalFile(QFileInfo(m_repository.path()).dir().absoluteFilePath("history"));
}
bool NoteService::exportBackup(const QUrl &url)
{
    if (m_demo || !m_readable || !url.isLocalFile() || url.toLocalFile().isEmpty())
        return false;
    const QFileInfo destination(url.toLocalFile());
    if (destination.exists() || destination.isSymLink() || !destination.dir().exists() ||
        destination.suffix().compare("json", Qt::CaseInsensitive) != 0)
        return false;
    if (!flush())
        return false;
    QString error;
    if (!QFile::exists(m_repository.path()))
        return NoteRepository(destination.absoluteFilePath()).save(m_notes, error);
    return m_repository.copyValidatedTo(destination.absoluteFilePath(), error);
}
int NoteService::prepareRestore(const QUrl &url)
{
    cancelRestore();
    if (m_demo || !url.isLocalFile())
        return -1;
    const QFileInfo source(url.toLocalFile());
    if (!source.isFile() ||
        source.canonicalFilePath() == QFileInfo(m_repository.path()).canonicalFilePath())
        return -1;
    QString error;
    if (!NoteRepository(source.absoluteFilePath()).load(m_restoreNotes, error) || !source.exists())
        return -1;
    m_restoreReady = true;
    return m_restoreNotes.size();
}
void NoteService::cancelRestore()
{
    m_restoreReady = false;
    m_restoreNotes.clear();
}
bool NoteService::confirmRestore()
{
    if (!m_restoreReady)
        return false;
    // Keep the validated snapshot in memory. Flushing a draft can rotate the selected .bak.
    m_restoreReady = false;
    const auto incoming = std::exchange(m_restoreNotes, {});
    m_undoMedia.clear();
    if (m_readable && !flush())
        return false;
    const auto folder = backupFolder().toLocalFile();
    const auto checkpoint =
        QDir(folder).filePath(QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz") + "-" +
                              QUuid::createUuid().toString(QUuid::Id128) + ".json");
    if (!QDir().mkpath(folder))
        return false;
    if (!m_readable)
    {
        // Keep the damaged bytes for recovery and leave the last valid .bak untouched.
        if (!QFile::copy(m_repository.path(), checkpoint + ".damaged") ||
            !m_repository.save(incoming, m_error, NoteRepository::Backup::PreserveDamaged))
            return false;
        m_readable = true;
        m_notes = incoming;
        emit changed();
        check(QDateTime::currentDateTimeUtc());
        return true;
    }
    if (!exportBackup(QUrl::fromLocalFile(checkpoint)))
        return false;
    const auto previous = m_notes;
    m_notes = incoming;
    if (!saveChange(previous))
        return false;
    check(QDateTime::currentDateTimeUtc());
    return true;
}
bool NoteService::remove(const QString &id)
{
    return applyBatch({id}, "remove");
}
bool NoteService::restore(const QString &id)
{
    return applyBatch({id}, "restore");
}
bool NoteService::purge(const QString &id)
{
    return applyBatch({id}, "purge");
}
bool NoteService::applyBatch(const QStringList &ids, const QString &operation)
{
    if (!m_readable || ids.isEmpty() ||
        (operation != "remove" && operation != "restore" && operation != "purge"))
        return false;
    const QSet<QString> selected(ids.begin(), ids.end());
    if (selected.size() != ids.size())
        return false;
    for (const auto &id : selected)
    {
        const auto *note = find(id);
        if (!note || (operation == "remove" ? note->deleted : !note->deleted))
            return false;
    }
    if (!flush())
        return false;
    const auto previous = m_notes;
    if (operation == "purge")
    {
        if (selected.contains(m_mediaNote))
            m_undoMedia.clear();
        m_notes.removeIf([&selected](const Note &note) { return selected.contains(note.id); });
    }
    else
    {
        for (auto &note : m_notes)
        {
            if (!selected.contains(note.id))
                continue;
            note.deleted = operation == "remove";
            if (note.deleted)
            {
                note.deadline = {};
                note.pausedMs = 0;
                note.notified = false;
                note.completedCycles = 0;
            }
        }
    }
    return saveChange(previous, operation == "purge" ? NoteRepository::Backup::AfterPurge
                                                     : NoteRepository::Backup::Previous);
}
bool NoteService::saveChange(const QList<Note> &previous, NoteRepository::Backup backup)
{
    // Publish a single change only after the operation has succeeded or been rolled back.
    const bool saved = m_demo || m_repository.save(m_notes, m_error, backup);
    if (!saved)
        m_notes = previous;
    else
    {
        m_save.stop();
        m_dirty = false;
        m_error.clear();
    }
    emit changed();
    return saved;
}
bool NoteService::start(const QString &id, int minutes, int cycles)
{
    const auto previous = m_notes;
    auto *n = find(id);
    if (!m_readable || !n || n->deleted || minutes < 1 || minutes > 10080 || cycles < 1 ||
        cycles > 100)
        return false;
    n->durationSeconds = minutes * 60;
    n->totalCycles = cycles;
    n->completedCycles = 0;
    n->deadline = QDateTime::currentDateTimeUtc().addSecs(n->durationSeconds);
    n->pausedMs = 0;
    n->notified = false;
    return saveChange(previous);
}
bool NoteService::pause(const QString &id)
{
    const auto time = QDateTime::currentDateTimeUtc();
    check(time);
    const auto previous = m_notes;
    auto *n = find(id);
    if (!m_readable || !n || n->deleted || n->notified || !n->deadline.isValid())
        return false;
    n->pausedMs = time.msecsTo(n->deadline);
    if (n->durationSeconds > 0)
        n->pausedMs = qMin<qint64>(n->pausedMs, n->durationSeconds * 1000);
    n->deadline = {};
    return saveChange(previous);
}
bool NoteService::resume(const QString &id)
{
    const auto previous = m_notes;
    auto *n = find(id);
    if (!m_readable || !n || n->deleted || !n->pausedMs)
        return false;
    n->deadline = QDateTime::currentDateTimeUtc().addMSecs(n->pausedMs);
    n->pausedMs = 0;
    return saveChange(previous);
}
bool NoteService::stop(const QString &id)
{
    const auto previous = m_notes;
    auto *n = find(id);
    if (!m_readable || !n || n->deleted)
        return false;
    n->deadline = {};
    n->pausedMs = 0;
    n->notified = false;
    n->completedCycles = 0;
    return saveChange(previous);
}
bool NoteService::flush()
{
    m_save.stop();
    if (!m_readable)
        return false;
    if (!m_dirty)
        return true;
    if (m_demo || m_repository.save(m_notes, m_error))
    {
        m_dirty = false;
        m_error.clear();
        emit changed();
        return true;
    }
    emit changed();
    return false;
}
void NoteService::check(const QDateTime &time)
{
    QStringList titles, noteIds;
    for (auto &n : m_notes)
        if (!n.deleted && n.deadline.isValid() && !n.notified && n.deadline <= time)
        {
            const int remaining = n.totalCycles - n.completedCycles;
            const qint64 elapsed =
                n.durationSeconds > 0 ? 1 + n.deadline.secsTo(time) / n.durationSeconds : 1;
            const int finished = int(qMin<qint64>(remaining, elapsed));
            n.completedCycles += finished;
            n.notified = n.completedCycles >= n.totalCycles;
            if (!n.notified)
                n.deadline = n.deadline.addSecs(qint64(finished) * n.durationSeconds);
            const auto title = n.title.isEmpty() ? QStringLiteral("未命名笔记") : n.title;
            noteIds.append(n.id);
            titles.append(title + QStringLiteral("：已完成 %1/%2 次%3")
                                      .arg(n.completedCycles)
                                      .arg(n.totalCycles)
                                      .arg(n.notified ? QStringLiteral("，计时结束")
                                                      : QStringLiteral("，继续下一次")));
        }
    if (titles.isEmpty())
        return;
    commit();
    flush();
    emit due(titles.join("、"), noteIds);
}
