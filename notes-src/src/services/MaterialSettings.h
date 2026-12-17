#pragma once
#include <QObject>
#include <QString>

class MaterialSettings final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString mode READ mode NOTIFY modeChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
  public:
    explicit MaterialSettings(QString path = {}, QObject *parent = nullptr);
    QString mode() const { return m_mode; }
    QString error() const { return m_error; }
    Q_INVOKABLE bool setMode(const QString &mode);
  signals:
    void modeChanged();
    void errorChanged();

  private:
    void setError(const QString &message);
    static bool valid(const QString &mode);
    QString m_path, m_mode = "porcelain", m_error;
};
