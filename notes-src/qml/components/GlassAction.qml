import QtQuick
import FluentUI 1.0

GlassButton {
    primary: !danger
    accent: true
    textColor: danger ? (FluTheme.dark ? "#ffd0c4" : "#985547") : enabled ? "#ffffff" : colors.mutedText
}
