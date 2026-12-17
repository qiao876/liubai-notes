import QtQuick
import FluentUI 1.0

GlassButton {
    readonly property QtObject colors: WhitePalette {}
    accent: true
    textColor: danger ? (FluTheme.dark ? "#ffd0c4" : "#985547") : colors.text
}
