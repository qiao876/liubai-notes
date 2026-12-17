import QtQuick
import QtQuick.Controls
import QtQuick.Window
import FluentUI 1.0

Item {
    id: bar
    readonly property QtObject colors: WhitePalette {}
    required property var window
    height: 40
    MouseArea {
        anchors.fill: parent
        anchors.rightMargin: 142
        onPressed: bar.window.startSystemMove()
        onDoubleClicked: bar.window.toggleMaximized()
    }
    Text {
        anchors.left: parent.left
        anchors.leftMargin: 20
        anchors.verticalCenter: parent.verticalCenter
        text: bar.window.title
        color: bar.colors.mutedText
        font.pixelSize: 12
    }
    Row {
        anchors.right: parent.right
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        spacing: 4
        GlassButton {
            text: "−"
            Accessible.name: "最小化"
            objectName: "minimizeWindowButton"
            implicitWidth: 40
            implicitHeight: 28
            onClicked: bar.window.minimizeWindow()
        }
        GlassButton {
            objectName: "toggleMaximizedButton"
            Accessible.name: bar.window.windowMaximized ? "还原" : "最大化"
            text: bar.window.windowMaximized ? "❐" : "□"
            implicitWidth: 40
            implicitHeight: 28
            onClicked: bar.window.toggleMaximized()
        }
        GlassButton {
            text: "×"
            Accessible.name: "关闭"
            objectName: "closeWindowButton"
            implicitWidth: 40
            implicitHeight: 28
            onClicked: bar.window.close()
        }
    }
}
