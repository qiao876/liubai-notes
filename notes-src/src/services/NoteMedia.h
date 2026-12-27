#pragma once
#include "models/Note.h"
#include <QUrl>
namespace NoteMedia
{
constexpr int maxBytes = 24 * 1024 * 1024;
constexpr int maxTotal = 64 * 1024 * 1024;
QString keyFor(const QByteArray &data, const QString &suffix);
bool valid(const QString &key, const QByteArray &data);
QString read(const QString &path, Note &note);
bool write(const QString &path, const Note &note);
QStringList references(const QString &text);
bool fits(const QList<Note> &notes);
} // namespace NoteMedia
