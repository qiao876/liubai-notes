import QtQuick
import FluentUI 1.0

FluSpinBox {
    id: control
    readonly property QtObject colors: WhitePalette {}
    property string valueLabel: "数值"
    live: true
    function commitInput() {
        if (!editable)
            return true;
        if (!contentItem.acceptableInput) {
            contentItem.forceActiveFocus();
            return false;
        }
        const number = Number.fromLocaleString(locale, contentItem.text);
        if (!Number.isFinite(number) || number < Math.min(from, to) || number > Math.max(from, to)) {
            contentItem.forceActiveFocus();
            return false;
        }
        value = Math.round(number);
        return true;
    }
    background: GlassControlSurface {
        implicitWidth: 100
        implicitHeight: 32
        hovered: control.hovered
        focused: control.activeFocus || control.contentItem.activeFocus
        disabled: !control.enabled
    }
    contentItem: TextInput {
        objectName: "glassNumberText"
        text: control.displayText
        font: control.font
        color: control.colors.text
        opacity: control.enabled ? 1 : .45
        padding: 4
        clip: true
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        readOnly: !control.editable
        validator: control.validator
        inputMethodHints: control.inputMethodHints
        selectByMouse: true
        selectionColor: control.colors.textSelection
        selectedTextColor: color
        Accessible.name: control.valueLabel
        onAccepted: control.commitInput()
    }
    up.indicator: Item {
        objectName: "glassNumberIncrease"
        x: control.mirrored ? 0 : control.width - width
        implicitWidth: 32
        implicitHeight: 32
        height: control.height
        enabled: control.wrap || (control.from < control.to ? control.value < control.to : control.value > control.to)
        Accessible.role: Accessible.Button
        Accessible.name: "增加" + control.valueLabel
        Accessible.onPressAction: control.increase()
        GlassControlSurface {
            anchors.fill: parent
            anchors.margins: 2
            radius: 6
            hovered: control.up.hovered
            pressed: control.up.pressed
            disabled: !parent.enabled
        }
        Text {
            anchors.centerIn: parent
            text: "+"
            font.pixelSize: 18
            color: control.colors.text
            opacity: parent.enabled ? 1 : .35
        }
    }
    down.indicator: Item {
        objectName: "glassNumberDecrease"
        x: control.mirrored ? control.width - width : 0
        implicitWidth: 32
        implicitHeight: 32
        height: control.height
        enabled: control.wrap || (control.from < control.to ? control.value > control.from : control.value < control.from)
        Accessible.role: Accessible.Button
        Accessible.name: "减少" + control.valueLabel
        Accessible.onPressAction: control.decrease()
        GlassControlSurface {
            anchors.fill: parent
            anchors.margins: 2
            radius: 6
            hovered: control.down.hovered
            pressed: control.down.pressed
            disabled: !parent.enabled
        }
        Text {
            anchors.centerIn: parent
            text: "−"
            font.pixelSize: 18
            color: control.colors.text
            opacity: parent.enabled ? 1 : .35
        }
    }
}
