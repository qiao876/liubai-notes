import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import FluentUI 1.0
import "components"

ApplicationWindow {
    id: app
    readonly property QtObject colors: WhitePalette {}
    required property var formatter
    required property var service
    required property var materials
    property var desktopActions: null
    property var materialRuntime: null
    readonly property string materialMode: materialRuntime ? materialRuntime.effectiveMode : materials.mode
    required property bool demo
    required property bool resident
    property string selectedId: ""
    property var selectedIds: []
    property string anchorId: ""
    property var pendingPurgeIds: []
    property bool trash: false
    property bool mobileEditor: false
    required property var windowController
    readonly property bool windowMaximized: windowController.maximized
    function minimizeWindow() {
        windowController.minimize();
    }
    function restoreWindow() {
        windowController.restore();
    }
    function toggleMaximized() {
        windowController.toggleMaximized();
    }
    property string query: ""
    property string tagFilter: ""
    readonly property var availableTags: {
        const tags = new Map();
        for (const note of service.notes) {
            if (note.deleted !== trash)
                continue;
            for (const tag of note.tags)
                tags.set(tag.toLowerCase(), tag);
        }
        return Array.from(tags.values()).sort((a, b) => a.localeCompare(b));
    }
    function revealSelection() {
        const index = visibleNotes.findIndex(n => n.id === selectedId);
        if (index >= 0)
            noteList.positionViewAtIndex(index, ListView.Contain);
    }
    onVisibleNotesChanged: {
        if (service.sortMode !== "created" && selectedId)
            Qt.callLater(app.revealSelection);
    }
    function resetAfterRestore() {
        trash = false;
        tagFilter = "";
        query = "";
        mobileEditor = false;
        resetScope();
    }
    property bool narrow: width < 900
    property string pendingPurgeId: ""
    property string pendingPurgeTitle: ""
    width: Math.min(1180, Screen.desktopAvailableWidth * 0.9)
    height: Math.min(820, Screen.desktopAvailableHeight * 0.9)
    minimumWidth: 720
    minimumHeight: 520
    visible: true
    title: "留白笔记"
    color: "transparent"
    flags: Qt.Window | Qt.FramelessWindowHint
    font.family: "Microsoft YaHei UI"
    font.pixelSize: 14
    onClosing: function (event) {
        if (!service.flushForExit()) {
            event.accepted = false;
            return;
        }
        if (resident) {
            event.accepted = false;
            windowController.hideWindow();
        }
    }
    function select(id) {
        selectedIds = id ? [id] : [];
        anchorId = id;
        selectedId = id;
        editor.load();
        mobileEditor = true;
    }
    // Keep selected rows visible while their titles or bodies are being edited.
    // Changing the query or folder clears this exception in resetScope().
    readonly property var visibleNotes: filteredNotes()
    function filteredNotes() {
        const q = query.toLowerCase();
        const keep = q ? new Set(selectedIds) : null;
        const tag = tagFilter.toLowerCase();
        return service.notes.filter(n => {
            if (n.deleted !== trash || (tag && !n.tags.some(t => t.toLowerCase() === tag)))
                return false;
            return !q || keep.has(n.id) || (n.title + "\n" + n.body).toLowerCase().includes(q);
        });
    }
    function actionIds() {
        const visible = new Set(visibleNotes.map(n => n.id));
        return selectedIds.includes(selectedId) && selectedIds.every(id => visible.has(id)) ? selectedIds.slice() : [];
    }
    function ensureSelection(index) {
        // Scope change handlers can run before the list binding has been reevaluated.
        const notes = filteredNotes(), visible = notes.map(n => n.id);
        selectedIds = selectedIds.filter(id => visible.includes(id));
        if (selectedIds.includes(selectedId))
            return;
        const wasOpen = mobileEditor;
        if (selectedIds.length) {
            selectedId = selectedIds[0];
            editor.load();
        } else if (notes.length)
            select(notes[Math.max(0, Math.min(index || 0, notes.length - 1))].id);
        else {
            selectedId = "";
            selectedIds = [];
            anchorId = "";
            editor.load();
        }
        mobileEditor = notes.length ? wasOpen : false;
    }
    function resetScope() {
        const wasOpen = mobileEditor;
        selectedIds = [];
        ensureSelection(0);
        mobileEditor = selectedId !== "" && wasOpen;
        noteList.positionViewAtBeginning();
    }
    onTrashChanged: {
        tagFilter = "";
        resetScope();
    }
    onTagFilterChanged: resetScope()
    Connections {
        target: app.service
        function onSortChanged() {
            Qt.callLater(app.revealSelection);
        }
    }
    onQueryChanged: resetScope()
    function clickNote(id, modifiers) {
        const visible = visibleNotes.map(n => n.id);
        const control = (modifiers & Qt.ControlModifier) !== 0, shift = (modifiers & Qt.ShiftModifier) !== 0;
        if (!control && !shift) {
            select(id);
            return;
        }
        let ids = actionIds();
        if (shift) {
            const anchor = visible.includes(anchorId) ? anchorId : id;
            anchorId = anchor;
            const first = visible.indexOf(anchor), last = visible.indexOf(id);
            const range = visible.slice(Math.min(first, last), Math.max(first, last) + 1);
            ids = control ? Array.from(new Set(ids.concat(range))) : range;
        } else {
            ids = ids.includes(id) ? ids.filter(value => value !== id) : ids.concat([id]);
            anchorId = id;
        }
        selectedIds = ids;
        selectedId = ids.includes(id) ? id : ids.length ? ids[ids.length - 1] : "";
        editor.load();
        mobileEditor = false;
    }
    function selectAll() {
        selectedIds = visibleNotes.map(n => n.id);
        selectedId = selectedIds.includes(selectedId) ? selectedId : selectedIds[0] || "";
        anchorId = selectedId;
        editor.load();
        mobileEditor = false;
        noteList.forceActiveFocus();
    }
    function clearSelection() {
        selectedIds = [];
        selectedId = "";
        anchorId = "";
        editor.load();
        mobileEditor = false;
    }
    function transferNote(restore) {
        const ids = actionIds(), index = visibleNotes.findIndex(n => ids.includes(n.id));
        if (service.applyBatch(ids, restore ? "restore" : "remove"))
            ensureSelection(index);
    }
    function smoke() {
        add();
        if (!editor.smoke())
            return false;
        const original = selectedId;
        add();
        const other = selectedId;
        transferNote(false);
        if (selectedId !== original)
            return false;
        trash = true;
        if (selectedId !== other || editor.timerVisible())
            return false;
        transferNote(true);
        if (selectedId !== "")
            return false;
        trash = false;
        if (selectedId !== other)
            return false;
        select(original);
        add();
        const discarded = selectedId;
        transferNote(false);
        add();
        const adjacent = selectedId;
        transferNote(false);
        trash = true;
        select(discarded);
        requestPurge();
        if (!purgeDialog.visible || pendingPurgeId !== discarded)
            return false;
        purgeDialog.reject();
        if (!service.get(discarded).id)
            return false;
        requestPurge();
        purgeDialog.accept();
        if (service.get(discarded).id || selectedId !== adjacent)
            return false;
        requestPurge();
        purgeDialog.accept();
        if (service.get(adjacent).id || selectedId !== "")
            return false;
        trash = false;
        select(original);
        add();
        const batchA = selectedId;
        add();
        const batchB = selectedId;
        clickNote(batchA, Qt.NoModifier);
        clickNote(batchB, Qt.ControlModifier);
        if (selectedIds.length !== 2)
            return false;
        transferNote(false);
        trash = true;
        selectAll();
        if (selectedIds.length !== 2)
            return false;
        transferNote(true);
        if (selectedId !== "")
            return false;
        trash = false;
        clickNote(batchA, Qt.NoModifier);
        clickNote(batchB, Qt.ControlModifier);
        transferNote(false);
        trash = true;
        selectAll();
        requestPurge();
        if (pendingPurgeIds.length !== 2)
            return false;
        purgeDialog.reject();
        if (!service.get(batchA).id || !service.get(batchB).id)
            return false;
        requestPurge();
        purgeDialog.accept();
        if (service.get(batchA).id || service.get(batchB).id || selectedId !== "")
            return false;
        trash = false;
        select(original);
        selectAll();
        editor.preview = true;
        return true;
    }
    function requestPurge() {
        const ids = actionIds();
        if (!ids.length || ids.some(id => !service.get(id).deleted))
            return;
        pendingPurgeIds = ids.slice();
        pendingPurgeId = ids[0];
        pendingPurgeTitle = service.get(ids[0]).title || "未命名笔记";
        purgeDialog.open();
    }
    function confirmPurge() {
        const index = visibleNotes.findIndex(n => pendingPurgeIds.includes(n.id));
        if (service.applyBatch(pendingPurgeIds, "purge"))
            ensureSelection(index);
    }
    function add() {
        const id = service.create();
        if (id) {
            trash = false;
            tagFilter = "";
            query = "";
            select(id);
            Qt.callLater(app.revealSelection);
        }
    }
    function quickNote() {
        if (purgeDialog.visible || editor.dialogOpen || management.dialogOpen || !service.writable)
            return;
        add();
        editor.focusBody();
    }
    function openReminder(ids) {
        if (purgeDialog.visible)
            return;
        for (const id of ids) {
            const target = service.get(id);
            if (!target.id || target.deleted || !target.deadline || !target.completedCycles)
                continue;
            trash = false;
            tagFilter = "";
            query = "";
            select(id);
            noteList.positionViewAtIndex(visibleNotes.findIndex(n => n.id === id), ListView.Contain);
            return;
        }
    }
    Shortcut {
        sequence: "Ctrl+A"
        enabled: noteList.activeFocus && !purgeDialog.visible
        onActivated: app.selectAll()
    }
    Shortcut {
        enabled: !purgeDialog.visible
        sequence: "Ctrl+N"
        onActivated: app.add()
    }
    Shortcut {
        sequence: "Ctrl+F"
        onActivated: {
            app.mobileEditor = false;
            Qt.callLater(function () {
                search.forceActiveFocus();
            });
        }
    }
    Shortcut {
        sequence: "Ctrl+S"
        onActivated: service.flush()
    }
    Component.onCompleted: {
        FluApp.init(app, Qt.locale("zh_CN"));
        FluTheme.darkMode = darkBackdrop ? FluThemeType.Dark : FluThemeType.Light;
        FluTheme.primaryColor = app.colors.primary;
        FluTextStyle.Body = Qt.font({
            family: "Microsoft YaHei UI",
            pixelSize: 14
        });
        ensureSelection(0);
    }
    property bool nativeGlassActive: false
    property var desktopCapture: null
    readonly property bool fluorescent: materialMode === "fluorescent"
    property real phase: 0
    Timer {
        interval: 33
        repeat: true
        running: app.fluorescent && app.visible && app.visibility !== Window.Minimized && !!(app.desktopCapture && app.desktopCapture.available)
        onTriggered: app.phase += .033
    }
    readonly property bool darkBackdrop: {
        if (materials.theme !== "system")
            return materials.theme === "dark";
        if ((materialMode === "liquid" || fluorescent) && desktopCapture && desktopCapture.available)
            return desktopCapture.backgroundDark;
        return Application.styleHints.colorScheme === Qt.Dark;
    }
    onDarkBackdropChanged: FluTheme.darkMode = darkBackdrop ? FluThemeType.Dark : FluThemeType.Light
    property alias lensSource: captureFrame
    property point lensPointer: Qt.point(width * .4, 40)
    property point lensDrift: Qt.point(0, 0)
    property real lensPressure: 0
    Behavior on lensPressure {
        NumberAnimation {
            duration: 180
            easing.type: Easing.OutCubic
        }
    }
    Behavior on lensDrift {
        PropertyAnimation {
            duration: 160
        }
    }
    Image {
        id: captureFrame
        visible: false
        cache: false
        source: app.desktopCapture && app.desktopCapture.available ? "image://desktopLens/" + app.desktopCapture.revision : ""
    }
    HoverHandler {
        onPointChanged: {
            app.lensDrift = Qt.point((point.position.x - app.lensPointer.x) * .25, (point.position.y - app.lensPointer.y) * .25);
            app.lensPointer = point.position;
        }
    }
    Timer {
        interval: 60
        repeat: true
        running: Math.abs(app.lensDrift.x) + Math.abs(app.lensDrift.y) > .1
        onTriggered: app.lensDrift = Qt.point(app.lensDrift.x * .5, app.lensDrift.y * .5)
    }
    GlassPanel {
        windowSurface: true
        anchors.fill: parent
        radius: app.windowMaximized ? 0 : 20
        border.color: app.darkBackdrop ? app.colors.outline : "#ced7e3"
    }
    GlassTitleBar {
        id: glassTitle
        anchors {
            left: parent.left
            right: parent.right
            top: parent.top
        }
        window: app
    }
    WindowResizeHandles {
        anchors.fill: parent
        window: app
        z: 20
    }
    RowLayout {
        anchors {
            left: parent.left
            right: parent.right
            top: glassTitle.bottom
            bottom: parent.bottom
        }
        spacing: 0
        GlassPanel {
            radius: 0
            bottomLeftRadius: app.windowMaximized ? 0 : 20
            bottomRightRadius: app.narrow && !app.windowMaximized ? 20 : 0
            topTint: app.colors.canvas
            bottomTint: topTint
            glassOpacity: app.fluorescent ? (app.darkBackdrop ? .35 : .29) : .62
            visible: !app.narrow || !app.mobileEditor
            Layout.preferredWidth: app.narrow ? app.width : Math.min(360, app.width * 0.31)
            Layout.fillHeight: true

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 18
                anchors.bottomMargin: 14
                spacing: 12
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: "留白"
                        font.pixelSize: 26
                        font.bold: true
                        color: app.colors.text
                        Layout.fillWidth: true
                    }
                    GlassButton {
                        objectName: "materialButton"
                        text: "材质 ▾"
                        horizontalPadding: 8
                        onClicked: materialMenu.open()
                        Menu {
                            id: materialMenu
                            objectName: "materialMenu"
                            popupType: Popup.Item
                            width: 190
                            padding: 6
                            y: parent.height + 4
                            ButtonGroup { id: materialGroup }
                            ButtonGroup { id: themeGroup }
                            background: GlassPanel {
                                radius: 12
                                glassOpacity: .97
                                topTint: app.colors.popupTop
                                bottomTint: app.colors.popupBottom
                            }
                            GlassMenuItem {
                                checked: app.materialMode === "porcelain"
                                objectName: "material_porcelain"
                                text: "白瓷"
                                checkable: true
                                ButtonGroup.group: materialGroup
                                onTriggered: materials.setMode("porcelain")
                            }
                            GlassMenuItem {
                                checked: app.materialMode === "frost"
                                objectName: "material_frost"
                                text: "柔雾玻璃"
                                checkable: true
                                ButtonGroup.group: materialGroup
                                onTriggered: materials.setMode("frost")
                            }
                            GlassMenuItem {
                                checked: app.materialMode === "liquid"
                                objectName: "material_liquid"
                                text: "液态玻璃"
                                checkable: true
                                ButtonGroup.group: materialGroup
                                onTriggered: materials.setMode("liquid")
                            }
                            GlassMenuItem {
                                checked: app.materialMode === "fluorescent"
                                objectName: "material_fluorescent"
                                text: "荧光流体"
                                checkable: true
                                ButtonGroup.group: materialGroup
                                onTriggered: materials.setMode("fluorescent")
                            }
                            MenuSeparator {}
                            Repeater {
                                model: [
                                    {
                                        label: "跟随系统",
                                        mode: "system"
                                    },
                                    {
                                        label: "浅色模式",
                                        mode: "light"
                                    },
                                    {
                                        label: "深色模式",
                                        mode: "dark"
                                    }
                                ]
                                delegate: GlassMenuItem {
                                    required property var modelData
                                    objectName: "theme_" + modelData.mode
                                    text: modelData.label
                                    checkable: true
                                    checked: materials.theme === modelData.mode
                                    ButtonGroup.group: themeGroup
                                    onTriggered: materials.setTheme(modelData.mode)
                                }
                            }
                        }
                    }
                    GlassAction {
                        objectName: "addNoteButton"
                        text: "添加新笔记"
                        disabled: !service.writable
                        onClicked: app.add()
                    }
                }
                FluTextBox {
                    id: search
                    placeholderFocusColor: app.colors.mutedText
                    placeholderNormalColor: app.colors.mutedText
                    selectionColor: app.colors.textSelection
                    background: GlassPanel {
                        radius: 10
                        glassOpacity: .94
                        border.color: search.activeFocus ? app.colors.focusOutline : app.colors.outline
                    }
                    Layout.fillWidth: true
                    text: app.query
                    placeholderText: "搜索标题或正文 · Ctrl+F"
                    onTextEdited: app.query = text
                }
                RowLayout {
                    GlassButton {
                        horizontalPadding: 8
                        text: "全部笔记"
                        accent: !app.trash
                        onClicked: app.trash = false
                    }
                    GlassButton {
                        horizontalPadding: 8
                        text: "回收站"
                        accent: app.trash
                        onClicked: app.trash = true
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                    NoteManagement {
                        id: management
                        service: app.service
                        demo: app.demo
                        desktopActions: app.desktopActions
                        onRestored: app.resetAfterRestore()
                    }
                }
                GlassButton {
                    id: tagButton
                    objectName: "tagFilterButton"
                    Layout.fillWidth: true
                    visible: app.availableTags.length > 0 || app.tagFilter !== ""
                    accent: app.tagFilter !== ""
                    text: app.tagFilter ? "标签 · " + app.tagFilter + " ▾" : "全部标签 ▾"
                    contentItem: Text {
                        text: tagButton.text
                        color: tagButton.textColor
                        font: tagButton.font
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignLeft
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: tagsPopup.open()
                    Popup {
                        id: tagsPopup
                        width: tagButton.width
                        y: tagButton.height + 4
                        padding: 6
                        modal: true
                        height: Math.min(230, 12 + tagList.count * 34)
                        background: GlassPanel {
                            glassOpacity: .97
                            radius: 12
                        }
                        contentItem: ListView {
                            id: tagList
                            clip: true
                            model: ["", ...app.availableTags]
                            ScrollBar.vertical: ScrollBar {}
                            delegate: GlassMenuItem {
                                required property string modelData
                                objectName: "tagOption_" + modelData
                                width: tagList.width
                                text: modelData || "全部标签"
                                checkable: true
                                checked: app.tagFilter.toLowerCase() === modelData.toLowerCase()
                                onTriggered: {
                                    app.tagFilter = modelData;
                                    tagsPopup.close();
                                }
                            }
                        }
                    }
                }
                ListView {
                    id: noteList
                    objectName: "notesList"
                    focus: true
                    Keys.onEscapePressed: app.clearSelection()
                    Keys.onReturnPressed: if (app.selectedId)
                        app.mobileEditor = true
                    Keys.onEnterPressed: if (app.selectedId)
                        app.mobileEditor = true
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 8
                    // An edit or autosave changes row contents, not the list model or its scroll position.
                    model: app.visibleNotes.length
                    ScrollBar.vertical: ScrollBar {}
                    delegate: GlassPanel {
                        required property int index
                        readonly property var entry: app.visibleNotes[index] || ({})
                        objectName: "noteRow_" + entry.id
                        width: noteList.width
                        height: 91
                        radius: 10
                        topTint: app.selectedIds.includes(entry.id) ? app.colors.selectionTop : app.colors.panelTop
                        bottomTint: app.selectedIds.includes(entry.id) ? app.colors.selectionBottom : app.colors.panelBottom
                        glassOpacity: app.fluorescent ? .62 : .83
                        border.width: app.selectedId === entry.id && app.selectedIds.length > 1 ? 2 : 1
                        border.color: app.selectedIds.includes(entry.id) ? app.colors.selectedOutline : app.colors.outline
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 11
                            spacing: 6
                            Text {
                                font.pixelSize: 14
                                text: (entry.pinned && !app.trash ? "置顶 · " : "") + (entry.title || "未命名笔记")
                                textFormat: Text.PlainText
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                font.bold: true
                                color: app.colors.text
                            }
                            Text {
                                text: (entry.body || "").slice(0, 256).replace(/\n/g, " ") || "还没有正文"
                                textFormat: Text.PlainText
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                color: app.colors.mutedText
                                font.pixelSize: 12
                            }
                            Text {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                text: entry.pausedMs > 0 ? "已暂停 · 第 " + (entry.completedCycles + 1) + "/" + entry.totalCycles + " 次" : entry.notified ? "● 倒计时已结束" : entry.deadline > 0 ? "◷ 第 " + (entry.completedCycles + 1) + "/" + entry.totalCycles + " 次计时中" : (entry.updated || "") + (entry.tags && entry.tags.length ? " · " + entry.tags.join(" · ") : "")
                                color: entry.notified ? (app.darkBackdrop ? "#e9bea5" : "#9a6b47") : app.colors.mutedText
                                font.pixelSize: 11
                            }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: function (mouse) {
                                app.clickNote(parent.entry.id, mouse.modifiers);
                                noteList.forceActiveFocus();
                            }
                        }
                    }
                    Text {
                        objectName: "emptyListMessage"
                        anchors.centerIn: parent
                        visible: noteList.count === 0
                        text: !service.writable ? "无法读取笔记" : app.query || app.tagFilter ? "没有匹配的笔记" : app.trash ? "回收站是空的" : "还没有笔记，写下第一句话吧。"
                        color: app.colors.mutedText
                        font.pixelSize: 12
                    }
                }
                Text {
                    objectName: "saveStatus"
                    text: app.demo ? "示例笔记 · 关闭后清空" : !service.writable ? "只读 · 已停止写入" : service.error ? (service.dirty ? "保存失败 · Ctrl+S 重试" : "操作失败 · 更改未生效") : service.dirty ? "正在保存…" : "已自动保存 · 本机存储"
                    color: app.colors.mutedText
                    font.pixelSize: 11
                }
            }
        }
        NoteEditor {
            id: editor
            visible: !app.narrow || app.mobileEditor
            Layout.fillWidth: true
            Layout.fillHeight: true
            service: app.service
            formatter: app.formatter
            noteId: app.selectedId
            compact: app.narrow
            onBackRequested: app.mobileEditor = false
            onImported: id => {
                app.trash = false;
                app.query = "";
                app.tagFilter = "";
                app.select(id);
                Qt.callLater(app.revealSelection);
            }
            onMetadataChanged: {
                app.ensureSelection(0);
                Qt.callLater(app.revealSelection);
            }
            onPurgeRequested: app.requestPurge()
            onTransferRequested: function (restore) {
                app.transferNote(restore);
            }
        }
    }
    Dialog {
        id: purgeDialog
        background: GlassPanel {
            radius: 16
            glassOpacity: .97
        }
        objectName: "purgeConfirmation"
        anchors.centerIn: parent
        width: Math.min(440, app.width - 40)
        modal: true
        title: "彻底删除笔记"
        closePolicy: Popup.CloseOnEscape
        onAccepted: app.confirmPurge()
        onClosed: {
            app.pendingPurgeIds = [];
            app.pendingPurgeId = "";
            app.pendingPurgeTitle = "";
        }
        contentItem: ColumnLayout {
            spacing: 20
            Label {
                color: app.colors.text
                Layout.fillWidth: true
                text: (app.pendingPurgeIds.length > 1 ? "确定彻底删除选中的 " + app.pendingPurgeIds.length + " 条笔记？" : "确定彻底删除“" + app.pendingPurgeTitle + "”？") + "\n删除后无法从回收站还原。"
                textFormat: Text.PlainText
                wrapMode: Text.WordWrap
            }
            RowLayout {
                Layout.fillWidth: true
                Item {
                    Layout.fillWidth: true
                }
                GlassButton {
                    text: "取消"
                    onClicked: purgeDialog.reject()
                }
                GlassAction {
                    objectName: "confirmPurgeButton"
                    text: "彻底删除"
                    danger: true
                    onClicked: purgeDialog.accept()
                }
            }
        }
    }
    Rectangle {
        visible: errorText.text !== ""
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        height: errorText.implicitHeight + 24
        color: "#fff0e8"
        Text {
            id: errorText
            objectName: "errorMessage"
            anchors {
                fill: parent
                margins: 12
            }
            readonly property string saveError: service.error && service.dirty ? "草稿尚未保存，排除故障后按 Ctrl+S 重试。" + service.error : service.error
            text: [editor.feedback, saveError, materials.error, materialRuntime ? materialRuntime.error : ""].filter(value => value !== "").join("\n")
            textFormat: Text.PlainText
            wrapMode: Text.WordWrap
            color: "#9b5b51"
        }
    }
}
