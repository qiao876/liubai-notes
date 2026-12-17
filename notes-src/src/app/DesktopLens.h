#pragma once
#include <QMutex>
#include <QObject>
#include <QPointer>
#include <QQuickImageProvider>
#include <QWindow>
#include <atomic>
#include <memory>
struct LensFrame
{
    QMutex mutex;
    QImage image;
};
class LensProvider final : public QQuickImageProvider
{
  public:
    explicit LensProvider(std::shared_ptr<LensFrame> frame)
        : QQuickImageProvider(QQuickImageProvider::Image), m_frame(frame)
    {
    }
    QImage requestImage(const QString &, QSize *size, const QSize &) override
    {
        QMutexLocker lock(&m_frame->mutex);
        if (size)
            *size = m_frame->image.size();
        return m_frame->image;
    }

  private:
    std::shared_ptr<LensFrame> m_frame;
};
class DesktopLens final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY frameChanged)
    Q_PROPERTY(bool available READ available NOTIFY frameChanged)
    Q_PROPERTY(bool active READ active NOTIFY stateChanged)
    Q_PROPERTY(bool backgroundDark READ backgroundDark NOTIFY contrastChanged)
    Q_PROPERTY(int padding READ padding CONSTANT)
  public:
    explicit DesktopLens(QObject *parent = nullptr);
    ~DesktopLens();
    bool attach(QWindow *window);
    void detach();
    bool active() const;
    QQuickImageProvider *provider() { return new LensProvider(m_frame); }
    int revision() const { return m_revision; }
    bool available() const { return m_available; }
    bool backgroundDark() const { return m_backgroundDark; }
    int padding() const { return 40; }
    QImage image() const;
  signals:
    void frameChanged();
    void contrastChanged();
    void stateChanged();

  protected:
    bool eventFilter(QObject *object, QEvent *event) override;

  private:
    void capture();
    struct Native;
    std::unique_ptr<Native> m_native;
    std::shared_ptr<LensFrame> m_frame;
    std::atomic_bool m_pending{false};
    std::atomic_uint m_epoch{0};
    QPointer<QWindow> m_window;
    int m_revision = 0;
    bool m_available = false, m_backgroundDark = false;
    std::atomic<double> m_brightness{1.0};
};
