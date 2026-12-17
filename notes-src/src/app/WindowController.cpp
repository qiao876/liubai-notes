#include "WindowController.h"
#include <QEvent>
#include <QGuiApplication>
#include <QScreen>
#include <QWindowStateChangeEvent>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

WindowController::WindowController(QObject *parent) : QObject(parent)
{
    m_settle.setSingleShot(true);
    connect(&m_settle, &QTimer::timeout, this, &WindowController::synchronize);
}
void WindowController::attach(QWindow *window)
{
    if (m_window || !window)
        return;
    m_window = window;
    setNormalGeometry(window->geometry());
    setMaximized(nativeMaximized());
    window->installEventFilter(this);
    m_settle.start(0);
}
bool WindowController::suspended() const
{
    if (!m_window || !m_window->isVisible())
        return true;
#ifdef Q_OS_WIN
    return IsIconic(reinterpret_cast<HWND>(m_window->winId())) ||
           m_window->windowStates().testFlag(Qt::WindowMinimized);
#else
    return m_window->windowStates().testFlag(Qt::WindowMinimized);
#endif
}
bool WindowController::nativeMaximized() const
{
    if (!m_window)
        return false;
#ifdef Q_OS_WIN
    // Qt can maximize a frameless window without the native WS_MAXIMIZE bit.
    return IsZoomed(reinterpret_cast<HWND>(m_window->winId())) ||
           m_window->windowStates().testFlag(Qt::WindowMaximized);
#else
    return m_window->windowStates().testFlag(Qt::WindowMaximized);
#endif
}
void WindowController::setMaximized(bool value)
{
    if (m_maximized == value)
        return;
    m_maximized = value;
    emit maximizedChanged();
}
void WindowController::setNormalGeometry(const QRect &geometry)
{
    if (!geometry.isValid() || m_normalGeometry == geometry)
        return;
    m_normalGeometry = geometry;
    emit normalGeometryChanged();
}
void WindowController::rememberNormalGeometry()
{
    if (!m_transition && !suspended() && !m_maximized && !nativeMaximized())
        setNormalGeometry(m_window->geometry());
}
void WindowController::synchronize()
{
    // A hide/minimize or an intermediate resize must never replace the restore rectangle.
    if (m_transition || suspended())
        return;
    if (m_restoreAfterMinimize)
    {
        m_restoreAfterMinimize = false;
        show(m_maximized);
        return;
    }
    const bool actualMaximized = nativeMaximized();
    if (m_maximized && !actualMaximized)
    {
        const auto *screen = m_window->screen();
        const auto size = m_window->size();
        // Repair a full-size Windowed rectangle without overriding native dragging/snap.
        if (screen && size.width() >= screen->availableGeometry().width() - 2 &&
            size.height() >= screen->availableGeometry().height() - 2)
        {
            show(false);
            return;
        }
    }
    setMaximized(actualMaximized);
    rememberNormalGeometry();
}
QRect WindowController::usableNormalGeometry() const
{
    auto geometry = m_normalGeometry.isValid() ? m_normalGeometry : m_window->geometry();
    auto *screen = QGuiApplication::screenAt(geometry.center());
    if (!screen)
        screen = m_window->screen();
    if (!screen)
        return geometry;
    const auto available = screen->availableGeometry();
    const QSize size =
        geometry.size().expandedTo(m_window->minimumSize()).boundedTo(available.size());
    if (size != geometry.size() || !available.intersects(geometry))
    {
        geometry.setSize(size);
        geometry.moveLeft(
            qBound(available.left(), geometry.left(), available.right() - size.width() + 1));
        geometry.moveTop(
            qBound(available.top(), geometry.top(), available.bottom() - size.height() + 1));
    }
    return geometry;
}
void WindowController::show(bool maximized)
{
    if (!m_window)
        return;
    rememberNormalGeometry();
    const auto geometry = usableNormalGeometry();
    m_transition = true;
    const auto generation = ++m_generation;
    setMaximized(maximized);
    if (maximized)
    {
        m_window->showMaximized();
#ifdef Q_OS_WIN
        ShowWindow(reinterpret_cast<HWND>(m_window->winId()), SW_MAXIMIZE);
#endif
    }
    else
    {
#ifdef Q_OS_WIN
        // Clear the native maximize flag even if Qt's visibility cache is already Windowed.
        ShowWindow(reinterpret_cast<HWND>(m_window->winId()), SW_SHOWNORMAL);
#endif
        m_window->showNormal();
        m_window->setGeometry(geometry);
    }
    m_window->raise();
    m_window->requestActivate();
    QTimer::singleShot(0, this,
                       [this, generation, maximized, geometry]
                       {
                           if (!m_window || generation != m_generation)
                               return;
                           if (!maximized && !suspended())
                               m_window->setGeometry(geometry);
                           m_transition = false;
                           synchronize();
                       });
}
void WindowController::toggleMaximized()
{
    synchronize();
    show(!m_maximized);
}
void WindowController::restore()
{
    synchronize();
    show(m_maximized);
}
void WindowController::minimize()
{
    if (!m_window)
        return;
    synchronize();
    rememberNormalGeometry();
    ++m_generation;
    m_transition = false;
#ifdef Q_OS_WIN
    ShowWindow(reinterpret_cast<HWND>(m_window->winId()), SW_MINIMIZE);
#else
    m_window->showMinimized();
#endif
}
void WindowController::hideWindow()
{
    if (!m_window)
        return;
    synchronize();
    rememberNormalGeometry();
    ++m_generation;
    m_transition = false;
    m_window->hide();
}
bool WindowController::eventFilter(QObject *object, QEvent *event)
{
    switch (event->type())
    {
    case QEvent::WindowStateChange:
        if (!m_transition && m_maximized &&
            static_cast<QWindowStateChangeEvent *>(event)->oldState().testFlag(
                Qt::WindowMinimized) &&
            !m_window->windowStates().testFlag(Qt::WindowMinimized))
            m_restoreAfterMinimize = true;
        m_settle.start(0);
        break;
    case QEvent::Move:
    case QEvent::Resize:
    case QEvent::Show:
        m_settle.start(0);
        break;
    default:
        break;
    }
    return QObject::eventFilter(object, event);
}
