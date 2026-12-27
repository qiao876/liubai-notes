#include "DesktopActions.h"
#include <QCoreApplication>
#include <QDesktopServices>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkProxyFactory>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSettings>
#include <QVersionNumber>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace
{
constexpr int showKey = 0x1461;
constexpr int createKey = 0x1462;
const QString releaseBase = "https://github.com/qiao876/liubai-notes/releases/tag/v";
} // namespace
DesktopActions::DesktopActions(QString settingsPath) : m_path(std::move(settingsPath))
{
    QCoreApplication::instance()->installNativeEventFilter(this);
    QNetworkProxyFactory::setUseSystemConfiguration(true);
    if (!m_path.isEmpty() &&
        QSettings(m_path, QSettings::IniFormat).value("hotkeys", true).toBool())
        m_shortcuts = registerKeys();
}
DesktopActions::~DesktopActions()
{
    if (m_shortcuts)
        unregisterKeys();
    QCoreApplication::instance()->removeNativeEventFilter(this);
}
bool DesktopActions::registerKeys()
{
#ifdef Q_OS_WIN
    constexpr UINT flags = MOD_CONTROL | MOD_ALT | MOD_NOREPEAT;
    if (!RegisterHotKey(nullptr, showKey, flags, 'L'))
        return false;
    if (RegisterHotKey(nullptr, createKey, flags, 'N'))
        return true;
    UnregisterHotKey(nullptr, showKey);
#endif
    return false;
}
void DesktopActions::unregisterKeys()
{
#ifdef Q_OS_WIN
    UnregisterHotKey(nullptr, showKey);
    UnregisterHotKey(nullptr, createKey);
#endif
}
bool DesktopActions::setShortcuts(bool enable)
{
    if (enable == m_shortcuts)
        return true;
    if (enable && !registerKeys())
        return false;
    if (!m_path.isEmpty())
    {
        QSettings settings(m_path, QSettings::IniFormat);
        settings.setValue("hotkeys", enable);
        settings.sync();
        if (settings.status() != QSettings::NoError)
        {
            if (enable)
                unregisterKeys();
            return false;
        }
    }
    if (!enable)
        unregisterKeys();
    m_shortcuts = enable;
    emit shortcutsChanged();
    return true;
}
bool DesktopActions::nativeEventFilter(const QByteArray &type, void *message, qintptr *)
{
#ifdef Q_OS_WIN
    if (m_shortcuts && type == "windows_dispatcher_MSG")
    {
        const auto msg = static_cast<MSG *>(message);
        if (msg->message == WM_HOTKEY && (msg->wParam == showKey || msg->wParam == createKey))
        {
            emit showRequested();
            if (msg->wParam == createKey)
                emit newNoteRequested();
            return true;
        }
    }
#endif
    return false;
}
QString DesktopActions::latestVersion(const QByteArray &data)
{
    const auto object = QJsonDocument::fromJson(data).object();
    const auto tag = object["tag_name"].toString();
    static const QRegularExpression pattern(R"(^v(\d{1,6}\.\d{1,6}\.\d{1,6})$)");
    if (object["draft"].toBool(true) || object["prerelease"].toBool(true))
        return {};
    return pattern.match(tag).captured(1);
}
void DesktopActions::checkUpdates()
{
    if (m_checking)
        return;
    m_checking = true;
    m_release.clear();
    emit checkingChanged();
    queryRelease(false);
}
void DesktopActions::queryRelease(bool fallback)
{
    QNetworkRequest request(
        QUrl(fallback ? "https://github.com/qiao876/liubai-notes/releases/latest"
                      : "https://api.github.com/repos/qiao876/liubai-notes/releases/latest"));
    request.setRawHeader("User-Agent", "Liubai-Notes");
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setTransferTimeout(15000);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    auto *reply = fallback ? m_network.head(request) : m_network.get(request);
    connect(
        reply, &QNetworkReply::finished, this,
        [this, reply, fallback]
        {
            reply->deleteLater();
            const auto status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (!fallback && (status == 403 || status == 429))
            {
                queryRelease(true);
                return;
            }
            m_checking = false;
            emit checkingChanged();
            const auto current = QCoreApplication::applicationVersion();
            QString latest;
            if (fallback)
            {
                const auto target =
                    reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
                static const QRegularExpression release(
                    R"(^https://github\.com/qiao876/liubai-notes/releases/tag/v(\d{1,6}\.\d{1,6}\.\d{1,6})$)");
                if (status == 302 || status == 301 || status == 307 || status == 308)
                    latest = release.match(target.toString()).captured(1);
            }
            else if (reply->error() == QNetworkReply::NoError)
                latest = latestVersion(reply->readAll());
            if (latest.isEmpty())
            {
                emit updateResult(QStringLiteral("未能检查更新，请检查网络后重试。"), false);
                return;
            }
            const bool newer =
                QVersionNumber::fromString(latest) > QVersionNumber::fromString(current);
            if (newer)
                m_release = QUrl(releaseBase + latest);
            emit updateResult(
                newer ? QStringLiteral("当前版本 %1，发现新版本 %2。").arg(current, latest)
                      : QStringLiteral("当前版本 %1，GitHub 最新版 %2。").arg(current, latest),
                newer);
        });
}
void DesktopActions::openRelease()
{
    if (!m_release.isEmpty())
        QDesktopServices::openUrl(m_release);
}
