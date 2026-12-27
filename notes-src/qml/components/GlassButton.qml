import QtQuick
import FluentUI 1.0

FluButton {
    id: control
    readonly property QtObject colors: WhitePalette {}
    property bool primary: false
    textColor: !enabled ? colors.mutedText : primary ? "#ffffff" : accent ? colors.accentText : colors.text
    property bool accent: false
    property bool danger: false
    background: GlassControlSurface {
        hovered: control.hovered
        pressed: control.down
        focused: control.activeFocus
        disabled: !control.enabled
        primary: control.primary
        accent: control.accent
        danger: control.danger
    }
}
