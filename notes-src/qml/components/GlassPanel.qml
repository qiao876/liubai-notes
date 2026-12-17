import QtQuick
import QtQuick.Window

Rectangle {
    id: panel
    readonly property QtObject colors: WhitePalette {}
    antialiasing: true
    property color topTint: colors.panelTop
    property color bottomTint: colors.panelBottom
    property bool windowSurface: false
    readonly property var host: Window.window
    readonly property string material: host && host.materialMode ? host.materialMode : "porcelain"
    function surface(tint, bottom) {
        if (material === "liquid")
            return tint;
        if (windowSurface) {
            if (material === "frost")
                return bottom ? "#d4f5f6f8" : "#e0ffffff";
            return bottom ? "#f1f2f4" : "#fafafa";
        }
        return Qt.rgba(.78 + tint.r * .22, .78 + tint.g * .22, .78 + tint.b * .22, material === "frost" ? (bottom ? .66 : .76) : 1);
    }
    readonly property bool refractive: material === "liquid" && !!(host && host.desktopCapture && host.desktopCapture.available)
    radius: 16
    border.width: 1
    border.color: colors.outline
    gradient: Gradient {
        GradientStop {
            position: 0
            color: panel.surface(panel.topTint, false)
        }
        GradientStop {
            position: 1
            color: panel.surface(panel.bottomTint, true)
        }
    }
    Rectangle {
        anchors.fill: parent
        anchors.topMargin: 2
        anchors.bottomMargin: -2
        radius: panel.radius
        color: "#0c30343b"
        z: -1
        visible: panel.material === "porcelain" && !panel.windowSurface && panel.radius > 0
    }
    Loader {
        anchors.fill: parent
        active: panel.refractive
        sourceComponent: Component {
            LensMaterial {
                sourceTexture: panel.host ? panel.host.lensSource : null
                corner: panel.radius
                power: panel.windowSurface ? 1.15 : .65
            }
        }
    }
    Rectangle {
        anchors.fill: parent
        radius: panel.radius
        visible: panel.refractive
        gradient: Gradient {
            GradientStop {
                position: 0
                color: Qt.rgba(panel.topTint.r, panel.topTint.g, panel.topTint.b, Math.min(panel.topTint.a, panel.windowSurface ? .025 : .14))
            }
            GradientStop {
                position: 1
                color: Qt.rgba(panel.bottomTint.r, panel.bottomTint.g, panel.bottomTint.b, Math.min(panel.bottomTint.a, panel.windowSurface ? .02 : .10))
            }
        }
    }
    Rectangle {
        x: parent.radius
        y: 1
        width: Math.max(0, parent.width - parent.radius * 2)
        height: 1
        color: "#bfffffff"
        visible: !panel.refractive
    }
}
