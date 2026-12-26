import QtQuick
import QtQuick.Controls
import QtQuick.Window
import QtQuick.Layouts
import FluentUI 1.0

Item {
    id: editor
    readonly property QtObject colors: WhitePalette {}
    readonly property bool darkBackdrop: !!(Window.window && Window.window.darkBackdrop)
    objectName: "noteEditor"
    required property var formatter
    property bool preview: false
    property var codeSelection: null
    onPreviewChanged: {
        if (!loading && noteId)
            service.setPreview(noteId, preview);
    }
    required property var service
    property string noteId: ""
    property bool compact: false
    property bool loading: false
    readonly property int maxBodyLength: 200000
    property string feedback: ""
    Timer {
        id: feedbackTimeout
        interval: 4500
        onTriggered: editor.feedback = ""
    }
    function notify(message) {
        feedback = message;
        feedbackTimeout.restart();
    }
    function rejectOverflow() {
        notify("正文最多 20 万个字符，已保留原文。请缩短内容或分成多条笔记。");
    }
    readonly property var note: {
        const all = service.notes;
        return service.get(noteId);
    }
    signal transferRequested(bool restore)
    signal purgeRequested
    function timerVisible() {
        return timerPanel.visible;
    }
    signal backRequested
    function load() {
        loading = true;
        feedback = "";
        codeMenu.close();
        codeSelection = null;
        preview = !!note.preview;
        titleField.text = note.title || "";
        body.text = note.body || "";
        const presets = [5, 15, 25, 45];
        const savedMinutes = note.timerMinutes || 25;
        duration.currentIndex = presets.includes(savedMinutes) ? presets.indexOf(savedMinutes) : 4;
        minutes.value = savedMinutes;
        repeats.value = note.totalCycles || 1;
        loading = false;
    }
    function save() {
        if (!loading && noteId !== "")
            service.edit(noteId, titleField.text, body.text);
    }
    function smoke() {
        titleField.text = "界面测试笔记";
        titleField.textEdited();
        body.text = "# 命令备忘\n\n**Git**\n\n```bash\ngit status\ngit log --oneline -5\n```\n\n**C++**\n\n```cpp\nstd::vector<int> values{1, 2, 3};\n```\n\n**PowerShell**\n\n```powershell\n$env:PATH\nGet-Process | Where-Object { $_.CPU -gt 1 }\n```";
        return service.get(noteId).title === titleField.text && service.get(noteId).body === body.text && service.start(noteId, 25, 3);
    }
    function openCodeMenu() {
        codeSelection = {
            id: noteId,
            start: preview ? body.length : body.selectionStart,
            end: preview ? body.length : body.selectionEnd
        };
        codeMenu.open();
    }
    function insertCode(language) {
        return insertCodeAt(language, null);
    }
    function insertCodeAt(language, selection) {
        if (!note.id || note.deleted || !service.writable)
            return false;
        const savedRange = selection && selection.id === noteId ? selection : null;
        const start = Math.max(0, Math.min(body.length, savedRange ? savedRange.start : preview ? body.length : body.selectionStart));
        const end = Math.max(start, Math.min(body.length, savedRange ? savedRange.end : preview ? body.length : body.selectionEnd));
        const selected = body.text.slice(start, end);
        let fenceLength = 3;
        for (const run of selected.match(/`+/g) || [])
            fenceLength = Math.max(fenceLength, run.length + 1);
        const fence = "`".repeat(fenceLength);
        const prefix = (start > 0 && body.text[start - 1] !== "\n" ? "\n" : "") + fence + language + "\n";
        const block = prefix + selected + "\n" + fence + "\n";
        if (body.length - (end - start) + block.length > maxBodyLength) {
            rejectOverflow();
            return false;
        }
        preview = false;
        // Keep autosave from observing a half-completed replace-selection operation.
        loading = true;
        body.remove(start, end);
        body.insert(start, block);
        loading = false;
        save();
        body.cursorPosition = start + prefix.length;
        body.forceActiveFocus();
        codeSelection = null;
        return true;
    }
    Shortcut {
        sequence: "Ctrl+Shift+P"
        enabled: editor.visible && !!editor.note.id
        onActivated: editor.preview = !editor.preview
    }
    Shortcut {
        sequence: "Ctrl+Shift+K"
        enabled: editor.visible && !!editor.note.id && !editor.note.deleted && service.writable
        onActivated: editor.insertCode("text")
    }
    function remaining() {
        const sec = Math.max(0, Math.ceil((Number(note.deadline || 0) - service.now) / 1000));
        return Math.floor(sec / 3600).toString().padStart(2, "0") + ":" + Math.floor(sec / 60 % 60).toString().padStart(2, "0") + ":" + (sec % 60).toString().padStart(2, "0");
    }
    function startTimer() {
        Qt.inputMethod.commit();
        if ((duration.currentIndex === 4 && !minutes.commitInput()) || !repeats.commitInput())
            return;
        if (!service.start(noteId, duration.currentIndex === 4 ? minutes.value : [5, 15, 25, 45][duration.currentIndex], repeats.value))
            notify("无法保存计时设置，已保留原来的计时状态。");
        else
            feedback = "";
    }
    GlassPanel {
        anchors.fill: parent
        anchors.margins: 16
        radius: 22
        topTint: "#28ffffff"
        bottomTint: "#18ffffff"
        z: -1
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: editor.compact ? 18 : 32
        spacing: editor.compact ? 10 : 16
        RowLayout {
            Layout.fillWidth: true
            GlassButton {
                visible: editor.compact
                text: "‹ 笔记列表"
                onClicked: editor.backRequested()
            }
            Text {
                text: editor.note.deleted ? "回收站" : "我的笔记"
                font.pixelSize: 12
                color: editor.colors.mutedText
                Layout.fillWidth: true
            }
            GlassButton {
                visible: !!editor.note.id
                objectName: "transferNoteButton"
                text: editor.note.deleted ? "还原" : "移入回收站"
                disabled: !service.writable
                onClicked: {
                    editor.transferRequested(!!editor.note.deleted);
                }
            }
            GlassButton {
                objectName: "purgeNoteButton"
                visible: !!editor.note.id && !!editor.note.deleted
                text: "彻底删除"
                textColor: editor.darkBackdrop ? "#edbdb2" : "#9b5b51"
                disabled: !service.writable
                onClicked: editor.purgeRequested()
            }
        }
        FluTextBox {
            id: titleField
            background: GlassPanel {
                radius: 10
                topTint: "#70ffffff"
                bottomTint: "#22ffffff"
                border.color: titleField.activeFocus ? editor.colors.focusOutline : editor.colors.outline
            }
            objectName: "noteTitle"
            Layout.fillWidth: true
            implicitHeight: 48
            font.pixelSize: 22
            maximumLength: 200
            cleanEnabled: false
            placeholderText: "笔记标题"
            disabled: !editor.note.id || editor.note.deleted || !service.writable
            onTextEdited: editor.save()
        }
        RowLayout {
            Layout.fillWidth: true
            Text {
                text: editor.note.id ? editor.note.updated + " · " + body.length + " 字 · Markdown" : "新建一条笔记开始记录"
                color: editor.colors.mutedText
                font.pixelSize: 11
                Layout.fillWidth: true
                elide: Text.ElideRight
            }
            GlassButton {
                objectName: "insertCodeButton"
                text: "插入代码块"
                disabled: !editor.note.id || editor.note.deleted || !service.writable
                onClicked: editor.openCodeMenu()
                Menu {
                    id: codeMenu
                    objectName: "codeLanguageMenu"
                    popupType: Popup.Item
                    width: 180
                    padding: 6
                    background: GlassPanel {
                        radius: 12
                        topTint: "#e6fafbfc"
                        bottomTint: "#ccf0f1f3"
                    }
                    y: parent.height
                    GlassMenuItem {
                        objectName: "insertCode_bash"
                        text: "Git / Shell"
                        onTriggered: editor.insertCodeAt("bash", editor.codeSelection)
                    }
                    GlassMenuItem {
                        objectName: "insertCode_cpp"
                        text: "C++"
                        onTriggered: editor.insertCodeAt("cpp", editor.codeSelection)
                    }
                    GlassMenuItem {
                        objectName: "insertCode_powershell"
                        text: "PowerShell"
                        onTriggered: editor.insertCodeAt("powershell", editor.codeSelection)
                    }
                    GlassMenuItem {
                        objectName: "insertCode_text"
                        text: "普通代码"
                        onTriggered: editor.insertCodeAt("text", editor.codeSelection)
                    }
                }
            }
            GlassButton {
                objectName: "togglePreview"
                text: preview ? "编辑" : "预览"
                disabled: !editor.note.id
                onClicked: editor.preview = !editor.preview
            }
        }
        ScrollView {
            id: scroll
            visible: !editor.preview
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            FluMultilineTextBox {
                id: body
                background: GlassPanel {
                    radius: 12
                    topTint: "#35ffffff"
                    bottomTint: "#58f3f4f5"
                    border.color: body.activeFocus ? editor.colors.focusOutline : editor.colors.outline
                }
                objectName: "noteBody"
                width: scroll.availableWidth
                height: Math.max(scroll.height, contentHeight + 24)
                placeholderText: "从一句话开始…"
                font.pixelSize: 15
                textFormat: TextEdit.PlainText
                selectByMouse: true
                disabled: !editor.note.id || editor.note.deleted || !service.writable
                onTextChanged: {
                    if (editor.loading)
                        return;
                    if (length > editor.maxBodyLength) {
                        // Undo may group this edit with earlier keystrokes. The last accepted
                        // body in memory is authoritative even before autosave has run.
                        const original = editor.note.body || "";
                        const position = Math.max(0, cursorPosition - (length - original.length));
                        editor.loading = true;
                        if (canUndo)
                            undo();
                        if (text !== original) {
                            text = original;
                            cursorPosition = Math.min(position, length);
                        }
                        editor.loading = false;
                        editor.rejectOverflow();
                        return;
                    }
                    editor.feedback = "";
                    editor.save();
                }
            }
        }
        ScrollView {
            id: previewScroll
            background: GlassPanel {
                radius: 12
                topTint: "#35ffffff"
                bottomTint: "#28ffffff"
            }
            visible: editor.preview
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            TextEdit {
                objectName: "markdownPreview"
                width: previewScroll.availableWidth
                readOnly: true
                selectByMouse: true
                textFormat: TextEdit.RichText
                wrapMode: TextEdit.Wrap
                font.pixelSize: 15
                color: editor.colors.text
                text: editor.preview ? formatter.render(body.text) : ""
                padding: 10
            }
        }
        GlassPanel {
            id: timerPanel
            objectName: "timerPanel"
            visible: !!editor.note.id && !editor.note.deleted
            Layout.fillWidth: true
            implicitHeight: editor.compact ? 204 : 196
            radius: 12
            topTint: editor.note.notified ? "#f5fff0e8" : "#42ffffff"
            bottomTint: editor.note.notified ? "#d9ffe9e0" : "#28eef0f3"
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 10
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: editor.note.notified ? "倒计时结束" : editor.note.deadline > 0 ? editor.remaining() : "专注倒计时"
                        font.pixelSize: 20
                        font.bold: true
                        color: editor.colors.text
                        Layout.fillWidth: true
                    }
                    GlassButton {
                        objectName: "stopTimerButton"
                        visible: editor.note.deadline > 0
                        text: editor.note.notified ? "知道了" : "取消计时"
                        onClicked: {
                            if (!service.stop(noteId))
                                editor.notify("无法保存操作，已保留原来的计时状态。");
                            else
                                editor.feedback = "";
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    GlassCombo {
                        id: duration
                        objectName: "timerDuration"
                        Layout.fillWidth: true
                        model: ["5 分钟", "15 分钟", "25 分钟", "45 分钟", "自定义"]
                        currentIndex: 2
                    }
                    GlassNumber {
                        id: minutes
                        objectName: "timerMinutes"
                        valueLabel: "专注分钟"
                        visible: duration.currentIndex === 4
                        from: 1
                        to: 10080
                        value: 25
                        editable: true
                        implicitWidth: 120
                    }
                    GlassAction {
                        objectName: "startTimerButton"
                        text: editor.note.deadline > 0 && !editor.note.notified ? "重新计时" : "开始"
                        disabled: !editor.note.id || editor.note.deleted || !service.writable
                        onClicked: editor.startTimer()
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: "计时次数"
                        color: editor.colors.mutedText
                        font.pixelSize: 12
                    }
                    GlassNumber {
                        id: repeats
                        valueLabel: "计时次数"
                        objectName: "timerRepeats"
                        from: 1
                        to: 100
                        value: 1
                        editable: true
                        implicitWidth: 110
                    }
                    Text {
                        text: editor.note.deadline > 0 ? "已完成 " + editor.note.completedCycles + " / " + editor.note.totalCycles + " 次" : "次（包含首次）"
                        color: editor.colors.mutedText
                        font.pixelSize: 12
                        Layout.fillWidth: true
                    }
                }
                Text {
                    text: "关闭窗口可驻留托盘继续计时；完全退出后，下次启动补查。"
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: editor.colors.mutedText
                    font.pixelSize: 11
                }
            }
        }
    }
}
