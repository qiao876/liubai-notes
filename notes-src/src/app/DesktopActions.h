#pragma once
#include <QAbstractNativeEventFilter>
#include <QNetworkAccessManager>
#include <QUrl>

class DesktopActions final : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT
    Q_PROPERTY(bool shortcuts READ shortcuts NOTIFY shortcutsChanged)
    Q_PROPERTY(bool checking READ checking NOTIFY checkingChanged)
  public:
    explicit DesktopActions(QString settingsPath);
    ~DesktopActions() override;
    bool shortcuts() const { return m_shortcuts; }
    bool checking() const { return m_checking; }
    Q_INVOKABLE bool setShortcuts(bool enable);
    Q_INVOKABLE void checkUpdates();
    Q_INVOKABLE void openRelease();
    static QString latestVersion(const QByteArray &data);
    bool nativeEventFilter(const QByteArray &type, void *message, qintptr *result) override;

  signals:
    void shortcutsChanged();
    void checkingChanged();
    void showRequested();
    void newNoteRequested();
    void updateResult(QString message, bool available);

  private:
    bool registerKeys();
    void queryRelease(bool fallback);
    void unregisterKeys();
    QString m_path;
    bool m_shortcuts = false;
    bool m_checking = false;
    QNetworkAccessManager m_network;
    QUrl m_release;
};
