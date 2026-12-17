#include "DesktopLens.h"
#include <QElapsedTimer>
#include <QEvent>
#include <QMoveEvent>
#include <QOperatingSystemVersion>
#include <QThread>
#include <atomic>
#ifdef Q_OS_WIN
#include <windows.h>
#endif
struct DesktopLens::Native
{
    std::atomic_bool running{false};
    QThread *worker = nullptr;
#ifdef Q_OS_WIN
    HWND window = nullptr;
    HDC screen = nullptr, dc = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ previous = nullptr;
    void *pixels = nullptr;
    int width = 0, height = 0;
    void reset()
    {
        if (bitmap)
        {
            SelectObject(dc, previous);
            DeleteObject(bitmap);
            bitmap = nullptr;
        }
    }
    void release()
    {
        reset();
        if (dc)
        {
            DeleteDC(dc);
            dc = nullptr;
        }
        if (screen)
        {
            ReleaseDC(nullptr, screen);
            screen = nullptr;
        }
    }
    bool resize(int w, int h)
    {
        if (w == width && h == height && bitmap)
            return true;
        reset();
        if (!screen)
            screen = GetDC(nullptr);
        if (!screen)
            return false;
        if (!dc)
            dc = CreateCompatibleDC(screen);
        if (!dc)
            return false;
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = w;
        info.bmiHeader.biHeight = -h;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
        if (!bitmap)
            return false;
        previous = SelectObject(dc, bitmap);
        width = w;
        height = h;
        return true;
    }
#endif
};
DesktopLens::DesktopLens(QObject *parent)
    : QObject(parent), m_native(new Native), m_frame(std::make_shared<LensFrame>())
{
}
DesktopLens::~DesktopLens()
{
    detach();
}
bool DesktopLens::active() const
{
    return m_native->worker != nullptr;
}
void DesktopLens::detach()
{
    ++m_epoch;
    m_native->running = false;
    if (m_native->worker)
    {
        m_native->worker->wait();
        delete m_native->worker;
        m_native->worker = nullptr;
    }
#ifdef Q_OS_WIN
    if (m_native->window && IsWindow(m_native->window))
        SetWindowDisplayAffinity(m_native->window, 0);
    m_native->window = nullptr;
#endif
    if (m_window)
    {
        m_window->removeEventFilter(this);
        m_window->setProperty("lensPressure", 0.0);
    }
    ++m_epoch;
    m_window = nullptr;
    {
        QMutexLocker lock(&m_frame->mutex);
        m_frame->image = QImage();
    }
    m_pending = false;
    m_available = false;
    m_backgroundDark = false;
    emit frameChanged();
    emit contrastChanged();
    emit stateChanged();
}
bool DesktopLens::attach(QWindow *window)
{
    if (m_native->worker || !window)
        return false;
#ifdef Q_OS_WIN
    const auto version = QOperatingSystemVersion::current();
    if (version.majorVersion() < 10 ||
        (version.majorVersion() == 10 && version.microVersion() < 19041))
        return false;
    auto hwnd = reinterpret_cast<HWND>(window->winId());
    if (!SetWindowDisplayAffinity(hwnd, 0x11))
        return false;
    ++m_epoch;
    m_window = window;
    m_native->window = hwnd;
    window->installEventFilter(this);
    m_native->running = true;
    m_native->worker = QThread::create(
        [this]
        {
            while (m_native->running)
            {
                QElapsedTimer elapsed;
                elapsed.start();
                capture();
                QThread::msleep(qMax<qint64>(1, 33 - elapsed.elapsed()));
            }
            m_native->release();
        });
    m_native->worker->start();
    emit stateChanged();
    return true;
#else
    return false;
#endif
}
QImage DesktopLens::image() const
{
    QMutexLocker lock(&m_frame->mutex);
    return m_frame->image;
}
bool DesktopLens::eventFilter(QObject *object, QEvent *event)
{
    // Observe input before child controls handle it; never take their pointer grab.
    switch (event->type())
    {
    case QEvent::MouseButtonPress:
    case QEvent::TouchBegin:
        object->setProperty("lensPressure", 1.0);
        break;
    case QEvent::MouseButtonRelease:
    case QEvent::TouchEnd:
    case QEvent::TouchCancel:
    case QEvent::WindowDeactivate:
    case QEvent::Hide:
        object->setProperty("lensPressure", 0.0);
        break;
    case QEvent::Move:
    {
        const auto *move = static_cast<QMoveEvent *>(event);
        const auto delta = move->pos() - move->oldPos();
        object->setProperty("lensDrift",
                            QPointF(qBound(-35, delta.x(), 35), qBound(-35, delta.y(), 35)));
        break;
    }
    default:
        break;
    }
    return QObject::eventFilter(object, event);
}
void DesktopLens::capture()
{
#ifdef Q_OS_WIN
    const auto epoch = m_epoch.load();
    const auto hwnd = m_native->window;
    if (!hwnd || !IsWindowVisible(hwnd) || IsIconic(hwnd))
        return;
    RECT rect{};
    if (!GetWindowRect(hwnd, &rect))
        return;
    // Overscan is required: the lens at the outside edge refracts adjacent desktop pixels.
    const int margin = qRound(padding() * GetDpiForWindow(hwnd) / 96.0);
    rect.left -= margin;
    rect.right += margin;
    rect.top -= margin;
    rect.bottom += margin;
    const int w = rect.right - rect.left, h = rect.bottom - rect.top;
    if (w < 1 || h < 1 || !m_native->resize(w, h))
        return;
    if (!BitBlt(m_native->dc, 0, 0, w, h, m_native->screen, rect.left, rect.top,
                SRCCOPY | CAPTUREBLT))
        return;
    GdiFlush();
    QImage image(static_cast<uchar *>(m_native->pixels), w, h, w * 4, QImage::Format_RGB32);
    {
        QMutexLocker lock(&m_frame->mutex);
        m_frame->image = image.copy();
    }
    double brightness = 0;
    int samples = 0;
    for (int y = 20; y < h; y += 40)
        for (int x = 20; x < w; x += 40)
        {
            const auto rgb = image.pixel(x, y);
            brightness += (qRed(rgb) * .2126 + qGreen(rgb) * .7152 + qBlue(rgb) * .0722) / 255.0;
            ++samples;
        }
    m_brightness = samples ? brightness / samples : 1.0;
    // Only one notification can be pending if the UI is busy.
    if (!m_pending.exchange(true))
        QMetaObject::invokeMethod(
            this,
            [this, epoch]
            {
                if (epoch != m_epoch.load())
                    return;
                m_pending = false;
                const bool dark = m_brightness.load() < (m_backgroundDark ? .58 : .40);
                if (dark != m_backgroundDark)
                {
                    m_backgroundDark = dark;
                    emit contrastChanged();
                }
                m_available = true;
                ++m_revision;
                emit frameChanged();
            },
            Qt::QueuedConnection);
#endif
}
