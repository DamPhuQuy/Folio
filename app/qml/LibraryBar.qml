import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs as Files

Rectangle {
    id: bar
    required property WritingSheet ink
    required property int gutter
    signal paperRequested()
    signal zoomRequested(real factor)
    signal closeRequested()
    signal failed(string reason)

    readonly property bool hasLibrary: ink.folder.length > 0
    Timer { id: copyNotice; interval: 2500 }
    property bool closeAfterSave: false

    function check(ok) {
        if (!ok) failed(ink.error)
    }

    Connections {
        target: bar.ink
        function onOutputFinished(error, copied) {
            bar.check(!error)
            if (copied) copyNotice.restart()
        }
    }

    function saveSheet(closeWhenSaved = false) {
        if (hasLibrary) {
            check(ink.save())
        } else {
            closeAfterSave = closeWhenSaved
            noteName.text = "Untitled"
            nameNote.open()
        }
    }

    Shortcut { sequences: [StandardKey.Save]; enabled: bar.ink.enabled; onActivated: bar.saveSheet() }
    Shortcut { sequences: [StandardKey.Open]; enabled: bar.ink.enabled; onActivated: openFolder.open() }
    Shortcut {
        sequences: [StandardKey.New]
        enabled: bar.ink.enabled
        onActivated: { noteName.clear(); nameNote.open() }
    }

    height: 56
    color: "white"
    Rectangle { width: parent.width; height: 1; color: "#d4dde0" }
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: bar.gutter
        anchors.rightMargin: bar.gutter
        spacing: bar.width < 840 ? 3 : 8
        FileAction {
            id: libraryButton
            objectName: "libraryButton"
            text: "Library  ▴"
            font.weight: Font.DemiBold
            onClicked: libraryMenu.open()
            ToolTip.text: bar.ink.folder
            ToolTip.visible: hovered && bar.hasLibrary
            Menu {
                id: libraryMenu
                y: -height
                width: 262
                MenuItem {
                    text: "New library…"
                    onTriggered: { noteName.text = "Untitled"; newFolder.open() }
                }
                MenuItem { text: "Open native library…"; onTriggered: openFolder.open() }
                MenuItem { text: "Import older library…"; onTriggered: sourceFolder.open() }
                MenuSeparator { }
                MenuItem { objectName: "paperAction"; text: "Page paper…"; onTriggered: bar.paperRequested() }
                MenuItem { text: "New folder…"; enabled: bar.hasLibrary; onTriggered: organize.showAction("New folder") }
                MenuItem { text: "Rename note…"; enabled: bar.hasLibrary; onTriggered: organize.showAction("Rename note") }
                MenuItem { text: "Move note…"; enabled: bar.hasLibrary; onTriggered: organize.showAction("Move note") }
                MenuSeparator { }
                MenuItem { text: "Import .wcanvas…"; enabled: bar.hasLibrary; onTriggered: importFile.open() }
                Menu {
                    title: "Export"
                    width: 248
                    MenuItem { text: "Page as PNG…"; onTriggered: shareFile.choose("png") }
                    MenuItem { text: "Page as JPEG…"; onTriggered: shareFile.choose("jpg") }
                    MenuItem { text: "Copy page as picture"; onTriggered: bar.check(bar.ink.copyPage()) }
                    MenuItem { text: "Note as PDF…"; enabled: bar.hasLibrary; onTriggered: shareFile.choose("pdf") }
                    MenuItem { text: "Editable .wcanvas…"; enabled: bar.hasLibrary; onTriggered: exportFile.open() }
                }
            }
        }
        ComboBox {
            id: notes
            objectName: "notes"
            visible: bar.hasLibrary
            Layout.fillWidth: true
            Layout.minimumWidth: 110
            Layout.maximumWidth: 380
            model: bar.ink.titles
            currentIndex: bar.ink.noteIndex
            Accessible.name: "Current note"
            background: Rectangle {
                implicitWidth: 156
                implicitHeight: 36
                radius: 7
                color: "#f6f9fa"
                border.color: notes.visualFocus ? bar.palette.highlight : "#d4dde0"
            }
            onActivated: index => {
                bar.check(bar.ink.select(index))
                currentIndex = Qt.binding(() => bar.ink.noteIndex)
            }
        }
        FileAction {
            visible: bar.hasLibrary
            text: "+ Note"
            onClicked: { noteName.clear(); nameNote.open() }
        }
        Label {
            Layout.fillWidth: true
            Layout.minimumWidth: 50
            elide: Text.ElideRight
            color: bar.ink.error ? "#a33d32" : "#526677"
            font.pixelSize: 13
            textFormat: Text.PlainText
            text: bar.ink.error || (copyNotice.running ? "Page copied to clipboard"
                  : !bar.hasLibrary ? "Temporary sheet · Save to keep your writing"
                  : (bar.ink.flattened ? "Original locked · " : "")
                  + (bar.ink.saving ? "Saving…" : bar.ink.modified ? "Unsaved" : "Saved"))
        }
        RowLayout {
            spacing: 0
            FileAction {
                objectName: "zoomOut"
                text: "−"
                font.pixelSize: 20
                enabled: bar.ink.scale > 0.25
                Accessible.name: "Zoom out"
                onClicked: bar.zoomRequested(0.8)
            }
            FileAction {
                objectName: "resetZoom"
                text: Math.round(bar.ink.scale * 100) + "%"
                Accessible.name: "Reset zoom"
                ToolTip.visible: hovered
                ToolTip.text: "Reset zoom"
                onClicked: bar.zoomRequested(0)
            }
            FileAction {
                objectName: "zoomIn"
                text: "+"
                font.pixelSize: 20
                enabled: bar.ink.scale < 4
                Accessible.name: "Zoom in"
                onClicked: bar.zoomRequested(1.25)
            }
        }
        RowLayout {
            visible: bar.hasLibrary
            spacing: 2
            FileAction {
                text: "‹"
                font.pixelSize: 22
                enabled: bar.ink.pageIndex > 0
                Accessible.name: "Previous page"
                onClicked: bar.check(bar.ink.select(bar.ink.noteIndex, bar.ink.pageIndex - 1))
            }
            FileAction {
                objectName: "pageActions"
                text: (bar.ink.pageIndex + 1) + " / " + bar.ink.pageCount + " ▴"
                Accessible.name: "Manage page " + (bar.ink.pageIndex + 1) + " of " + bar.ink.pageCount
                onClicked: pageMenu.open()
                Menu {
                    id: pageMenu
                    width: 210
                    y: -height
                    x: parent.width - width
                    MenuItem { text: "Page paper…"; onTriggered: bar.paperRequested() }
                    MenuItem { text: "Duplicate page"; onTriggered: bar.check(bar.ink.duplicatePage()) }
                    MenuItem {
                        text: "Move page earlier"
                        enabled: bar.ink.pageIndex > 0
                        onTriggered: bar.check(bar.ink.movePage(bar.ink.pageIndex - 1))
                    }
                    MenuItem {
                        text: "Move page later"
                        enabled: bar.ink.pageIndex + 1 < bar.ink.pageCount
                        onTriggered: bar.check(bar.ink.movePage(bar.ink.pageIndex + 1))
                    }
                    MenuSeparator {}
                    MenuItem { text: "Remove page…"; enabled: bar.ink.pageCount > 1; onTriggered: removePage.open() }
                }
            }
            FileAction {
                text: "›"
                font.pixelSize: 22
                enabled: bar.ink.pageIndex + 1 < bar.ink.pageCount
                Accessible.name: "Next page"
                onClicked: bar.check(bar.ink.select(bar.ink.noteIndex, bar.ink.pageIndex + 1))
            }
            FileAction { text: "+ Page"; onClicked: bar.check(bar.ink.addPage()) }
        }
        FileAction {
            objectName: "saveButton"
            text: bar.hasLibrary ? "Save" : "Save sheet…"
            highlighted: true
            palette.buttonText: "white"
            palette.highlight: "white"
            horizontalPadding: bar.width < 840 ? 10 : 20
            onClicked: bar.saveSheet()
        }
    }

    Dialog {
        id: removePage
        modal: true
        width: 410
        parent: bar.ApplicationWindow.contentItem
        anchors.centerIn: parent
        title: "Remove page " + (bar.ink.pageIndex + 1) + "?"
        standardButtons: Dialog.Yes | Dialog.No
        contentItem: Label { text: "The page will leave this note. This cannot be undone." }
        onAccepted: bar.check(bar.ink.removePage())
    }

    OrganizeDialog {
        id: organize
        ink: bar.ink
        parent: bar.ApplicationWindow.contentItem
        onFinished: ok => bar.check(ok)
    }

    Files.FolderDialog {
        id: openFolder
        title: "Open a folder containing native.json"
        onAccepted: bar.check(bar.ink.openLibrary(selectedFolder))
    }
    Files.FolderDialog {
        id: newFolder
        title: "Choose where to create the Folio library"
        onRejected: bar.closeAfterSave = false
        onAccepted: {
            const ok = bar.ink.createLibrary(selectedFolder, noteName.text)
            bar.check(ok)
            if (ok && bar.closeAfterSave) bar.closeRequested()
            bar.closeAfterSave = false
        }
    }
    Files.FolderDialog {
        id: sourceFolder
        title: "Choose the original library containing index.json and Scribble"
        onAccepted: copyFolder.open()
    }
    Files.FolderDialog {
        id: copyFolder
        title: "Choose where to create the native copy, outside the original library"
        onAccepted: bar.check(bar.ink.importLibrary(sourceFolder.selectedFolder, selectedFolder))
    }
    Files.FileDialog {
        id: importFile
        title: "Import note"
        nameFilters: ["Folio notes (*.wcanvas)"]
        onAccepted: bar.check(bar.ink.importNote(selectedFile))
    }
    Files.FileDialog {
        id: exportFile
        title: "Export editable note with saved replays"
        fileMode: Files.FileDialog.SaveFile
        defaultSuffix: "wcanvas"
        nameFilters: ["Folio notes (*.wcanvas)"]
        onAccepted: bar.check(bar.ink.exportNote(selectedFile))
    }
    Files.FileDialog {
        id: shareFile
        property string format: "png"
        function choose(kind) { format = kind; selectedFile = ""; open() }
        title: format === "pdf" ? "Export note to a new PDF"
               : format === "jpg" ? "Export page to a new JPEG" : "Export page to a new PNG"
        fileMode: Files.FileDialog.SaveFile
        defaultSuffix: format
        nameFilters: format === "pdf" ? ["PDF document (*.pdf)"]
                     : format === "jpg" ? ["JPEG image (*.jpg *.jpeg)"] : ["PNG image (*.png)"]
        onAccepted: bar.check(bar.ink.exportFile(selectedFile, format))
    }
    Dialog {
        id: nameNote
        width: 360
        parent: bar.ApplicationWindow.contentItem
        anchors.centerIn: parent
        title: bar.hasLibrary ? "New note" : "Save sheet in a new library"
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAboutToShow: standardButton(Dialog.Ok).enabled = Qt.binding(() => !!noteName.text.trim())
        onOpened: { noteName.forceActiveFocus(); noteName.selectAll() }
        contentItem: TextField {
            id: noteName
            placeholderText: "Note title"
            maximumLength: 120
            onAccepted: if (text.trim()) nameNote.accept()
        }
        onAccepted: {
            if (bar.hasLibrary) bar.check(bar.ink.addNote(noteName.text))
            else newFolder.open()
        }
        onRejected: bar.closeAfterSave = false
    }
}
