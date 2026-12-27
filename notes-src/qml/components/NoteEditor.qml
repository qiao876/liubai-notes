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
    signal metadataChanged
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
        timerPanel.load();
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
    function startTimer() {
        timerPanel.startTimer();
    }
    Dialog {
        id: tagDialog
        objectName: "tagDialog"
        title: "编辑标签"
        width: 420
        anchors.centerIn: Overlay.overlay
        modal: true
        closePolicy: Popup.CloseOnEscape
        background: GlassPanel {
            radius: 16
            glassOpacity: .97
        }
        function applyTags() {
            if (service.setTags(editor.noteId, tagField.text)) {
                accept();
                editor.metadataChanged();
            } else {
                tagError.visible = true;
            }
        }
        onOpened: tagError.visible = false
        contentItem: ColumnLayout {
            spacing: 12
            Text {
                text: "用逗号分隔，最多 12 个标签，每个最多 24 个字符。"
                color: editor.colors.mutedText
                font.pixelSize: 12
            }
            FluTextBox {
                id: tagField
                objectName: "tagField"
                Layout.fillWidth: true
                placeholderText: "工作，Git，C++"
                onCommit: tagDialog.applyTags()
            }
            Text {
                id: tagError
                visible: false
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: editor.colors.text
                text: service.error || "请检查标签数量和长度。"
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                GlassButton {
                    text: "取消"
                    onClicked: tagDialog.reject()
                }
                GlassAction {
                    objectName: "saveTagsButton"
                    text: "保存"
                    onClicked: tagDialog.applyTags()
                }
            }
        }
    }
    GlassPanel {
        anchors.fill: parent
        anchors.margins: 16
        radius: 16
        glassOpacity: .89
        z: -1
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 30
        spacing: 10
        RowLayout {
            Layout.fillWidth: true
            GlassButton {
                visible: editor.compact
                text: "‹ 笔记列表"
                onClicked: editor.backRequested()
            }
            Text {
                text: editor.note.tags && editor.note.tags.length ? editor.note.tags.join(" · ") : editor.note.deleted ? "回收站" : "我的笔记"
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.pixelSize: 12
                color: editor.colors.mutedText
                Layout.fillWidth: true
            }
            GlassButton {
                objectName: "pinNoteButton"
                visible: !!editor.note.id && !editor.note.deleted
                disabled: !service.writable
                accent: !!editor.note.pinned
                text: editor.note.pinned ? "取消置顶" : "置顶"
                onClicked: {
                    if (service.setPinned(editor.noteId, !editor.note.pinned))
                        editor.metadataChanged();
                }
            }
            GlassButton {
                objectName: "editTagsButton"
                visible: !!editor.note.id && !editor.note.deleted
                disabled: !service.writable
                text: "标签"
                onClicked: {
                    tagField.text = editor.note.tags.join("，");
                    tagDialog.open();
                    tagField.forceActiveFocus();
                }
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
            background: Rectangle {
                color: "transparent"
                radius: 6
                border.color: titleField.activeFocus ? editor.colors.focusOutline : "transparent"
            }
            leftPadding: 2
            font.bold: true
            selectionColor: editor.colors.textSelection
            objectName: "noteTitle"
            placeholderNormalColor: editor.colors.mutedText
            placeholderFocusColor: editor.colors.mutedText
            Layout.fillWidth: true
            implicitHeight: 40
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
                        glassOpacity: .97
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
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: body.activeFocus ? editor.colors.focusOutline : editor.colors.outline
        }
        ScrollView {
            id: scroll
            objectName: "editorBodyScroll"
            visible: !editor.preview
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            FluMultilineTextBox {
                id: body
                background: null
                leftPadding: 1
                topPadding: 0
                selectionColor: editor.colors.textSelection
                objectName: "noteBody"
                placeholderNormalColor: editor.colors.mutedText
                placeholderFocusColor: editor.colors.mutedText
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
            background: null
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
                text: editor.preview ? formatter.render(body.text, editor.darkBackdrop) : ""
                padding: 1
            }
        }
        FocusTimer {
            id: timerPanel
            Layout.fillWidth: true
            service: editor.service
            note: editor.note
            onFeedback: message => {
                if (message)
                    editor.notify(message);
                else
                    editor.feedback = "";
            }
        }
    }
}
