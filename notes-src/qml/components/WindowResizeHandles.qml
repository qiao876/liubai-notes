import QtQuick
import QtQuick.Window

Item {
    id: handles
    required property var window
    Repeater {
        model: [Qt.LeftEdge, Qt.RightEdge, Qt.TopEdge, Qt.BottomEdge]
        delegate: MouseArea {
            required property int modelData
            visible: !handles.window.windowMaximized
            x: modelData === Qt.RightEdge ? handles.width - 5 : 0
            y: modelData === Qt.BottomEdge ? handles.height - 5 : 0
            width: modelData === Qt.LeftEdge || modelData === Qt.RightEdge ? 5 : handles.width
            height: modelData === Qt.TopEdge || modelData === Qt.BottomEdge ? 5 : handles.height
            cursorShape: modelData === Qt.LeftEdge || modelData === Qt.RightEdge ? Qt.SizeHorCursor : Qt.SizeVerCursor
            onPressed: handles.window.startSystemResize(modelData)
        }
    }
}
