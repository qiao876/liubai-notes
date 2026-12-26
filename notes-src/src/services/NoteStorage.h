#pragma once
#include <QString>
namespace NoteStorage
{
bool prepare(const QString &directory, const QString &legacyDirectory, QString &error,
             bool *recovered = nullptr);
}
