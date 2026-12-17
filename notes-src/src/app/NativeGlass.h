#pragma once
#include <QAbstractNativeEventFilter>
#include <QObject>
#include <QPointer>
#include <QWindow>
class NativeGlass final : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT
  public:
    explicit NativeGlass(QWindow *window, bool backdrop = true);
    ~NativeGlass() override;
    bool enabled() const { return m_enabled; }
    void setBackdropEnabled(bool enabled);
    bool nativeEventFilter(const QByteArray &, void *message, qintptr *result) override;

  protected:
    bool eventFilter(QObject *object, QEvent *event) override;

  private:
    void apply();
    void material(bool moving);
    QPointer<QWindow> m_window;
    bool m_backdrop = true;
    bool m_surfaceAlive = true;
    bool m_enabled = false, m_initialized = false, m_system = false, m_queued = false,
         m_moving = false, m_maximized = false;
    QSize m_shape;
    qreal m_scale = 0;
};
