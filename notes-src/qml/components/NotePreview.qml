import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia

ScrollView {
    id: view
    required property var service
    required property var formatter
    required property string noteId
    required property string source
    required property bool dark
    readonly property QtObject colors: WhitePalette {}
    signal copied
    signal mediaCopied(bool ok)
    background: null
    clip: true
    contentWidth: availableWidth
    contentHeight: document.height
    property alias parts: sections
    Column {
        id: document
        width: view.availableWidth
        spacing: 10
        Repeater {
            id: sections
            model: view.visible ? view.formatter.blocks(view.source, view.dark) : []
            delegate: Item {
                id: section
                required property var modelData
                required property int index
                readonly property bool code: modelData.type === "code"
                readonly property bool media: modelData.type === "image" || modelData.type === "video"
                readonly property var field: media ? null : content
                width: document.width
                height: media ? attachment.height + 34 : content.height + (code ? 42 : 0)
                Rectangle {
                    anchors.fill: parent
                    visible: section.code
                    radius: 10
                    color: view.dark ? "#162131" : "#f0f5fc"
                }
                RowLayout {
                    visible: section.code
                    x: 10
                    y: 6
                    width: parent.width - 20
                    Text {
                        Layout.fillWidth: true
                        text: section.modelData.language || "代码"
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: view.colors.mutedText
                        font.pixelSize: 12
                    }
                    GlassButton {
                        objectName: "copyCode_" + section.index
                        text: "复制"
                        implicitHeight: 26
                        onClicked: {
                            view.formatter.copyCode(section.modelData.code);
                            view.copied();
                        }
                    }
                }
                TextEdit {
                    id: content
                    visible: !section.media
                    objectName: "markdownPreview"
                    width: parent.width
                    y: section.code ? 34 : 0
                    readOnly: true
                    persistentSelection: true
                    selectByMouse: true
                    textFormat: TextEdit.RichText
                    wrapMode: TextEdit.Wrap
                    font.pixelSize: 15
                    selectionColor: view.colors.textSelection
                    selectedTextColor: view.colors.text
                    color: view.colors.text
                    text: section.modelData.html || ""
                    padding: section.code ? 10 : 1
                }
                GlassButton {
                    objectName: "copyMedia_" + section.index
                    visible: section.media
                    anchors.right: parent.right
                    text: "复制媒体"
                    implicitHeight: 28
                    onClicked: view.mediaCopied(view.service.copyMedia(view.noteId, section.modelData.key))
                }
                Loader {
                    id: attachment
                    Keys.onPressed: event => {
                        if (event.matches(StandardKey.Copy)) {
                            event.accepted = true;
                            view.mediaCopied(view.service.copyMedia(view.noteId, section.modelData.key));
                        }
                    }
                    y: 34
                    width: parent.width
                    active: section.media
                    readonly property url file: active ? view.service.mediaUrl(view.noteId, section.modelData.key) : ""
                    sourceComponent: !file.toString() ? missing : section.modelData.type === "video" ? video : picture
                }
                Component {
                    id: missing
                    Text {
                        text: "媒体文件不可用"
                        color: view.colors.mutedText
                    }
                }
                Component {
                    id: picture
                    AnimatedImage {
                        focus: false
                        objectName: section.modelData.key.endsWith(".gif") ? "mediaGif" : "mediaImage"
                        source: attachment.file
                        fillMode: Image.PreserveAspectFit
                        height: Math.min(420, sourceSize.height, width * sourceSize.height / Math.max(1, sourceSize.width))
                        cache: false
                        playing: view.visible
                        asynchronous: true
                        TapHandler {
                            onTapped: parent.forceActiveFocus()
                        }
                        onStatusChanged: if (status === Image.Error)
                            attachment.sourceComponent = missing
                    }
                }
                Component {
                    id: video
                    Column {
                        width: attachment.width
                        spacing: 6
                        VideoOutput {
                            id: display
                            TapHandler {
                                onTapped: display.forceActiveFocus()
                            }
                            width: parent.width
                            height: Math.min(360, width * 9 / 16)
                            Rectangle {
                                anchors.fill: parent
                                color: "#172233"
                                z: -1
                            }
                        }
                        MediaPlayer {
                            id: player
                            onPlaybackStateChanged: if (!view.visible)
                                stop()
                            videoOutput: display
                            audioOutput: AudioOutput {}
                            source: attachment.file
                            onErrorOccurred: playbackError.visible = true
                        }
                        RowLayout {
                            width: parent.width
                            GlassButton {
                                objectName: "playVideo"
                                readonly property real position: player.position
                                text: player.playbackState === MediaPlayer.PlayingState ? "暂停" : "播放"
                                onClicked: player.playbackState === MediaPlayer.PlayingState ? player.pause() : player.play()
                            }
                            Slider {
                                Layout.fillWidth: true
                                from: 0
                                to: Math.max(1, player.duration)
                                value: player.position
                                enabled: player.seekable
                                onMoved: player.position = value
                            }
                            GlassButton {
                                text: player.audioOutput.muted ? "取消静音" : "静音"
                                onClicked: player.audioOutput.muted = !player.audioOutput.muted
                            }
                        }
                        Text {
                            id: playbackError
                            visible: false
                            text: "无法播放，请检查 Windows 媒体组件和视频编码。"
                            color: view.colors.mutedText
                            wrapMode: Text.Wrap
                            width: parent.width
                        }
                    }
                }
            }
        }
    }
}
