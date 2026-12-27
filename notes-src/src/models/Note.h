#pragma once
#include <QDateTime>
#include <QMap>
#include <QString>
#include <QStringList>
struct Note
{
    QString id, title, body;
    QDateTime updated, deadline;
    bool notified = false, deleted = false;
    int durationSeconds = 0, totalCycles = 1, completedCycles = 0;
    bool preview = false;
    bool pinned = false;
    QStringList tags;
    QMap<QString, QByteArray> media;
    qint64 pausedMs = 0;
    static bool validTags(const QStringList &tags);
};
