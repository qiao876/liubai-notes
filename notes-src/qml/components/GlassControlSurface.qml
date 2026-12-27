import QtQuick

Rectangle {
    readonly property QtObject colors: WhitePalette {}
    property bool hovered: false
    property bool pressed: false
    property bool focused: false
    property bool disabled: false
    property bool primary: false
    property bool accent: false
    property bool danger: false
    property bool animateColor: true
    property bool outlined: true
    implicitWidth: 30
    implicitHeight: 30
    radius: 8
    antialiasing: true
    color: {
        if (disabled)
            return colors.controlIdle;
        if (danger)
            return pressed ? "#55dda59b" : hovered ? "#38dda59b" : "#24dda59b";
        if (primary)
            return pressed ? colors.primaryPressed : hovered ? colors.primaryHover : colors.primary;
        if (pressed)
            return colors.controlPressed;
        if (hovered)
            return colors.controlHover;
        return accent ? colors.controlAccent : colors.controlIdle;
    }
    border.width: focused ? 2 : primary ? 0 : outlined ? 1 : 0
    border.color: focused ? (primary ? colors.textSelection : colors.focusOutline) : danger ? "#aaad7c78" : accent ? colors.selectedOutline : colors.outline
    opacity: disabled ? 0.45 : 1
    Behavior on color {
        enabled: animateColor
        ColorAnimation {
            duration: 90
        }
    }
}
