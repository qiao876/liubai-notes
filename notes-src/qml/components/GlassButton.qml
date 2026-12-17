import QtQuick
import FluentUI 1.0

FluButton {
    id: control
    property bool accent: false
    property bool danger: false
    background: GlassControlSurface {
        hovered: control.hovered
        pressed: control.down
        focused: control.activeFocus
        disabled: !control.enabled
        accent: control.accent
        danger: control.danger
    }
}
