#pragma once
#include <QObject>
#include <QString>

class MaterialSettings final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString mode READ mode NOTIFY modeChanged)
    Q_PROPERTY(QString theme READ theme NOTIFY themeChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
  public:
    explicit MaterialSettings(QString path = {}, QObject *parent = nullptr);
    QString mode() const { return m_mode; }
    QString theme() const { return m_theme; }
    Q_INVOKABLE bool setTheme(const QString &theme);
    QString error() const { return m_error; }
    Q_INVOKABLE bool setMode(const QString &mode);
  signals:
    void modeChanged();
    void themeChanged();
    void errorChanged();

  private:
    void setError(const QString &message);
    static bool valid(const QString &mode);
    QString m_path, m_mode = "porcelain", m_error;
    QString m_theme = "system";
    bool save(const QString &mode, const QString &theme);
};
