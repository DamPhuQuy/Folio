import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs as Files

ApplicationWindow {
    id: window
    title: library.hasLibrary ? view.sheet.titles[view.sheet.noteIndex] + " — Folio" : "Folio"
    visible: true
    width: 1180
    height: 800
    minimumWidth: 750
    minimumHeight: 480
    color: "#edf2f3"
    font.pixelSize: 14

    readonly property color navy: "#172f49"
    readonly property color teal: "#086f70"
    palette.window: "white"
    palette.windowText: navy
    palette.base: "white"
    palette.text: navy
    palette.button: "#edf3f4"
    palette.buttonText: navy
    palette.brightText: "white"
    palette.dark: teal
    palette.highlight: teal
    palette.highlightedText: "white"
    palette.mid: "#cedadc"
    palette.disabled.buttonText: "#8699a2"
    readonly property int gutter: width < 900 ? 14 : 24
    property bool discard: false

    onClosing: event => {
        if (discard) return
        if (textBox.visible || view.sheet.busy) { event.accepted = false; return }
        if (library.hasLibrary ? !view.sheet.save() : view.sheet.modified) {
            event.accepted = false
            confirmClose.open()
        }
    }

    header: WritingTools {
        ink: view.sheet
        replay: playback.recording
        gutter: window.gutter
        onGuideRequested: kind => view.chooseGuide(kind)
        onPictureRequested: pictureFile.open()
        onPasteRequested: view.placePicture("")
        onPlayRequested: saved => playback.start(saved)
        onRemoveReplayRequested: playback.askRemoval()
        onFailed: reason => failure.show(reason)
    }

    PageView {
        id: view
        anchors.fill: parent
        anchors.margins: window.gutter
        anchors.bottomMargin: 12
        headerHeight: window.header.height
        onFailed: reason => failure.show(reason)
    }

    footer: LibraryBar {
        id: library
        ink: view.sheet
        gutter: window.gutter
        onPaperRequested: paperDialog.choose()
        onZoomRequested: factor => view.zoomBy(factor)
        onCloseRequested: window.close()
        onFailed: reason => failure.show(reason)
    }

    ReplayDialog {
        id: playback
        ink: view.sheet
        width: Math.min(window.width - 64, 860)
        height: Math.min(view.height - 24, 900)
        onFailed: reason => failure.show(reason)
    }

    PaperDialog {
        id: paperDialog
        ink: view.sheet
        pictureFilters: pictureFile.nameFilters
        onAccepted: {
            view.zoom = 0
            view.contentX = view.contentY = 0
        }
    }

    TextDialog {
        id: textBox
        ink: view.sheet
    }

    Files.FileDialog {
        id: pictureFile
        title: "Insert picture"
        nameFilters: ["Pictures (*.png *.jpg *.jpeg *.PNG *.JPG *.JPEG)"]
        onAccepted: view.placePicture(selectedFile)
    }

    Popup {
        anchors.centerIn: parent
        modal: true
        visible: view.sheet.busy
        closePolicy: Popup.NoAutoClose
        contentItem: RowLayout {
            BusyIndicator { running: view.sheet.busy }
            Label { text: "Preparing output…" }
        }
    }

    Dialog {
        id: failure
        property string reason
        function show(message) { reason = message; open() }
        width: 420
        anchors.centerIn: parent
        title: "Folio"
        modal: true
        standardButtons: Dialog.Ok
        contentItem: Label {
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: failure.reason
        }
    }
    Dialog {
        id: confirmClose
        width: 410
        objectName: "confirmClose"
        anchors.centerIn: parent
        title: "Save your writing before closing?"
        modal: true
        standardButtons: Dialog.Save | Dialog.Discard | Dialog.Cancel
        contentItem: Label {
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: library.hasLibrary ? view.sheet.error : "This sheet has not been saved."
        }
        onDiscarded: { window.discard = true; window.close() }
        onAccepted: {
            if (library.hasLibrary) window.close()
            else library.saveSheet(true)
        }
    }
}
