import QtQuick

Rectangle {
    readonly property QtObject colors: WhitePalette {}
    property bool hovered: false
    property bool pressed: false
    property bool focused: false
    property bool disabled: false
    property bool accent: false
    property bool danger: false
    property bool outlined: true
    implicitWidth: 30
    implicitHeight: 30
    radius: 8
    antialiasing: true
    color: disabled ? "#12ffffff" : pressed ? (danger ? "#55dda59b" : colors.controlPressed) : hovered ? (danger ? "#38dda59b" : colors.controlHover) : accent ? (danger ? "#24dda59b" : colors.controlAccent) : colors.controlIdle
    border.width: outlined || focused ? 1 : 0
    border.color: focused ? colors.focusOutline : danger ? "#aaad7c78" : accent ? colors.selectedOutline : colors.outline
    opacity: disabled ? 0.45 : 1
    Behavior on color {
        ColorAnimation {
            duration: 90
        }
    }
}
