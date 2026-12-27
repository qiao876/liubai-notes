import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FluentUI 1.0

RowLayout {
    id: findBar
    required property var formatter
    required property var body
    required property var editScroll
    required property var preview
    required property bool previewing
    readonly property QtObject colors: WhitePalette {}
    property var hits: []
    property int current: -1
    visible: false
    function open() {
        visible = true;
        if (!previewing && body.selectedText && !body.selectedText.includes("\n"))
            input.text = body.selectedText;
        input.forceActiveFocus();
        input.selectAll();
        scan();
    }
    function close() {
        if (current >= 0 && hits[current].field)
            hits[current].field.deselect();
        visible = false;
        hits = [];
        current = -1;
        input.text = "";
        if (!previewing)
            body.forceActiveFocus();
    }
    function scan() {
        if (!visible)
            return;
        const results = [];
        const fields = [];
        if (previewing) {
            for (let i = 0; i < preview.parts.count; ++i) {
                const part = preview.parts.itemAt(i);
                if (part && part.field)
                    fields.push(part.field);
            }
        } else {
            fields.push(body);
        }
        for (const field of fields) {
            field.deselect();
            const offsets = formatter.matches(field.getText(0, field.length), input.text);
            for (const offset of offsets)
                results.push({
                    field: field,
                    offset: offset
                });
        }
        hits = results;
        current = -1;
        if (hits.length)
            move(1);
    }
    function move(step) {
        if (!hits.length)
            return;
        if (current >= 0 && hits[current].field)
            hits[current].field.deselect();
        current = current < 0 ? (step > 0 ? 0 : hits.length - 1) : (current + step + hits.length) % hits.length;
        const hit = hits[current];
        hit.field.select(hit.offset, hit.offset + input.text.length);
        const rect = hit.field.positionToRectangle(hit.offset);
        const scroller = previewing ? preview : editScroll;
        const flick = scroller.contentItem;
        const y = hit.field.mapToItem(flick.contentItem, 0, rect.y).y;
        if (y < flick.contentY || y + rect.height > flick.contentY + flick.height)
            flick.contentY = Math.max(0, Math.min(flick.contentHeight - flick.height, y - flick.height / 3));
    }
    onPreviewingChanged: if (visible)
        Qt.callLater(scan)
    readonly property string sourceText: visible ? body.text : ""
    onSourceTextChanged: if (visible)
        Qt.callLater(scan)
    TextField {
        id: input
        objectName: "findInput"
        Layout.fillWidth: true
        color: findBar.colors.text
        placeholderTextColor: findBar.colors.mutedText
        selectionColor: findBar.colors.textSelection
        selectByMouse: true
        background: GlassControlSurface {
            focused: input.activeFocus
        }
        placeholderText: "查找正文"
        onTextChanged: findBar.scan()
        Keys.onEscapePressed: findBar.close()
        Shortcut {
            sequences: ["Return", "Enter", "F3"]
            enabled: findBar.visible && input.activeFocus
            onActivated: findBar.move(1)
        }
        Shortcut {
            sequences: ["Shift+Return", "Shift+Enter", "Shift+F3"]
            enabled: findBar.visible && input.activeFocus
            onActivated: findBar.move(-1)
        }
    }
    Text {
        objectName: "findCount"
        text: !input.text ? "" : findBar.hits.length ? (findBar.current + 1) + " / " + findBar.hits.length : "无匹配"
        color: findBar.colors.mutedText
        font.pixelSize: 12
    }
    GlassButton {
        text: "上一个"
        disabled: !findBar.hits.length
        onClicked: findBar.move(-1)
    }
    GlassButton {
        text: "下一个"
        disabled: !findBar.hits.length
        onClicked: findBar.move(1)
    }
    GlassButton {
        text: "关闭"
        onClicked: findBar.close()
    }
}
