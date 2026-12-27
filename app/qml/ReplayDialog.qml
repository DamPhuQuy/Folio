import QtQuick
import QtQuick.Controls.Basic

FolioDialog {
    id: playback
    required property WritingSheet ink
    readonly property alias recording: replay
    readonly property bool hasLibrary: ink.folder.length > 0
    signal failed(string reason)

    function askRemoval() { confirmReplay.ask(true) }

    objectName: "playback"
    title: original ? "Saved recording" : "Replay this session"
    property bool original: false
    function start(saved) {
        original = saved
        open()
        if (saved) replay.playOriginal()
        else replay.play()
    }
    onClosed: replay.stop()
    footer: DialogButtonBox {
        alignment: Qt.AlignRight
        background: null
        padding: 16
        topPadding: 0
        ActionButton {
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            text: "Close"
            horizontalPadding: 20
            highlighted: true
        }
        ActionButton {
            objectName: "storeReplay"
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            enabled: playback.hasLibrary
            text: !playback.hasLibrary ? "Save sheet first to keep a replay"
                  : playback.original ? "Remove saved replay…"
                  : replay.hasRecording ? "Replace saved replay…" : "Save replay to page…"
            onClicked: { playback.close(); confirmReplay.ask(playback.original) }
        }
    }
    contentItem: Replay { id: replay; objectName: "replay"; source: playback.ink }

    FolioDialog {
        id: confirmReplay
        parent: playback.parent
        objectName: "confirmReplay"
        property bool remove: false
        function ask(deleting) { remove = deleting; open() }
        width: 440
        title: remove ? "Remove the saved replay?" : replay.hasRecording ? "Replace the saved replay?" : "Save replay to this page?"
        standardButtons: Dialog.Yes | Dialog.No
        contentItem: Label {
            wrapMode: Text.Wrap
            text: confirmReplay.remove
                ? "This deletes the recording from this page only. Copies and previous exports will keep it. This cannot be undone."
                : "The last 400 edits in this session may show deleted writing, text and pictures. The recording stays in this page and its .wcanvas exports until you remove or replace it."
                  + (replay.hasRecording ? " Replacing it cannot be undone." : "")
        }
        onAccepted: if (!playback.ink.storeReplay(replay, remove)) playback.failed(playback.ink.error)
    }
}
