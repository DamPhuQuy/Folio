pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Item {
    id: host
    required property FolioSettings model
    required property WritingSheet sheet
    required property Workspace files
    readonly property bool active: dialogLoader.active

    function open(previous: Item) {
        if (active) return
        dialogLoader.previous = previous
        dialogLoader.active = true
    }
    function close() {
        if (active) (dialogLoader.item as SettingsDialog).close()
    }
    function report(message: string) {
        if (active) (dialogLoader.item as SettingsDialog).status(message)
        else {
            notice.textBuffer = message
            if (!sheet.writing) clearNotice.restart()
        }
    }
    Loader {
        id: dialogLoader
        active: false
        property Item previous
        sourceComponent: SettingsDialog {
            parent: Overlay.overlay
            ink: host.sheet
            workspace: host.files
            settings: host.model
            opacity: host.model.previewing ? 0 : 1
            dim: !host.model.previewing
            enabled: !host.model.previewing
            onClosed: {
                if (host.model.previewing) host.model.revert()
                if (dialogLoader.previous && dialogLoader.previous.visible) dialogLoader.previous.forceActiveFocus()
                else host.sheet.forceActiveFocus()
                dialogLoader.active = false
            }
        }
        onLoaded: (item as SettingsDialog).open()
    }
    FolioDialog {
        id: confirmLayout
        objectName: "confirmLayout"
        parent: Overlay.overlay
        title: "Keep this layout?"
        visible: host.model.previewing
        focus: true
        width: Math.min(470, host.width - 32)
        closePolicy: Popup.CloseOnEscape
        property int seconds: 15
        onAboutToShow: seconds = 15
        onOpened: keep.forceActiveFocus(Qt.TabFocusReason)
        onRejected: host.model.revert()
        Timer {
            interval: 1000
            repeat: true
            running: confirmLayout.visible
            onTriggered: if (--confirmLayout.seconds <= 0) host.model.revert()
        }
        contentItem: ColumnLayout {
            Label { text: "Reverting in " + confirmLayout.seconds + " seconds" }
            RowLayout {
                ActionButton { text: "More time"; onClicked: confirmLayout.seconds += 15 }
                Item { Layout.fillWidth: true }
                ActionButton { objectName: "revertLayout"; text: "Revert"; onClicked: host.model.revert() }
                ActionButton {
                    id: keep
                    objectName: "keepLayout"
                    text: "Keep changes"
                    highlighted: true
                    onClicked: host.model.keep()
                }
            }
        }
    }
    Timer {
        id: clearNotice
        interval: 6000
        running: !!notice.textBuffer && !host.sheet.writing
        onTriggered: notice.textBuffer = ""
    }
    Label {
        id: notice
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        visible: !!text && !dialogLoader.active && !host.sheet.writing
        text: host.model.error ? host.model.error + " · Settings (Ctrl+,)" : textBuffer
        property string textBuffer
        padding: 8
        width: Math.min(implicitWidth, host.width - 24)
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        color: palette.brightText
        background: Rectangle { color: palette.window; radius: 5; border.color: palette.mid }
    }
}
