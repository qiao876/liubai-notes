#pragma once
#include "models/Note.h"
#include <QList>
class NoteRepository
{
  public:
    explicit NoteRepository(QString path) : m_path(std::move(path)) {}
    QString path() const { return m_path; }
    bool load(QList<Note> &notes, QString &error) const;
    bool copyValidatedTo(const QString &destination, QString &error) const;
    enum class Backup
    {
        Previous,
        AfterPurge,
        PreserveDamaged
    };
    bool save(const QList<Note> &notes, QString &error, Backup backup = Backup::Previous) const;

  private:
    QString m_path;
};
