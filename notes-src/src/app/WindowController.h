#pragma once
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QTimer>
#include <QWindow>

class WindowController final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool maximized READ maximized NOTIFY maximizedChanged)
    Q_PROPERTY(QRect normalGeometry READ normalGeometry NOTIFY normalGeometryChanged)
  public:
    explicit WindowController(QObject *parent = nullptr);
    void attach(QWindow *window);
    bool maximized() const { return m_maximized; }
    QRect normalGeometry() const { return m_normalGeometry; }
    Q_INVOKABLE void minimize();
    Q_INVOKABLE void hideWindow();
    Q_INVOKABLE void restore();
    Q_INVOKABLE void toggleMaximized();
  signals:
    void maximizedChanged();
    void normalGeometryChanged();

  protected:
    bool eventFilter(QObject *, QEvent *) override;

  private:
    bool suspended() const;
    bool nativeMaximized() const;
    void synchronize();
    void rememberNormalGeometry();
    void setMaximized(bool value);
    void setNormalGeometry(const QRect &geometry);
    void show(bool maximized);
    QRect usableNormalGeometry() const;
    QPointer<QWindow> m_window;
    QTimer m_settle;
    QRect m_normalGeometry;
    bool m_maximized = false;
    bool m_transition = false;
    bool m_restoreAfterMinimize = false;
    unsigned m_generation = 0;
};
