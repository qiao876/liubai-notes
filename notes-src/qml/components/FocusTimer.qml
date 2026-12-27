import QtQuick
import QtQuick.Layouts

GlassPanel {
    id: timerPanel
    objectName: "timerPanel"
    required property var service
    required property var note
    signal feedback(string message)
    readonly property var presets: [5, 15, 25, 45]
    readonly property bool paused: note.pausedMs > 0
    readonly property bool active: note.deadline > 0 || paused
    readonly property bool twoRows: active || (minutes.visible && width < 540)
    visible: !!note.id && !note.deleted
    implicitHeight: twoRows ? 96 : 56
    radius: 12
    glassOpacity: fluorescent ? .48 : .87
    topTint: note.notified ? (darkBackdrop ? "#45332b" : "#fff0e8") : darkBackdrop ? "#253447" : "#f6f9fe"
    bottomTint: topTint
    readonly property bool darkBackdrop: !!(host && host.darkBackdrop)

    function load() {
        const savedMinutes = note.timerMinutes || 25;
        duration.currentIndex = presets.includes(savedMinutes) ? presets.indexOf(savedMinutes) : 4;
        minutes.value = savedMinutes;
        repeats.value = note.totalCycles || 1;
    }
    function remaining() {
        const milliseconds = paused ? note.pausedMs : Number(note.deadline || 0) - service.now;
        const sec = Math.max(0, Math.ceil(milliseconds / 1000));
        return Math.floor(sec / 3600).toString().padStart(2, "0") + ":" + Math.floor(sec / 60 % 60).toString().padStart(2, "0") + ":" + (sec % 60).toString().padStart(2, "0");
    }
    function startTimer() {
        Qt.inputMethod.commit();
        if ((duration.currentIndex === 4 && !minutes.commitInput()) || !repeats.commitInput())
            return;
        const value = duration.currentIndex === 4 ? minutes.value : presets[duration.currentIndex];
        feedback(service.start(note.id, value, repeats.value) ? "" : "无法保存计时设置，已保留原来的计时状态。");
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8
        RowLayout {
            visible: timerPanel.twoRows
            Layout.fillWidth: true
            Text {
                objectName: "timerSummary"
                text: timerPanel.note.notified ? "倒计时结束" : timerPanel.active ? timerPanel.remaining() : "专注倒计时"
                color: timerPanel.colors.text
                font.bold: true
                font.pixelSize: timerPanel.active ? 18 : 14
            }
            Text {
                Layout.fillWidth: true
                text: timerPanel.active ? "已完成 " + timerPanel.note.completedCycles + " / " + timerPanel.note.totalCycles + " 次" : ""
                font.pixelSize: 12
                color: timerPanel.colors.mutedText
            }
            GlassButton {
                objectName: "pauseTimerButton"
                visible: timerPanel.active && !timerPanel.note.notified
                text: timerPanel.paused ? "继续" : "暂停"
                accent: timerPanel.paused
                onClicked: {
                    const id = timerPanel.note.id;
                    const success = timerPanel.paused ? service.resume(id) : service.pause(id);
                    timerPanel.feedback(success ? "" : "计时状态未更新，请检查保存权限。");
                }
            }
            GlassButton {
                objectName: "stopTimerButton"
                visible: timerPanel.active
                text: timerPanel.note.notified ? "知道了" : "取消计时"
                onClicked: timerPanel.feedback(service.stop(timerPanel.note.id) ? "" : "无法保存操作，已保留原来的计时状态。")
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Text {
                visible: !timerPanel.twoRows
                text: "专注倒计时"
                font.bold: true
                font.pixelSize: 14
                color: timerPanel.colors.text
            }
            Item {
                Layout.fillWidth: true
            }
            GlassCombo {
                id: duration
                objectName: "timerDuration"
                Layout.preferredWidth: 104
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
            GlassNumber {
                id: repeats
                valueLabel: "计时次数"
                objectName: "timerRepeats"
                from: 1
                to: 100
                value: 1
                editable: true
                implicitWidth: 106
            }
            Text {
                text: "次"
                color: timerPanel.colors.mutedText
                font.pixelSize: 13
            }
            GlassAction {
                objectName: "startTimerButton"
                text: timerPanel.active && !timerPanel.note.notified ? "重新计时" : "开始"
                implicitWidth: Math.max(64, implicitContentWidth + leftPadding + rightPadding)
                disabled: !timerPanel.note.id || timerPanel.note.deleted || !service.writable
                onClicked: timerPanel.startTimer()
            }
        }
    }
}
