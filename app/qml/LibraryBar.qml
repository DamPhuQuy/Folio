pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs as Files

Item {
    id: bar
    required property WritingSheet ink
    signal paperRequested()
    signal settingsRequested()
    signal closeRequested()
    signal failed(string reason)

    readonly property bool hasLibrary: ink.folder.length > 0
    readonly property alias currentTitle: notes.currentText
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

    Shortcut { sequences: [StandardKey.Save]; enabled: bar.hasLibrary && bar.ink.enabled; onActivated: bar.saveSheet() }
    Shortcut { sequences: [StandardKey.Open]; enabled: bar.hasLibrary && bar.ink.enabled; onActivated: openFolder.open() }
    Shortcut {
        sequences: [StandardKey.New]
        enabled: bar.hasLibrary && bar.ink.enabled
        onActivated: { noteName.clear(); nameNote.open() }
    }

    readonly property string status: ink.error || (copyNotice.running ? "Page copied to clipboard"
        : !hasLibrary ? "" : (ink.flattened ? "Original locked · " : "")
        + (ink.saving ? "Saving…" : ink.modified ? "Unsaved" : "Saved"))

    RowLayout {
        anchors.fill: parent
        spacing: 0
        ActionButton {
            id: libraryButton
            objectName: bar.hasLibrary ? "libraryButton" : ""
            showName: !bar.hasLibrary
            dropdown: showName
            text: bar.hasLibrary ? "Library" : bar.ink.error ? "Error" : copyNotice.running ? "Copied"
                : bar.width < 192 ? "Sheet" : "Temporary sheet"
            hint: bar.hasLibrary ? "Library · " + bar.ink.folder : bar.status || "Library · Save to keep your writing"
            Accessible.name: "Library"
            font.weight: Font.DemiBold
            font.pixelSize: 17
            horizontalPadding: 6
            path: "M3 4H7V20H3Z M10 4V20 M13 5L17 4 21 19 17 20Z M3 8H7"
            down: pressed || libraryMenu.visible
            onClicked: libraryMenu.open()
            FolioMenu {
                id: libraryMenu
                y: parent.height + 5
                width: 262
                FolioMenu.Entry {
                    text: "New library…"
                    onTriggered: { noteName.text = "Untitled"; newFolder.open() }
                }
                FolioMenu.Entry { text: "Open native library…"; onTriggered: openFolder.open() }
                FolioMenu.Entry { text: "Settings…"; onTriggered: bar.settingsRequested() }
                FolioMenu.Entry { text: "Import older library…"; onTriggered: sourceFolder.open() }
                MenuSeparator { }
                FolioMenu.Entry { objectName: "paperAction"; text: "Page paper…"; onTriggered: bar.paperRequested() }
                FolioMenu.Entry { text: "New folder…"; enabled: bar.hasLibrary; onTriggered: organize.showAction("New folder") }
                FolioMenu.Entry { text: "Rename note…"; enabled: bar.hasLibrary; onTriggered: organize.showAction("Rename note") }
                FolioMenu.Entry { text: "Move note…"; enabled: bar.hasLibrary; onTriggered: organize.showAction("Move note") }
                MenuSeparator { }
                FolioMenu.Entry { text: "Import .wcanvas…"; enabled: bar.hasLibrary; onTriggered: importFile.open() }
                FolioMenu {
                    title: "Export"
                    width: 266
                    FolioMenu.Entry { text: "Page as PNG…"; onTriggered: shareFile.choose("png") }
                    FolioMenu.Entry { text: "Page as JPEG…"; onTriggered: shareFile.choose("jpg") }
                    FolioMenu.Entry { text: "Copy page as picture"; onTriggered: bar.check(bar.ink.copyPage()) }
                    FolioMenu.Entry { text: "Note as PDF…"; enabled: bar.hasLibrary; onTriggered: shareFile.choose("pdf") }
                    FolioMenu.Entry { text: "Editable .wcanvas…"; enabled: bar.hasLibrary; onTriggered: exportFile.open() }
                }
            }
        }
        ComboBox {
            id: notes
            objectName: "notes"
            visible: bar.hasLibrary
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            model: bar.ink.titles
            currentIndex: bar.ink.noteIndex
            Accessible.name: "Current note"
            Accessible.description: bar.status
            ToolTip.visible: hovered && !down
            ToolTip.delay: 600
            ToolTip.text: currentText + "\n" + bar.status
            popup.width: Math.max(295, width)
            popup.y: height + 5
            rightPadding: 20
            leftPadding: 4
            delegate: ItemDelegate {
                id: option
                required property int index
                required property string modelData
                width: ListView.view.width
                Accessible.name: modelData
                highlighted: notes.highlightedIndex === index
                contentItem: Label {
                    text: option.modelData
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: option.highlighted ? bar.palette.highlight : bar.palette.text
                    font.weight: notes.currentIndex === option.index ? Font.DemiBold : Font.Normal
                }
                background: Rectangle {
                    implicitHeight: 40
                    color: option.highlighted ? bar.palette.button : bar.palette.window
                }
            }
            indicator: Glyph {
                x: notes.width - width - 6
                y: (notes.height - height) / 2
                width: 12
                height: 12
                path: "M2 4 L6 8 L10 4"
                tint: bar.palette.windowText
            }
            contentItem: Item {
                Column {
                    width: parent.width
                    anchors.verticalCenter: parent.verticalCenter
                    Label {
                        width: parent.width
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                        text: notes.currentText
                        font.weight: Font.DemiBold
                        font.pixelSize: bar.width < 185 ? 14 : 16
                    }
                    Label {
                        width: parent.width
                        elide: Text.ElideRight
                        visible: text.length > 0
                        mutabilityGroup: Item.DynamicMutabilityGroup
                        color: bar.ink.error ? bar.palette.brightText : bar.palette.dark
                        font.pixelSize: 12
                        textFormat: Text.PlainText
                        text: bar.status
                    }
                }
            }
            background: Rectangle {
                implicitHeight: 44
                radius: 5
                color: notes.hovered || notes.down ? bar.palette.button : "transparent"
                border.color: notes.visualFocus ? bar.palette.highlight : "transparent"
                border.width: 2
            }
            onActivated: index => {
                bar.check(bar.ink.select(index))
                currentIndex = Qt.binding(() => bar.ink.noteIndex)
            }
        }
        ActionButton {
            visible: bar.hasLibrary
            objectName: "addNote"
            text: "New note"
            horizontalPadding: 6
            path: "M18 10V4H5V20H11 M8 4V20 M17 13V21 M13 17H21"
            onClicked: { noteName.clear(); nameNote.open() }
        }
        Item { visible: !bar.hasLibrary; Layout.fillWidth: true }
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
        title: "Export editable note (may include hidden content)"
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
    FolioDialog {
        id: nameNote
        width: 360
        parent: bar.ApplicationWindow.contentItem
        title: bar.hasLibrary ? "New note" : "Save sheet in a new library"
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
