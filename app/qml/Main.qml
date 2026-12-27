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
    color: "#f0eae9"
    FontLoader { id: nunito; source: "resources/nunito/Nunito.ttf" }
    font.family: nunito.name
    font.pixelSize: 14
    font.weight: Font.Medium

    readonly property color plum: "#382a34"
    readonly property color muted: "#6e5861"
    readonly property color inactive: "#97888d"
    readonly property color blush: "#f4e9eb"
    palette.window: "#fffcfb"
    palette.windowText: plum
    palette.base: "white"
    palette.text: plum
    palette.button: blush
    palette.buttonText: plum
    palette.brightText: "#a12b27"
    palette.dark: muted
    palette.highlight: "#9e304c"
    palette.highlightedText: "white"
    palette.light: blush
    palette.shadow: plum
    palette.mid: "#d9ced0"
    palette.midlight: "#e8d6da"
    palette.placeholderText: muted
    palette.disabled.windowText: inactive
    readonly property bool compact: width < 1000
    property bool discard: false

    onClosing: event => {
        if (discard) return
        if (textBox.visible || view.sheet.busy) { event.accepted = false; return }
        if (library.hasLibrary ? !view.sheet.save() : view.sheet.modified) {
            event.accepted = false
            confirmClose.open()
        }
    }

    header: Rectangle {
        height: 56
        color: window.palette.window
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: window.palette.mid }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: window.compact ? 4 : 12
            anchors.rightMargin: window.compact ? 8 : 20
            spacing: window.compact ? 4 : 12
            LibraryBar {
                id: library
                Layout.preferredWidth: Math.min(300, 146 + Math.max(0, window.width - 1000) / 3
                                                + (library.hasLibrary && window.width >= 1150 ? 26 : 0))
                Layout.minimumWidth: Layout.preferredWidth
                Layout.fillHeight: true
                ink: view.sheet
                onPaperRequested: paperDialog.choose()
                onCloseRequested: window.close()
                onFailed: reason => failure.show(reason)
            }
            WritingTools {
                Layout.fillHeight: true
                Layout.fillWidth: true
                ink: view.sheet
                replay: playback.recording
                onGuideRequested: kind => view.chooseGuide(kind)
                onPictureRequested: pictureFile.open()
                onPasteRequested: view.placePicture("")
                onPlayRequested: saved => playback.start(saved)
                onRemoveReplayRequested: playback.askRemoval()
                onFailed: reason => failure.show(reason)
            }
            ActionButton {
                objectName: "saveButton"
                text: library.hasLibrary || window.width < 1120 ? "Save" : "Save sheet…"
                hint: library.hasLibrary ? "Save note" : "Save sheet in a new library"
                highlighted: true
                horizontalPadding: window.compact ? 10 : 16
                font.weight: Font.DemiBold
                onClicked: library.saveSheet()
            }
        }
    }

    PageView {
        id: view
        anchors.fill: parent
        anchors.topMargin: window.compact ? 10 : 16
        anchors.rightMargin: pages.width
        anchors.leftMargin: Math.min(pages.width, Math.max(0, window.width - pages.width - sheet.implicitWidth - 24))
        headerHeight: window.header.height
        onFailed: reason => failure.show(reason)
    }

    PageControls {
        id: pages
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        ink: view.sheet
        onPaperRequested: paperDialog.choose()
        onZoomRequested: factor => view.zoomBy(factor)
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

    FolioDialog {
        id: failure
        property string reason
        function show(message) { reason = message; open() }
        width: 420
        title: "Folio"
        standardButtons: Dialog.Ok
        contentItem: Label {
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: failure.reason
        }
    }
    FolioDialog {
        id: confirmClose
        width: 410
        objectName: "confirmClose"
        title: "Save your writing before closing?"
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
