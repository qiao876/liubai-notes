import QtQuick
import QtQuick.Window

Rectangle {
    id: panel
    readonly property QtObject colors: WhitePalette {}
    antialiasing: true
    property color topTint: colors.panelTop
    property color bottomTint: colors.panelBottom
    property real glassOpacity: .76
    property bool windowSurface: false
    readonly property var host: Window.window
    readonly property string material: host && host.materialMode ? host.materialMode : "porcelain"
    function surface(tint, bottom) {
        if (material === "liquid")
            return tint;
        if (windowSurface) {
            if (material === "frost" && host && host.darkBackdrop)
                return bottom ? "#d4151d28" : "#e01b2430";
            if (material === "frost")
                return bottom ? "#d4f5f6f8" : "#e0ffffff";
            return colors.canvas;
        }
        return Qt.rgba(tint.r, tint.g, tint.b, material === "frost" ? glassOpacity : 1);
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
        bottomLeftRadius: panel.bottomLeftRadius
        bottomRightRadius: panel.bottomRightRadius
        visible: panel.refractive
        color: panel.topTint
        opacity: panel.windowSurface ? (panel.host && panel.host.darkBackdrop ? .45 : .23) : panel.glassOpacity
    }
}
