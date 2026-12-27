import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs as Files

GlassButton {
    id: management
    objectName: "managementButton"
    required property var service
    required property bool demo
    property var desktopActions: null
    readonly property bool dialogOpen: menu.visible || confirmation.visible || messageDialog.visible || saveDialog.visible || openDialog.visible
    property bool updateAvailable: false
    Connections {
        target: management.desktopActions
        function onUpdateResult(message, available) {
            management.showMessage(message, available);
        }
    }
    signal restored
    property string message: ""
    text: "管理 ▾"
    horizontalPadding: 8
    onClicked: menu.open()
    function showMessage(text, available = false) {
        updateAvailable = available;
        message = text;
        messageDialog.open();
    }
    function setSort(mode) {
        if (!service.setSortMode(mode))
            showMessage("排序设置保存失败，请检查数据目录的写入权限。");
    }
    function prepare(url) {
        const count = service.prepareRestore(url);
        if (count < 0) {
            showMessage("无法读取备份。请检查文件是否存在，或选择其他有效备份。");
            return;
        }
        confirmation.count = count;
        confirmation.open();
    }
    Menu {
        id: menu
        objectName: "managementMenu"
        popupType: Popup.Item
        width: 244
        padding: 6
        y: parent.height + 4
        bottomMargin: 8
        background: GlassPanel {
            radius: 12
            glassOpacity: .97
        }
        Repeater {
            model: [
                {
                    label: "按新建时间排序",
                    mode: "created"
                },
                {
                    label: "按修改时间排序",
                    mode: "updated"
                },
                {
                    label: "按标题排序",
                    mode: "title"
                }
            ]
            delegate: GlassMenuItem {
                required property var modelData
                objectName: "sort_" + modelData.mode
                text: modelData.label
                checkable: true
                checked: management.service.sortMode === modelData.mode
                onTriggered: management.setSort(modelData.mode)
            }
        }
        MenuSeparator {}
        GlassMenuItem {
            objectName: "exportBackup"
            text: "导出全部笔记…"
            enabled: !management.demo && management.service.writable
            onTriggered: saveDialog.open()
        }
        GlassMenuItem {
            objectName: "restoreLastBackup"
            text: "恢复上次自动备份…"
            enabled: !management.demo
            onTriggered: management.prepare(management.service.rollingBackup)
        }
        GlassMenuItem {
            objectName: "restoreBackup"
            text: "选择备份文件恢复…"
            enabled: !management.demo
            onTriggered: openDialog.open()
        }
        MenuSeparator {
            visible: !!management.desktopActions
        }
        GlassMenuItem {
            visible: !!management.desktopActions
            objectName: "globalShortcuts"
            text: "全局快捷键 · Ctrl+Alt+L / N"
            checkable: true
            checked: !!management.desktopActions && management.desktopActions.shortcuts
            onTriggered: {
                if (!management.desktopActions.setShortcuts(checked)) {
                    checked = management.desktopActions.shortcuts;
                    management.showMessage("快捷键被占用或设置无法保存，请检查后重试。");
                } else if (checked) {
                    management.showMessage("Ctrl+Alt+L 打开窗口，Ctrl+Alt+N 新建笔记。");
                }
            }
        }
        GlassMenuItem {
            visible: !!management.desktopActions
            objectName: "checkUpdates"
            text: management.desktopActions && management.desktopActions.checking ? "正在检查…" : "检查更新"
            enabled: !!management.desktopActions && !management.desktopActions.checking
            onTriggered: management.desktopActions.checkUpdates()
        }
    }
    Files.FileDialog {
        id: saveDialog
        title: "导出笔记备份"
        fileMode: Files.FileDialog.SaveFile
        nameFilters: ["笔记备份 (*.json)"]
        defaultSuffix: "json"
        onAccepted: management.showMessage(management.service.exportBackup(selectedFile) ? "已导出全部笔记和回收站内容。" : "导出失败，请选择可写目录和未使用的 .json 文件名。")
    }
    Files.FileDialog {
        id: openDialog
        title: "选择笔记备份"
        nameFilters: ["笔记备份 (*.json *.bak)", "全部文件 (*)"]
        onAccepted: management.prepare(selectedFile)
    }
    Dialog {
        id: confirmation
        objectName: "restoreConfirmation"
        property int count: 0
        title: "恢复笔记"
        anchors.centerIn: Overlay.overlay
        width: 440
        modal: true
        closePolicy: Popup.CloseOnEscape
        background: GlassPanel {
            radius: 16
            glassOpacity: .97
        }
        onRejected: management.service.cancelRestore()
        onAccepted: {
            if (management.service.confirmRestore()) {
                management.restored();
                management.showMessage("已恢复 " + count + " 条笔记。恢复前的副本保存在 data/history。");
            } else {
                management.showMessage("恢复失败，当前笔记已保留。请检查文件和目录权限。");
            }
        }
        contentItem: ColumnLayout {
            spacing: 16
            Text {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: management.colors.text
                text: "备份包含 " + confirmation.count + " 条笔记（含回收站）。恢复会替换当前全部笔记和计时状态，并先在 data/history 保存当前数据。"
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                GlassButton {
                    text: "取消"
                    onClicked: confirmation.reject()
                }
                GlassAction {
                    text: "确认恢复"
                    objectName: "confirmRestoreButton"
                    onClicked: confirmation.accept()
                }
            }
        }
    }
    Dialog {
        id: messageDialog
        title: "笔记管理"
        anchors.centerIn: Overlay.overlay
        width: 380
        modal: true
        background: GlassPanel {
            radius: 16
            glassOpacity: .97
        }
        contentItem: ColumnLayout {
            spacing: 16
            Text {
                Layout.fillWidth: true
                color: management.colors.text
                text: management.message
                wrapMode: Text.Wrap
            }
            GlassAction {
                visible: management.updateAvailable
                text: "打开下载页"
                Layout.alignment: Qt.AlignRight
                onClicked: {
                    management.desktopActions.openRelease();
                    messageDialog.accept();
                }
            }
            GlassButton {
                text: "知道了"
                Layout.alignment: Qt.AlignRight
                onClicked: messageDialog.accept()
            }
        }
    }
}
