#pragma once
#include "DesktopLens.h"
#include "NativeGlass.h"
#include "services/MaterialSettings.h"
#include <QPointer>

class MaterialRuntime final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString effectiveMode READ effectiveMode NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
  public:
    MaterialRuntime(MaterialSettings &settings, DesktopLens &lens, bool liquidAllowed = true,
                    QObject *parent = nullptr);
    ~MaterialRuntime() override;
    void attach(QWindow *window);
    QString effectiveMode() const { return m_effectiveMode; }
    QString error() const { return m_error; }
  signals:
    void changed();

  private:
    void apply();
    MaterialSettings &m_settings;
    DesktopLens &m_lens;
    QPointer<QWindow> m_window;
    QPointer<NativeGlass> m_glass;
    bool m_liquidAllowed;
    QString m_effectiveMode = "porcelain", m_error;
};
