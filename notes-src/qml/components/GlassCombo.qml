import QtQuick
import QtQuick.Controls
import QtQuick.Window
import QtQuick.Templates as T
import FluentUI 1.0

FluComboBox {
    id: control
    readonly property QtObject colors: WhitePalette {}
    focusPolicy: Qt.StrongFocus
    background: GlassControlSurface {
        implicitWidth: 140
        implicitHeight: 32
        hovered: control.hovered
        pressed: control.down
        focused: control.activeFocus
        disabled: !control.enabled
    }
    contentItem: T.TextField {
        objectName: "glassComboText"
        leftPadding: 10
        rightPadding: 4
        topPadding: 6 - control.padding
        bottomPadding: 6 - control.padding
        text: control.editable ? control.editText : control.displayText
        font: control.font
        color: control.colors.text
        opacity: control.enabled ? 1 : .45
        selectionColor: control.colors.textSelection
        selectedTextColor: color
        enabled: control.editable
        autoScroll: control.editable
        readOnly: control.down
        inputMethodHints: control.inputMethodHints
        validator: control.validator
        selectByMouse: true
        verticalAlignment: Text.AlignVCenter
        background: null
        Keys.onEnterPressed: {
            control.commit(control.editText);
            accepted();
        }
        Keys.onReturnPressed: {
            control.commit(control.editText);
            accepted();
        }
    }
    delegate: FluItemDelegate {
        id: option
        objectName: "glassComboOption_" + index
        width: ListView.view ? ListView.view.width : control.width - 12
        text: control.textRole ? (Array.isArray(control.model) ? modelData[control.textRole] : model[control.textRole]) : modelData
        font: control.font
        highlighted: control.highlightedIndex === index
        hoverEnabled: true
        contentItem: Text {
            text: option.text
            color: control.colors.text
            textFormat: Text.PlainText
            font: option.font
            verticalAlignment: Text.AlignVCenter
        }
        background: GlassControlSurface {
            implicitHeight: 32
            radius: 6
            outlined: false
            animateColor: false
            accent: option.highlighted || control.currentIndex === index
            hovered: option.hovered
            pressed: option.down
            focused: option.visualFocus
            color: option.down ? control.colors.controlPressed : option.hovered || option.highlighted ? control.colors.controlHover : control.currentIndex === index ? control.colors.controlAccent : control.colors.panelTop
        }
    }
    popup: T.Popup {
        objectName: "glassComboPopup"
        popupType: T.Popup.Item
        y: -height - 4
        width: control.width
        padding: 6
        topMargin: 8
        bottomMargin: 8
        height: Math.min(contentItem.implicitHeight + topPadding + bottomPadding, Math.max(1, control.Window.height - topMargin - bottomMargin))
        modal: true
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.delegateModel
            currentIndex: control.highlightedIndex
            highlightMoveDuration: 0
            boundsMovement: Flickable.StopAtBounds
            T.ScrollIndicator.vertical: ScrollIndicator {}
        }
        background: GlassPanel {
            radius: 12
            topTint: control.colors.popupTop
            bottomTint: control.colors.popupBottom
            glassOpacity: .97
        }
    }
}
