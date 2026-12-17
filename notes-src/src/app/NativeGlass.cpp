#include "NativeGlass.h"
#include <QCoreApplication>
#include <QEvent>
#include <QPlatformSurfaceEvent>
#include <QTimer>
#include <QVariant>
#ifdef Q_OS_WIN
#include <dwmapi.h>
#include <windows.h>
namespace
{
bool accent(HWND hwnd, int state)
{
    struct Accent
    {
        int state;
        int flags;
        DWORD tint;
        int animation;
    };
    struct Composition
    {
        int attribute;
        void *data;
        SIZE_T size;
    };
    using Set = BOOL(WINAPI *)(HWND, Composition *);
    static auto set = reinterpret_cast<Set>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowCompositionAttribute"));
    if (!set)
        return false;
    Accent policy{state, 0, 0x26f5f5f5, 0};
    Composition data{19, &policy, sizeof(policy)};
    return set(hwnd, &data);
}
} // namespace
#endif
NativeGlass::NativeGlass(QWindow *window, bool backdrop)
    : QObject(window), m_window(window), m_backdrop(backdrop)
{
    window->installEventFilter(this);
    QCoreApplication::instance()->installNativeEventFilter(this);
    apply();
}
NativeGlass::~NativeGlass()
{
    QCoreApplication::instance()->removeNativeEventFilter(this);
}
void NativeGlass::setBackdropEnabled(bool enabled)
{
    if (!m_window || m_backdrop == enabled)
        return;
    m_backdrop = enabled;
    if (!enabled)
    {
#ifdef Q_OS_WIN
        const auto hwnd = reinterpret_cast<HWND>(m_window->winId());
        const int none = 1;
        DwmSetWindowAttribute(hwnd, 38, &none, sizeof(none));
        accent(hwnd, 0);
#endif
        m_enabled = false;
        m_window->setProperty("nativeGlassActive", false);
    }
    else
    {
        m_initialized = false;
        apply();
    }
}
bool NativeGlass::eventFilter(QObject *object, QEvent *event)
{
    if (event->type() == QEvent::PlatformSurface)
    {
        m_surfaceAlive = static_cast<QPlatformSurfaceEvent *>(event)->surfaceEventType() ==
                         QPlatformSurfaceEvent::SurfaceCreated;
        if (!m_surfaceAlive)
            return QObject::eventFilter(object, event);
        m_initialized = false;
    }
    if ((event->type() == QEvent::Resize || event->type() == QEvent::WindowStateChange ||
         event->type() == QEvent::Show) &&
        !m_queued)
    {
        m_queued = true;
        QTimer::singleShot(0, this,
                           [this]
                           {
                               m_queued = false;
                               apply();
                           });
    }
    return QObject::eventFilter(object, event);
}
bool NativeGlass::nativeEventFilter(const QByteArray &, void *message, qintptr *)
{
#ifdef Q_OS_WIN
    auto *msg = static_cast<MSG *>(message);
    if (m_window && m_surfaceAlive && msg->hwnd == reinterpret_cast<HWND>(m_window->winId()))
    {
        if (msg->message == WM_ENTERSIZEMOVE)
        {
            m_moving = true;
            material(true);
        }
        else if (msg->message == WM_EXITSIZEMOVE)
        {
            m_window->setProperty("lensPressure", 0.0);
            m_moving = false;
            material(false);
            apply();
        }
    }
#endif
    return false;
}
void NativeGlass::material(bool moving)
{
#ifdef Q_OS_WIN
    if (!m_window || !m_surfaceAlive || !m_backdrop)
        return;
    const auto hwnd = reinterpret_cast<HWND>(m_window->winId());
    if (m_system)
    {
        const int type = moving ? 1 : 3;
        DwmSetWindowAttribute(hwnd, 38, &type, sizeof(type));
    }
    else
        accent(hwnd, moving ? 2 : 3);
#else
    Q_UNUSED(moving)
#endif
}
void NativeGlass::apply()
{
    if (!m_window || !m_surfaceAlive)
        return;
#ifdef Q_OS_WIN
    const auto hwnd = reinterpret_cast<HWND>(m_window->winId());
    if (!m_initialized)
    {
        const int corners = 2;
        DwmSetWindowAttribute(hwnd, 33, &corners, sizeof(corners));
        const int type = 3;
        m_system = m_backdrop && SUCCEEDED(DwmSetWindowAttribute(hwnd, 38, &type, sizeof(type)));
        m_enabled = m_backdrop && (m_system || accent(hwnd, 3));
        m_initialized = true;
        m_window->setProperty("nativeGlassActive", m_enabled);
    }
    const bool maximized = m_window->property("windowMaximized").toBool();
    const auto scale = m_window->devicePixelRatio();
    if (m_shape == m_window->size() && m_scale == scale && m_maximized == maximized)
        return;
    m_shape = m_window->size();
    m_scale = scale;
    m_maximized = maximized;
    if (maximized)
        SetWindowRgn(hwnd, nullptr, TRUE);
    else
    {
        const int r = int(20 * scale);
        auto region = CreateRoundRectRgn(0, 0, int(m_shape.width() * scale) + 1,
                                         int(m_shape.height() * scale) + 1, r * 2, r * 2);
        if (!SetWindowRgn(hwnd, region, TRUE))
            DeleteObject(region);
    }
#endif
}
