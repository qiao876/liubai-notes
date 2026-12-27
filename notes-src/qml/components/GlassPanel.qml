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
    property real readingHeight: 0
    readonly property var host: Window.window
    readonly property string material: host && host.materialMode ? host.materialMode : "porcelain"
    readonly property bool fluorescent: material === "fluorescent"
    readonly property bool lightGlass: host && !host.darkBackdrop
    function surface(tint, bottom) {
        if ((material === "liquid" || fluorescent))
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
    readonly property bool refractive: (material === "liquid" || fluorescent) && !!(host && host.desktopCapture && host.desktopCapture.available)
    radius: 16
    border.width: panel.fluorescent && !panel.windowSurface && panel.radius === 0 ? 0 : 1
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
                fluorescent: panel.fluorescent
                readingHeight: panel.readingHeight
                pigment: panel.windowSurface ? 1 : panel.glassOpacity >= .94 ? .12 : .94
                shadeBase: panel.lightGlass ? .12 : panel.windowSurface ? .39 : .29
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
        opacity: {
            if (panel.windowSurface)
                return panel.fluorescent ? .09 : panel.lightGlass ? .34 : .45;
            if (panel.fluorescent && panel.lightGlass && panel.readingHeight <= 0)
                return panel.glassOpacity >= .75 ? .93 : panel.glassOpacity;
            return panel.glassOpacity;
        }
    }
}
