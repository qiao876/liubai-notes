#pragma once
#include <QPainter>
#include <QWidget>
// Controlled fixture for --demo --lens-test; never saves the user's desktop.
class LensVerification final : public QWidget
{
  public:
    explicit LensVerification(bool dark = false)
        : QWidget(nullptr, Qt::Window | Qt::FramelessWindowHint), m_dark(dark)
    {
        setWindowTitle("Lens verification background");
        setAttribute(Qt::WA_QuitOnClose, false);
    }
    QColor baseColor() const { return QColor(m_dark ? "#242629" : "#f3f3f2"); }

  protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), baseColor());
        p.setPen(QPen(QColor(m_dark ? "#6a6e74" : "#c3c5c7"), 1));
        for (int x = 0; x < width(); x += 40)
            p.drawLine(x, 0, x, height());
        for (int y = 0; y < height(); y += 40)
            p.drawLine(0, y, width(), y);
        p.setPen(QColor(m_dark ? "#bbbfc5" : "#777b80"));
        p.setFont(QFont("Consolas", 12));
        for (int y = 75; y < height(); y += 160)
            for (int x = 20; x < width(); x += 440)
                p.drawText(x, y, "REAL BACKGROUND / 0123456789");
        p.setPen(QPen(QColor(m_dark ? "#e0e2e5" : "#8f969d"), 3));
        p.drawLine(0, 0, width(), height());
    }

  private:
    bool m_dark;
};
