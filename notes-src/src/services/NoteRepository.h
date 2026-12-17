#pragma once
#include "models/Note.h"
#include <QList>
class NoteRepository
{
  public:
    explicit NoteRepository(QString path) : m_path(std::move(path)) {}
    bool load(QList<Note> &notes, QString &error) const;
    bool save(const QList<Note> &notes, QString &error) const;

  private:
    QString m_path;
};
