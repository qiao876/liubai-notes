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
namespace
{
const QString selectionMime = "application/x-liubai-markdown";
QString mediaLink(const QString &key)
{
    const bool video = key.endsWith(".mp4") || key.endsWith(".wmv");
    return (video ? QStringLiteral("[视频]") : QStringLiteral("![图片]")) + "(media/" + key + ")";
}
} // namespace
bool NoteService::copyMedia(const QString &id, const QString &key)
{
    const auto note = find(id);
    return note && note->media.contains(key) && copyAssets(*note, {key}, mediaLink(key));
}
bool NoteService::copySelection(const QString &id, const QString &text)
{
    const auto note = find(id);
    const auto keys = NoteMedia::references(text);
    return note && !keys.isEmpty() && copyAssets(*note, keys, text);
}
bool NoteService::copyAssets(const Note &note, const QStringList &keys, const QString &text)
{
    QList<QUrl> files;
    for (const auto &key : keys)
    {
        const auto url = mediaUrl(note.id, key);
        if (url.isEmpty())
            return false;
        files.append(url);
    }
    auto *mime = new QMimeData;
    mime->setUrls(files);
    mime->setData(selectionMime, text.toUtf8());
    if (keys.size() == 1 && text.trimmed() == mediaLink(keys.first()))
    {
        const auto key = keys.first();
        const auto bytes = note.media.value(key);
        if (key.endsWith(".gif"))
            mime->setData("image/gif", bytes);
        else if (key.endsWith(".mp4"))
            mime->setData("video/mp4", bytes);
        else if (key.endsWith(".wmv"))
            mime->setData("video/x-ms-wmv", bytes);
        else
            mime->setImageData(QImage::fromData(bytes));
    }
    else
        mime->setText(text);
    QGuiApplication::clipboard()->setMimeData(mime);
    return true;
}
QVariantMap NoteService::pasteClipboard(const QString &id, int start, int end)
{
    const auto mime = QGuiApplication::clipboard()->mimeData();
    const auto note = find(id);
    if (!mime || !note || !m_readable || note->deleted || start < 0 || end < start ||
        end > note->body.size())
        return {};
    const auto fail = QVariantMap{{"error", true}};
    QMap<QString, QByteArray> assets;
    QString text;
    const auto urls = mime->urls();
    if (!urls.isEmpty() && urls.first().isLocalFile())
    {
        qint64 total = 0;
        for (const auto &url : urls)
        {
            if (!url.isLocalFile())
                return fail;
            const auto path = url.toLocalFile();
            const auto bytes = readFile(path, NoteMedia::maxBytes);
            const auto key = NoteMedia::keyFor(bytes, QFileInfo(path).suffix());
            if (!NoteMedia::valid(key, bytes) || (total += bytes.size()) > NoteMedia::maxTotal)
                return fail;
            assets.insert(key, bytes);
            text += mediaLink(key) + "\n";
        }
        if (mime->hasFormat(selectionMime))
        {
            const auto source = QString::fromUtf8(mime->data(selectionMime));
            auto references = NoteMedia::references(source);
            references.sort();
            if (references != assets.keys())
                return fail;
            text = source;
        }
    }
    else
    {
        QByteArray bytes;
        QString extension;
        if (mime->hasFormat("image/gif"))
        {
            bytes = mime->data("image/gif");
            extension = "gif";
        }
        else if (mime->hasFormat("video/mp4") || mime->hasFormat("video/x-ms-wmv"))
        {
            const bool mp4 = mime->hasFormat("video/mp4");
            bytes = mime->data(mp4 ? "video/mp4" : "video/x-ms-wmv");
            extension = mp4 ? "mp4" : "wmv";
        }
        else if (mime->hasFormat("image/png") || mime->hasFormat("image/jpeg"))
        {
            const bool png = mime->hasFormat("image/png");
            bytes = mime->data(png ? "image/png" : "image/jpeg");
            extension = png ? "png" : "jpeg";
        }
        else if (mime->hasImage())
        {
            const auto image = QGuiApplication::clipboard()->image();
            QBuffer buffer;
            if (image.isNull() || qint64(image.width()) * image.height() > 16000000 ||
                !buffer.open(QIODevice::WriteOnly) || !image.save(&buffer, "PNG"))
                return fail;
            bytes = buffer.data();
            extension = "png";
        }
        else if (mime->hasText())
            return {{"text", mime->text()}};
        else
            return {};
        const auto key = NoteMedia::keyFor(bytes, extension);
        if (!NoteMedia::valid(key, bytes))
            return fail;
        assets.insert(key, bytes);
        text = mediaLink(key) + "\n";
    }
    if (start > 0 && note->body[start - 1] != '\n' && !text.startsWith('\n'))
        text.prepend('\n');
    if (!text.endsWith('\n'))
        text.append('\n');
    if (note->body.size() - (end - start) + text.size() > 200000)
        return fail;
    const auto previous = m_notes;
    auto *target = find(id);
    target->body.replace(start, end - start, text);
    target->media.insert(assets);
    const auto keys = NoteMedia::references(target->body);
    for (const auto &key : target->media.keys())
        if (!keys.contains(key))
            target->media.remove(key);
    if (!NoteMedia::fits(m_notes))
    {
        m_notes = previous;
        return fail;
    }
    target->updated = QDateTime::currentDateTimeUtc();
    return saveChange(previous) ? QVariantMap{{"text", text}, {"media", true}} : fail;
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
    const auto markup = mediaLink(key) + "\n";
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
