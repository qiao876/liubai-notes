#pragma once
#include <QLocalServer>

class SingleInstance final : public QObject
{
    Q_OBJECT
  public:
    explicit SingleInstance(const QString &directory, QObject *parent = nullptr);
    bool listen();
    bool notifyExisting(bool quickAdd);
    bool notifyExit();
  signals:
    void showRequested();
    void quickAddRequested();
    void exitRequested();

  private:
    QString m_name;
    QLocalServer m_server;
    bool send(const QByteArray &command);
};
