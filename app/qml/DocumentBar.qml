pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs as Files

RowLayout {
    id: bar
    required property WritingSheet ink
    required property Workspace workspace
    required property Explorer explorer
    required property ExportDialog exports
    signal paperRequested()
    signal failed(string reason)
    signal saved()
    signal canceled()
    readonly property bool blocked: saveFile.visible || openFile.visible
    readonly property bool shortcuts: visible && ink.enabled
    readonly property string status: ink.error || (ink.readOnly ? "Read-only · Save As to edit"
        : copied.running ? "Page copied" : ink.saving ? "Saving…" : ink.modified ? "Unsaved"
        : ink.draft ? (ink.filePath ? "Saved locally" : bar.width < 132 ? "" : "Draft") : ink.flattened ? "Original locked" : "Saved")
    spacing: 2

    function check(ok) {
        if (!ok) failed(ink.error)
    }
    function save(asCopy = false, pageOnly = false) {
        saveFile.pageOnly = pageOnly
        if (ink.draft || ink.readOnly || asCopy)
            saveFile.open()
        else
            check(ink.save())
    }

    Timer { id: copied; interval: 1800 }
    Connections {
        target: bar.ink
        function onOutputFinished(error, copy) {
            if (copy) copied.restart()
        }
    }
    Shortcut { sequences: [StandardKey.Save]; enabled: bar.shortcuts; onActivated: bar.save() }
    Shortcut { sequence: "Ctrl+Shift+S"; enabled: bar.shortcuts; onActivated: bar.save(true) }
    Shortcut { sequences: [StandardKey.Open]; enabled: bar.shortcuts; onActivated: openFile.open() }
    Shortcut { sequences: [StandardKey.New]; enabled: bar.shortcuts; onActivated: bar.check(bar.ink.newDocument()) }
    Shortcut { sequence: "Ctrl+E"; enabled: bar.shortcuts; onActivated: bar.exports.choose() }
    Shortcut { sequence: "Ctrl+B"; enabled: bar.visible && !bar.blocked; onActivated: bar.explorer.toggle() }
    Shortcut { sequence: "Ctrl+K"; enabled: bar.visible && !bar.blocked; onActivated: bar.explorer.search() }
    Shortcut { sequence: "Ctrl+W"; enabled: bar.shortcuts; onActivated: bar.check(bar.ink.closeTab(bar.ink.tabIndex)) }
    Shortcut { sequence: "Ctrl+Shift+T"; enabled: bar.shortcuts; onActivated: bar.check(bar.ink.reopenTab()) }
    Shortcut {
        sequence: "Ctrl+Tab"
        enabled: bar.shortcuts
        onActivated: bar.check(bar.ink.activateTab((bar.ink.tabIndex + 1) % bar.ink.tabs.length))
    }
    Shortcut {
        sequence: "Ctrl+Shift+Tab"
        enabled: bar.shortcuts
        onActivated: bar.check(bar.ink.activateTab((bar.ink.tabIndex + bar.ink.tabs.length - 1) % bar.ink.tabs.length))
    }

    ActionButton {
        objectName: bar.visible ? "libraryButton" : ""
        text: "Files and drafts"
        hint: "Files and drafts · Ctrl+B"
        path: "M3 4H21V20H3Z M9 4V20"
        onClicked: bar.explorer.toggle()
    }
    ToolButton {
        Layout.fillWidth: true
        Layout.minimumWidth: 32
        Layout.preferredHeight: 46
        objectName: "documentMenu"
        text: bar.ink.noteTitle
        Accessible.description: bar.status
        ToolTip.text: bar.ink.filePath + "\n" + bar.status
        ToolTip.visible: hovered && !down
        ToolTip.delay: 500
        contentItem: RowLayout {
            spacing: 4
            Column {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Label {
                    width: parent.width
                    text: bar.ink.draft && bar.width < 132 ? "Draft" : bar.ink.noteTitle
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.weight: Font.DemiBold
                }
                Label {
                    width: parent.width
                    text: bar.status
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: bar.ink.error ? palette.brightText : palette.dark
                    font.pixelSize: 11
                }
            }
            Glyph { path: "M2 4L6 8L10 4"; Layout.preferredWidth: 12; Layout.preferredHeight: 12; tint: bar.palette.dark }
        }
        onClicked: menu.open()
        FolioMenu {
            id: menu
            width: 252
            y: parent.height
            FolioMenu.Entry { text: "New draft"; onTriggered: bar.check(bar.ink.newDocument()) }
            FolioMenu.Entry { text: "Open document…"; onTriggered: openFile.open() }
            FolioMenu.Entry { text: "Save As…"; onTriggered: bar.save(true) }
            FolioMenu.Entry { text: "Export…"; onTriggered: bar.exports.choose() }
            FolioMenu.Entry { text: "Share editable copy…"; onTriggered: bar.exports.shareCopy() }
            FolioMenu.Entry { text: "Copy page as picture"; onTriggered: bar.check(bar.ink.copyPage()) }
            MenuSeparator {}
            FolioMenu.Entry { text: "Page paper…"; enabled: !bar.ink.readOnly; onTriggered: bar.paperRequested() }
            FolioMenu.Entry { text: "Import .wcanvas…"; onTriggered: bar.explorer.importNote() }
            FolioMenu.Entry { text: "Convert old library…"; onTriggered: bar.explorer.convert() }
            FolioMenu.Entry { text: "Recover file…"; onTriggered: bar.explorer.recover() }
            FolioMenu.Entry { text: "Settings and backups…"; onTriggered: bar.explorer.settings() }
            FolioMenu.Entry { text: "Close tab"; onTriggered: bar.check(bar.ink.closeTab(bar.ink.tabIndex)) }
        }
    }
    Files.FileDialog {
        id: openFile
        title: "Open document"
        currentFolder: bar.workspace.defaultFolder
        nameFilters: ["Folio (*.folio *.FOLIO)"]
        onAccepted: bar.check(bar.ink.openUrl(selectedFile))
    }
    Files.FileDialog {
        id: saveFile
        objectName: "saveDocumentDialog"
        property bool pageOnly
        title: pageOnly ? "Save only this page as a new document" : "Save as a new document"
        fileMode: Files.FileDialog.SaveFile
        currentFolder: bar.workspace.defaultFolder
        nameFilters: ["Folio (*.folio)"]
        defaultSuffix: "folio"
        onRejected: bar.canceled()
        onAccepted: {
            if (bar.ink.saveAs(selectedFile, pageOnly)) bar.saved()
            else { bar.canceled(); bar.failed(bar.ink.error) }
        }
    }
}
