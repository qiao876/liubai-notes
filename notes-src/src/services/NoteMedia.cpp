#include "NoteMedia.h"
#include "NoteService.h"
#include <QBuffer>
#include <QClipboard>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImageReader>
#include <QMimeData>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStringDecoder>
#include <QUuid>

namespace
{
const QRegularExpression
    reference(R"(\]\(media/([a-f0-9]{64}\.(?:png|jpg|jpeg|gif|bmp|mp4|wmv))\))");
bool writeNew(const QString &path, const QByteArray &bytes)
{
    if (QFileInfo::exists(path) || QFileInfo(path).isSymLink())
        return false;
    QSaveFile out(path);
    return out.open(QIODevice::WriteOnly) && out.write(bytes) == bytes.size() && out.commit();
}
QByteArray readFile(const QString &path, int limit)
{
    QFile file(path);
    if (!QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly) || file.size() > limit)
        return {};
    const auto data = file.read(limit + 1);
    return data.size() <= limit && file.error() == QFileDevice::NoError ? data : QByteArray{};
}
} // namespace
QString NoteMedia::keyFor(const QByteArray &data, const QString &suffix)
{
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex()) +
           "." + suffix.toLower();
}
bool NoteMedia::valid(const QString &key, const QByteArray &data)
{
    if (data.isEmpty() || data.size() > maxBytes)
        return false;
    const auto ext = key.section('.', -1);
    if (key != keyFor(data, ext))
        return false;
    if (ext == "mp4")
        return data.mid(4, 4) == "ftyp";
    if (ext == "wmv")
        return data.startsWith(QByteArray::fromHex("3026b2758e66cf11a6d900aa0062ce6c"));
    if (ext != "png" && ext != "jpg" && ext != "jpeg" && ext != "gif" && ext != "bmp")
        return false;
    QBuffer buffer;
    buffer.setData(data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    const auto size = reader.size();
    const auto type = reader.format();
    if (type != ext.toLatin1() && !(ext == "jpg" && type == "jpeg"))
        return false;
    return size.isValid() && !size.isEmpty() && qint64(size.width()) * size.height() <= 16000000 &&
           !reader.read().isNull();
}
QStringList NoteMedia::references(const QString &text)
{
    QStringList keys;
    auto match = reference.globalMatch(text);
    while (match.hasNext())
        keys.append(match.next().captured(1));
    keys.removeDuplicates();
    return keys;
}
bool NoteMedia::fits(const QList<Note> &notes)
{
    qint64 size = 0;
    for (const auto &note : notes)
        for (const auto &bytes : note.media)
            if ((size += bytes.size()) > maxTotal)
                return false;
    return true;
}
QString NoteMedia::read(const QString &path, Note &note)
{
    const QFileInfo file(path);
    const auto extension = file.suffix().toLower();
    if (extension != "md" && extension != "txt")
        return {};
    const auto bytes = readFile(path, 800003);
    if (bytes.isEmpty() && (!file.isFile() || file.size() != 0))
        return {};
    QStringDecoder decoder(QStringDecoder::Utf8);
    note.body = decoder(bytes);
    if (decoder.hasError() || note.body.contains(QChar::Null))
        return {};
    note.body.replace("\r\n", "\n").replace('\r', '\n');
    if (note.body.size() > 200000)
        return {};
    if (extension == "md")
    {
        const auto dir = file.dir().filePath("media");
        qint64 total = 0;
        for (const auto &key : references(note.body))
        {
            const QFileInfo asset(QDir(dir).filePath(key));
            if (QFileInfo(dir).isSymLink() || asset.isSymLink())
                return {};
            const auto content = readFile(asset.filePath(), maxBytes);
            if (!valid(key, content) || (total += content.size()) > maxTotal)
                return {};
            note.media.insert(key, content);
        }
    }
    return file.completeBaseName().left(200);
}
bool NoteMedia::write(const QString &path, const Note &note)
{
    const QFileInfo file(path);
    const auto extension = file.suffix().toLower();
    if ((extension != "md" && extension != "txt") || file.exists() || !file.dir().exists())
        return false;
    if (extension == "md" && !note.media.isEmpty())
    {
        const auto dir = file.dir().filePath("media");
        if (QFileInfo(dir).isSymLink() || !QDir().mkpath(dir))
            return false;
        for (auto it = note.media.cbegin(); it != note.media.cend(); ++it)
        {
            const auto asset = QDir(dir).filePath(it.key());
            if (QFileInfo(asset).isSymLink())
                return false;
            if (QFileInfo::exists(asset) ? readFile(asset, maxBytes) != it.value()
                                         : !writeNew(asset, it.value()))
                return false;
        }
    }
    return writeNew(path, note.body.toUtf8());
}
QString NoteService::importText(const QUrl &url)
{
    if (!m_readable || !url.isLocalFile())
        return {};
    Note note;
    note.title = NoteMedia::read(url.toLocalFile(), note);
    if (note.title.isEmpty())
        return {};
    note.id = QUuid::createUuid().toString();
    note.updated = QDateTime::currentDateTimeUtc();
    const auto previous = m_notes;
    m_notes.prepend(note);
    if (!NoteMedia::fits(m_notes))
    {
        m_notes = previous;
        return {};
    }
    return saveChange(previous) ? note.id : QString{};
}
bool NoteService::exportText(const QString &id, const QUrl &url)
{
    if (!url.isLocalFile() || !flush())
        return false;
    const auto note = find(id);
    return note && NoteMedia::write(url.toLocalFile(), *note);
}
QString NoteService::insertMedia(const QString &id, const QUrl &url, int position)
{
    if (!url.isLocalFile())
        return {};
    const auto path = url.toLocalFile();
    return attach(id, position, QFileInfo(path).suffix().toLower(),
                  readFile(path, NoteMedia::maxBytes));
}
bool NoteService::clipboardHasImage() const
{
    const auto mime = QGuiApplication::clipboard()->mimeData();
    return mime && mime->hasImage() && !mime->hasText();
}
QString NoteService::pasteImage(const QString &id, int position)
{
    const auto image = QGuiApplication::clipboard()->image();
    if (image.isNull() || qint64(image.width()) * image.height() > 16000000)
        return {};
    QBuffer buffer;
    if (!buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG"))
        return {};
    return attach(id, position, "png", buffer.data());
}
QString NoteService::attach(const QString &id, int position, const QString &extension,
                            const QByteArray &data)
{
    const auto previous = m_notes;
    auto *note = find(id);
    if (!m_readable || !note || note->deleted || position < 0 || position > note->body.size())
        return {};
    const auto key = NoteMedia::keyFor(data, extension);
    if (!NoteMedia::valid(key, data))
        return {};
    const bool video = extension == "mp4" || extension == "wmv";
    const auto markup =
        (video ? QStringLiteral("[视频]") : QStringLiteral("![图片]")) + "(media/" + key + ")\n";
    const auto insertion =
        position > 0 && note->body[position - 1] != '\n' ? "\n" + markup : markup;
    if (note->body.size() + insertion.size() > 200000)
        return {};
    note->media.insert(key, data);
    if (!NoteMedia::fits(m_notes))
    {
        m_notes = previous;
        return {};
    }
    note->body.insert(position, insertion);
    note->updated = QDateTime::currentDateTimeUtc();
    return saveChange(previous) ? insertion : QString{};
}
QUrl NoteService::mediaUrl(const QString &id, const QString &key)
{
    const auto note = find(id);
    if (!note || !note->media.contains(key) || !m_mediaCache.isValid())
        return {};
    const auto path = m_mediaCache.filePath(key);
    if (!QFileInfo::exists(path) && !writeNew(path, note->media.value(key)))
        return {};
    return QUrl::fromLocalFile(path);
}
