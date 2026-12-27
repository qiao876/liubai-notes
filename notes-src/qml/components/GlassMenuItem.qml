import QtQuick
import QtQuick.Controls
import FluentUI 1.0

MenuItem {
    id: item
    readonly property QtObject colors: WhitePalette {}
    implicitHeight: 34
    leftPadding: checkable ? 30 : 12
    indicator: Text {
        x: 10
        anchors.verticalCenter: parent.verticalCenter
        visible: item.checkable
        text: item.checked ? "✓" : ""
        color: item.colors.text
        font.pixelSize: 14
    }
    contentItem: Text {
        text: item.text
        textFormat: Text.PlainText
        font: item.font
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        color: item.colors.text
        opacity: item.enabled ? 1 : .45
    }
    background: GlassControlSurface {
        radius: 6
        outlined: false
        animateColor: false
        hovered: item.hovered || item.highlighted
        pressed: item.down
        focused: item.visualFocus
        disabled: !item.enabled
        color: item.down ? item.colors.controlPressed : item.hovered || item.highlighted ? item.colors.controlHover : item.colors.panelTop
    }
}
