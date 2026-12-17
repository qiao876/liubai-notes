import QtQuick
import FluentUI 1.0

QtObject {
    readonly property color text: FluTheme.dark ? "#f4f5f6" : "#30343b"
    readonly property color mutedText: FluTheme.dark ? "#cbd0d5" : "#717780"
    readonly property color outline: "#a09da3ac"
    readonly property color focusOutline: FluTheme.dark ? "#d4e0e4ea" : "#d4798492"
    readonly property color selectedOutline: FluTheme.dark ? "#c2d4d9e1" : "#c2717c8b"
    readonly property color panelTop: "#30ffffff"
    readonly property color panelBottom: "#20eceff2"
    readonly property color selectionTop: "#63ffffff"
    readonly property color selectionBottom: "#48b9bfc8"
    readonly property color controlIdle: "#26ffffff"
    readonly property color controlHover: FluTheme.dark ? "#2bffffff" : "#50ffffff"
    readonly property color controlPressed: "#669ca4ad"
    readonly property color controlAccent: FluTheme.dark ? "#30ffffff" : "#46ffffff"
    readonly property color textSelection: "#809ca6b5"
    readonly property color popupTop: FluTheme.dark ? "#bb30343a" : "#ccffffff"
    readonly property color popupBottom: FluTheme.dark ? "#b5292d33" : "#c2edf0f3"
}
