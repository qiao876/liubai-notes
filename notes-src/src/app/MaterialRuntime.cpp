#include "MaterialRuntime.h"

MaterialRuntime::MaterialRuntime(MaterialSettings &settings, DesktopLens &lens, bool liquidAllowed,
                                 QObject *parent)
    : QObject(parent), m_settings(settings), m_lens(lens), m_liquidAllowed(liquidAllowed)
{
    connect(&m_settings, &MaterialSettings::modeChanged, this, &MaterialRuntime::apply);
}
MaterialRuntime::~MaterialRuntime()
{
    m_lens.detach();
    if (m_glass)
        delete m_glass;
}
void MaterialRuntime::attach(QWindow *window)
{
    if (m_window || !window)
        return;
    m_window = window;
    m_glass = new NativeGlass(window, false);
    apply();
}
void MaterialRuntime::apply()
{
    if (!m_window || !m_glass)
        return;
    auto mode = m_settings.mode();
    m_error.clear();
    // End capture and remove exclusion before enabling another window material.
    const bool usesLens = mode == "liquid" || mode == "fluorescent";
    if (!usesLens || !m_liquidAllowed)
        m_lens.detach();
    m_glass->setBackdropEnabled(false);
    if (usesLens && (!m_liquidAllowed || (!m_lens.active() && !m_lens.attach(m_window))))
    {
        mode = "frost";
        m_error = QStringLiteral("当前环境无法启用桌面折射，已使用柔雾玻璃。");
    }
    if (mode == "frost")
        m_glass->setBackdropEnabled(true);
    m_effectiveMode = mode;
    emit changed();
}
