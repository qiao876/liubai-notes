import QtQuick
import FluentUI 1.0

QtObject {
    readonly property color text: FluTheme.dark ? "#f4f5f6" : "#203044"
    readonly property color mutedText: FluTheme.dark ? "#d3dce8" : "#56677e"
    readonly property color outline: FluTheme.dark ? "#8da8bbc9" : "#d9e2ee"
    readonly property color focusOutline: FluTheme.dark ? "#a9d3ff" : "#4278cc"
    readonly property color selectedOutline: FluTheme.dark ? "#87b9ff" : "#93b7ed"
    readonly property color accentText: FluTheme.dark ? "#b4d5ff" : "#2056ac"
    readonly property color canvas: FluTheme.dark ? "#161e29" : "#f2f5f9"
    readonly property color panelTop: FluTheme.dark ? "#202935" : "#ffffff"
    readonly property color panelBottom: panelTop
    readonly property color selectionTop: FluTheme.dark ? "#224577" : "#e9f2ff"
    readonly property color selectionBottom: selectionTop
    readonly property color controlIdle: FluTheme.dark ? "#66344357" : "#40ffffff"
    readonly property color controlHover: FluTheme.dark ? "#485c76" : "#e4eefc"
    readonly property color controlPressed: FluTheme.dark ? "#344966" : "#d4e4fa"
    readonly property color controlAccent: selectionTop
    readonly property color primary: "#285fc2"
    readonly property color primaryHover: "#336ed3"
    readonly property color primaryPressed: "#194caa"
    readonly property color textSelection: FluTheme.dark ? "#42699b" : "#bdd8ff"
    readonly property color popupTop: panelTop
    readonly property color popupBottom: panelBottom
}
