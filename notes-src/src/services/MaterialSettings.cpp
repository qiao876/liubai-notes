#include "MaterialSettings.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

MaterialSettings::MaterialSettings(QString path, QObject *parent)
    : QObject(parent), m_path(std::move(path))
{
    if (m_path.isEmpty() || !QFile::exists(m_path))
        return;
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly))
    {
        m_error = QStringLiteral("无法读取材质设置，本次使用白瓷。");
        return;
    }
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(file.readAll(), &error);
    const auto object = document.object();
    if (error.error != QJsonParseError::NoError || !document.isObject() ||
        object["version"].toInt() != 1 || !valid(object["material"].toString()))
    {
        m_error = QStringLiteral("材质设置无法读取，本次使用白瓷。重新选择材质可保存设置。");
        return;
    }
    m_mode = object["material"].toString();
    const auto theme = object["theme"].toString();
    if (theme == "light" || theme == "dark")
        m_theme = theme;
}
bool MaterialSettings::valid(const QString &mode)
{
    return mode == "porcelain" || mode == "frost" || mode == "liquid" || mode == "fluorescent";
}
void MaterialSettings::setError(const QString &message)
{
    if (m_error == message)
        return;
    m_error = message;
    emit errorChanged();
}
bool MaterialSettings::setMode(const QString &mode)
{
    if (!valid(mode))
        return false;
    return save(mode, m_theme);
}
bool MaterialSettings::setTheme(const QString &theme)
{
    if (theme != "system" && theme != "light" && theme != "dark")
        return false;
    return save(m_mode, theme);
}
bool MaterialSettings::save(const QString &mode, const QString &theme)
{
    if (mode == m_mode && theme == m_theme && m_error.isEmpty())
        return true;
    if (!m_path.isEmpty())
    {
        const auto bytes =
            QJsonDocument(QJsonObject{{"version", 1}, {"material", mode}, {"theme", theme}})
                .toJson();
        QSaveFile file(m_path);
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        {
            setError(QStringLiteral("无法保存材质设置，请检查安装目录 data 文件夹的写入权限。"));
            return false;
        }
    }
    setError({});
    if (m_mode != mode)
    {
        m_mode = mode;
        emit modeChanged();
    }
    if (m_theme != theme)
    {
        m_theme = theme;
        emit themeChanged();
    }
    return true;
}
