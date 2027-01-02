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
    readonly property alias actions: menu
    readonly property real controlsWidth: titleButton.x + titleButton.width
    signal paperRequested()
    signal findRequested()
    signal failed(string reason)
    signal notice(string reason)
    signal saved()
    signal canceled()
    readonly property bool blocked: saveFile.visible || openFile.visible || locate.visible
    readonly property bool shortcuts: ink.standalone && ink.enabled && !explorer.editing
    readonly property bool sidebarKeys: ink.standalone && !explorer.inputBlocked && !ink.writing
    readonly property string copyNotice: ink.canvasMode ? "Canvas copied" : "Page copied"
    readonly property string status: ink.error || (ink.readOnly ? "Read-only · Save As to edit"
        : copied.running ? copyNotice : ink.saving ? "Saving…" : ink.modified ? "Unsaved"
        : ink.draft ? (ink.filePath ? "Saved locally" : "") : ink.flattened ? "Original locked" : "Saved")
    spacing: 2

    function check(ok) {
        if (!ok && !missing.visible) failed(ink.error)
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
        function onSaveAsFailed(reason) { bar.failed(reason) }
        function onMissingTab(index, path, reason) {
            missing.index = index
            missing.path = path
            missing.reason = reason
            missing.open()
        }
        function onOutputFinished(error, copy) {
            if (!copy) return
            if (bar.visible) copied.restart()
            else bar.notice(bar.copyNotice)
        }
    }
    Shortcut { sequences: [StandardKey.Save]; enabled: bar.shortcuts; onActivated: bar.save() }
    Shortcut { sequence: "Ctrl+Shift+S"; enabled: bar.shortcuts; onActivated: bar.save(true) }
    Shortcut { sequences: [StandardKey.Open]; enabled: bar.shortcuts; onActivated: openFile.open() }
    Shortcut { sequences: [StandardKey.New]; enabled: bar.shortcuts; onActivated: bar.check(bar.ink.newDocument()) }
    Shortcut { sequence: "Ctrl+E"; enabled: bar.shortcuts; onActivated: bar.exports.choose() }
    Shortcut { sequence: "Ctrl+B"; enabled: bar.sidebarKeys; onActivated: bar.explorer.toggle() }
    Shortcut { sequence: "Ctrl+K"; enabled: bar.sidebarKeys; onActivated: bar.explorer.search() }
    Shortcut { sequence: "Ctrl+W"; enabled: bar.shortcuts; onActivated: bar.check(bar.ink.closeTab(bar.ink.tabIndex)) }
    Shortcut {
        sequence: "Ctrl+Shift+T"
        enabled: bar.shortcuts
        onActivated: {
            if (bar.ink.canReopenTab()) bar.check(bar.ink.reopenTab())
            else bar.notice("No recently closed document.")
        }
    }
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
        hint: bar.explorer.shown ? "" : "Files and drafts · Ctrl+B"
        path: "M3 4H21V20H3Z M9 4V20"
        checked: bar.explorer.shown
        onClicked: bar.explorer.toggle()
    }
    ToolButton {
        id: titleButton
        Layout.fillWidth: true
        Layout.minimumWidth: 36
        Layout.maximumWidth: Math.max(64, title.implicitWidth, statusLabel.implicitWidth) + 32
        Layout.preferredHeight: 42
        objectName: "documentMenu"
        text: bar.ink.noteTitle
        Accessible.description: bar.status
        ToolTip.text: (bar.ink.filePath || bar.ink.noteTitle) + (bar.status ? "\n" + bar.status : "")
        background: Rectangle {
            radius: 5
            color: titleButton.down || menu.visible ? bar.palette.midlight
                 : titleButton.hovered ? bar.palette.button : "transparent"
            border.width: titleButton.visualFocus ? 2 : 0
            border.color: bar.palette.windowText
        }
        ToolTip.visible: hovered && !down && !menu.visible
        ToolTip.delay: 500
        contentItem: ColumnLayout {
            spacing: 0
            RowLayout {
                spacing: 4
                Label {
                    id: title
                    Layout.fillWidth: true
                    text: bar.ink.draft && bar.width < 132 ? "Draft" : bar.ink.noteTitle
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.weight: Font.DemiBold
                }
                Glyph { path: "M2 4L6 8L10 4"; Layout.preferredWidth: 12; Layout.preferredHeight: 12; tint: bar.palette.dark }
            }
            Label {
                id: statusLabel
                Layout.fillWidth: true
                visible: bar.status !== ""
                text: bar.status
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: bar.ink.error ? palette.brightText : palette.dark
                font.pixelSize: 12
            }
        }
        onClicked: menu.popup(titleButton, 0, titleButton.height)
        FolioMenu {
            id: menu
            width: 252
            FolioMenu.Entry { text: "New canvas"; onTriggered: bar.check(bar.ink.newDocument()) }
            FolioMenu.Entry {
                objectName: "newPaperNote"
                text: "New paper note"
                onTriggered: bar.check(bar.ink.newDocument(true))
            }
            FolioMenu.Entry { text: "Open document…"; onTriggered: openFile.open() }
            FolioMenu.Entry {
                text: bar.ink.canvasMode ? "Find on canvas (Ctrl+F)" : "Find on page (Ctrl+F)"
                onTriggered: bar.findRequested()
            }
            MenuSeparator {}
            FolioMenu.Entry { text: "Save As…"; onTriggered: bar.save(true) }
            FolioMenu.Entry { text: "Export…"; onTriggered: bar.exports.choose() }
            FolioMenu.Entry { objectName: "shareCopy"; text: "Share editable copy…"; onTriggered: bar.exports.shareCopy() }
            FolioMenu.Entry {
                objectName: "copyPage"
                text: bar.ink.canvasMode ? "Copy canvas as picture" : "Copy page as picture"
                onTriggered: bar.check(bar.ink.copyPage())
            }
            MenuSeparator {}
            FolioMenu.Entry {
                text: "Page paper…"
                visible: !bar.ink.canvasMode
                height: bar.ink.canvasMode ? 0 : implicitHeight
                enabled: !bar.ink.canvasMode && !bar.ink.readOnly
                onTriggered: bar.paperRequested()
            }
            FolioMenu.Entry { text: "Import .wcanvas…"; onTriggered: bar.explorer.importNote() }
            FolioMenu.Entry { text: "Convert old library…"; onTriggered: bar.explorer.convert() }
            FolioMenu.Entry { text: "Recover file…"; onTriggered: bar.explorer.recover() }
            FolioMenu.Entry { text: "Settings…"; onTriggered: bar.explorer.settings() }
            MenuSeparator {}
            FolioMenu.Entry { text: "Close tab"; onTriggered: bar.check(bar.ink.closeTab(bar.ink.tabIndex)) }
        }
    }
    Item { Layout.fillWidth: true; Layout.preferredWidth: 0 }
    FolioDialog {
        id: missing
        parent: Overlay.overlay
        objectName: "missingTab"
        property int index
        property string path
        property string reason
        implicitWidth: 550
        title: "Cannot open this tab"
        contentItem: ColumnLayout {
            Label {
                text: missing.path
                textFormat: Text.PlainText
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideMiddle
            }
            Label {
                text: missing.reason
                textFormat: Text.PlainText
                Layout.fillWidth: true
                wrapMode: Text.Wrap
            }
            RowLayout {
                ActionButton {
                    text: "Remove from session"
                    onClicked: { missing.close(); bar.check(bar.ink.closeTab(missing.index)) }
                }
                Item { Layout.fillWidth: true }
                ActionButton { text: "Cancel"; onClicked: missing.close() }
                ActionButton {
                    text: "Locate…"
                    highlighted: true
                    onClicked: { missing.close(); locate.open() }
                }
            }
        }
    }
    Files.FileDialog {
        id: locate
        objectName: "locateTab"
        title: "Locate document"
        nameFilters: ["Folio (*.folio *.FOLIO)"]
        onAccepted: bar.check(bar.ink.locateTab(missing.index, selectedFile))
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
        options: Files.FileDialog.DontConfirmOverwrite
        currentFolder: bar.workspace.defaultFolder
        nameFilters: ["Folio (*.folio)"]
        defaultSuffix: "folio"
        onRejected: bar.canceled()
        onAccepted: {
            if (bar.ink.saveAs(selectedFile, pageOnly)) bar.saved()
            else bar.canceled()
        }
    }
}
