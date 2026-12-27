#pragma once
#include "NoteRepository.h"
#include <QObject>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
class NoteService final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList notes READ notes NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(bool writable READ writable NOTIFY changed)
    Q_PROPERTY(qint64 now READ now NOTIFY tick)
    Q_PROPERTY(QString sortMode READ sortMode NOTIFY sortChanged)
    Q_PROPERTY(QUrl rollingBackup READ rollingBackup CONSTANT)
  public:
    explicit NoteService(QString path, bool demo = false, QObject *parent = nullptr);
    QVariantList notes() const;
    QString error() const { return m_error; }
    bool dirty() const { return m_dirty; }
    bool writable() const { return m_readable; }
    qint64 now() const { return QDateTime::currentMSecsSinceEpoch(); }
    Q_INVOKABLE QString create();
    Q_INVOKABLE QVariantMap get(const QString &id) const;
    Q_INVOKABLE bool edit(const QString &id, const QString &title, const QString &body);
    Q_INVOKABLE bool setPreview(const QString &id, bool preview);
    QString sortMode() const { return m_sortMode; }
    Q_INVOKABLE bool setSortMode(const QString &mode);
    Q_INVOKABLE bool setPinned(const QString &id, bool pinned);
    Q_INVOKABLE bool setTags(const QString &id, const QString &text);
    Q_INVOKABLE QString importText(const QUrl &url);
    Q_INVOKABLE bool exportText(const QString &id, const QUrl &url);
    Q_INVOKABLE QString insertMedia(const QString &id, const QUrl &url, int position);
    Q_INVOKABLE bool copyMedia(const QString &id, const QString &key);
    Q_INVOKABLE bool copySelection(const QString &id, const QString &text);
    Q_INVOKABLE QVariantMap pasteClipboard(const QString &id, int start, int end);
    Q_INVOKABLE QUrl mediaUrl(const QString &id, const QString &key);
    QUrl backupFolder() const;
    QUrl rollingBackup() const { return QUrl::fromLocalFile(m_repository.path() + ".bak"); }
    Q_INVOKABLE bool exportBackup(const QUrl &url);
    Q_INVOKABLE int prepareRestore(const QUrl &url);
    Q_INVOKABLE bool confirmRestore();
    Q_INVOKABLE void cancelRestore();
    Q_INVOKABLE bool remove(const QString &id);
    Q_INVOKABLE bool restore(const QString &id);
    Q_INVOKABLE bool purge(const QString &id);
    Q_INVOKABLE bool applyBatch(const QStringList &ids, const QString &operation);
    Q_INVOKABLE bool start(const QString &id, int minutes, int cycles = 1);
    Q_INVOKABLE bool stop(const QString &id);
    Q_INVOKABLE bool pause(const QString &id);
    Q_INVOKABLE bool resume(const QString &id);
    Q_INVOKABLE bool flush();
    Q_INVOKABLE bool flushForExit() { return !m_dirty || flush(); }
    void check(const QDateTime &time);
  signals:
    void changed();
    void sortChanged();
    void tick();
    void due(QString title, QStringList noteIds);

  private:
    Note *find(const QString &id);
    bool saveChange(const QList<Note> &previous,
                    NoteRepository::Backup backup = NoteRepository::Backup::Previous);
    void commit();
    NoteRepository m_repository;
    QList<Note> m_notes;
    QTemporaryDir m_mediaCache;
    bool copyAssets(const Note &note, const QStringList &keys, const QString &text);
    QString m_mediaNote;
    QMap<QString, QByteArray> m_undoMedia;
    QString attach(const QString &id, int position, const QString &extension,
                   const QByteArray &data);
    QList<Note> m_restoreNotes;
    bool m_restoreReady = false;
    QString m_sortMode = "created";
    QString preferencesPath() const;
    QTimer m_save, m_clock;
    bool m_demo, m_readable = true, m_dirty = false;
    QString m_error;
};
