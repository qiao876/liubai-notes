import QtQuick
import QtQuick.Window

Item {
    id: lens
    required property var sourceTexture
    property real corner: 20
    property real power: 1
    property bool fluorescent: false
    property real pigment: 1
    property real shadeBase: 0
    property real readingHeight: 0
    readonly property var host: Window.window
    visible: !!(host && host.desktopCapture && host.desktopCapture.available)
    ShaderEffect {
        anchors.fill: parent
        property variant source: lens.sourceTexture
        property vector2d size: Qt.vector2d(width, height)
        property vector2d offset: {
            if (!lens.host || !lens.host.desktopCapture)
                return Qt.vector2d(0, 0);
            const tick = lens.host.desktopCapture.revision;
            const p = lens.mapToItem(null, 0, 0);
            return Qt.vector2d(p.x + lens.host.desktopCapture.padding, p.y + lens.host.desktopCapture.padding);
        }
        property vector2d extent: lens.host && lens.host.desktopCapture ? Qt.vector2d(lens.host.width + 2 * lens.host.desktopCapture.padding, lens.host.height + 2 * lens.host.desktopCapture.padding) : Qt.vector2d(1, 1)
        property vector2d pointer: {
            if (!lens.host)
                return Qt.vector2d(0, 0);
            const p = lens.mapFromItem(null, lens.host.lensPointer.x, lens.host.lensPointer.y);
            return Qt.vector2d(p.x, p.y);
        }
        property vector2d velocity: lens.host ? Qt.vector2d(lens.host.lensDrift.x, lens.host.lensDrift.y) : Qt.vector2d(0, 0)
        property real radius: lens.corner
        property real pressed: lens.host ? lens.host.lensPressure : 0
        property real strength: lens.power
        property real phase: lens.fluorescent && lens.host ? lens.host.phase : 0
        property real pigment: lens.pigment
        property real shadeBase: lens.shadeBase
        property real readingHeight: lens.readingHeight
        property real lightTheme: lens.host && !lens.host.darkBackdrop ? 1 : 0
        fragmentShader: lens.fluorescent ? "qrc:/shaders/fluorescent.frag.qsb" : "qrc:/shaders/lens.frag.qsb"
    }
}
