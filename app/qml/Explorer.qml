pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs as Files

Item {
    id: root
    required property Workspace workspace
    required property WritingSheet ink
    required property bool inputBlocked
    property bool shown: false
    property bool pinned: false
    property bool previewing: false
    property bool draftsOnly: false
    readonly property bool blockingInput: shown && !pinned
    readonly property real inset: visible && shown && pinned ? panel.width * scale : 0
    property var target: ({})
    property list<string> selected
    signal openRequested(string path)
    signal draftRequested()
    signal discardRequested(string path)
    signal exportRequested(list<string> paths)
    signal dismissed()
    signal settingsRequested()
    readonly property bool editing: shown && find.activeFocus

    anchors.left: parent.left
    anchors.top: parent.top
    transformOrigin: Item.TopLeft
    height: parent.height / scale
    width: shown ? panel.width : 0
    z: 15
    onVisibleChanged: if (!visible && shown && !previewing) dismiss()

    function dismiss() {
        delay.stop()
        find.openFirst = false
        shown = false
        selected = []
        workspace.stopBrowsing()
        dismissed()
    }
    function show(onlyDrafts) {
        delay.stop()
        draftsOnly = onlyDrafts
        find.clear()
        workspace.browse("")
        shown = true
        if (draftsOnly) files.forceActiveFocus()
        else find.forceActiveFocus()
    }
    function toggle() { if (shown) dismiss(); else show(false) }
    function search() { show(false) }
    function reviewDrafts() { show(true) }
    function previewRecovery() { draftPreview.show(ink.recovery, "") }
    function settings() { settingsRequested() }
    function recover() { source.archive = false; source.open() }
    function convert() { library.open() }
    function importNote() { source.archive = true; source.open() }
    function choose(path) {
        if (path && path === ink.recovery) {
            previewRecovery()
            return
        }
        if (!pinned) dismiss()
        openRequested(path)
    }
    function prepare(path) {
        if (ink.prepareFileOperation(path)) return true
        workspace.failed(ink.error)
        return false
    }
    function actions(item) {
        target = item
        menu.popup()
    }
    function send(paths) {
        if (!pinned) dismiss()
        exportRequested(paths)
    }

    Shortcut {
        sequence: "Escape"
        enabled: root.shown && !root.inputBlocked
        onActivated: root.dismiss()
    }
    MouseArea {
        visible: root.blockingInput
        width: root.parent.width / root.scale
        height: root.height
        onPressed: root.dismiss()
    }
    Rectangle {
        id: panel
        objectName: "explorerPanel"
        visible: root.shown
        property real preferred: 310
        width: Math.min(preferred, Math.max(264, root.parent.width * 0.48 / root.scale))
        height: parent.height
        color: palette.window
        MouseArea { anchors.fill: parent }
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 10
            spacing: 6
            RowLayout {
                spacing: 2
                Label {
                    text: root.draftsOnly ? "Drafts & recovery" : "Documents"
                    elide: Text.ElideRight
                    font.pixelSize: 17
                    font.weight: Font.DemiBold
                    Layout.fillWidth: true
                }
                ActionButton {
                    text: "New canvas"
                    path: "M5 12 H19 M12 5 V19"
                    onClicked: {
                        if (!root.pinned) root.dismiss()
                        root.draftRequested()
                    }
                }
                ActionButton {
                    text: root.pinned ? "Unpin sidebar" : "Pin sidebar"
                    checked: root.pinned
                    path: "M7 4 H17 M9 4 V11 L5 15 H19 L15 11 V4 M12 15 V21"
                    onClicked: root.pinned = !root.pinned
                }
                ActionButton {
                    text: "Close sidebar"
                    path: "M6 6 L18 18 M6 18 L18 6"
                    onClicked: root.dismiss()
                }
            }
            TextField {
                id: find
                objectName: "explorerSearch"
                visible: !root.draftsOnly
                Layout.fillWidth: true
                Layout.preferredHeight: 40
                leftPadding: 36
                rightPadding: clearSearch.visible ? 38 : 10
                placeholderText: "Find by name or path"
                Accessible.name: placeholderText
                background: Rectangle {
                    radius: 6
                    color: find.activeFocus ? find.palette.base : find.palette.light
                    border.color: find.activeFocus ? find.palette.highlight : "transparent"
                }
                Glyph {
                    x: 6
                    anchors.verticalCenter: parent.verticalCenter
                    path: "M16 10 A6 6 0 1 1 4 10 A6 6 0 1 1 16 10 M14.5 14.5 L20 20"
                    tint: find.palette.dark
                }
                ActionButton {
                    id: clearSearch
                    objectName: "clearSearch"
                    anchors.right: parent.right
                    anchors.rightMargin: 4
                    anchors.verticalCenter: parent.verticalCenter
                    width: 36
                    height: 36
                    padding: 4
                    horizontalPadding: 4
                    visible: find.text.length > 0
                    text: "Clear search"
                    path: "M7 7 L17 17 M7 17 L17 7"
                    onClicked: root.show(false)
                }
                property bool openFirst: false
                onActiveFocusChanged: if (!activeFocus) openFirst = false
                onTextChanged: openFirst = false
                onTextEdited: delay.restart()
                Keys.onDownPressed: files.forceActiveFocus()
                onAccepted: {
                    if (!text.trim()) return
                    delay.stop()
                    openFirst = true
                    root.workspace.browse(text)
                }
                Timer { id: delay; interval: 120; onTriggered: root.workspace.browse(find.text) }
            }
            RowLayout {
                visible: root.draftsOnly
                ActionButton { text: "Back"; onClicked: root.show(false) }
                ActionButton {
                    text: "Open all drafts"
                    enabled: root.workspace.drafts.length > 0
                    onClicked: {
                        const paths = root.workspace.drafts.slice()
                        if (!root.pinned) root.dismiss()
                        for (const path of paths) root.openRequested(path)
                    }
                }
            }
            ListView {
                id: files
                Layout.fillHeight: true
                Layout.fillWidth: true
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {}
                model: {
                    const rows = root.workspace.entries
                    if (root.draftsOnly) return rows.filter(item => item.draft)
                    if (!rows.length || !rows[0].heading) return rows
                    return rows.filter((item, i) => !item.heading || item.heading === "Drafts" || !!rows[i + 1]?.path)
                }
                delegate: ItemDelegate {
                    id: row
                    required property var modelData
                    readonly property var entry: modelData
                    readonly property bool heading: !!entry.heading
                    readonly property bool details: !heading && (!!find.text || entry.depth === 0)
                    width: files.width
                    height: heading ? 36 : details ? 50 : 36
                    readonly property bool recovery: entry.heading === "Drafts"
                    enabled: !heading || recovery
                    opacity: 1
                    leftPadding: heading ? 6 : Math.min(files.width / 3, 6 + entry.depth * 15)
                    rightPadding: 8
                    hoverEnabled: true
                    highlighted: !heading && (root.workspace.current === entry.path || root.selected.includes(entry.path))
                    Accessible.name: recovery ? "Drafts and recovery" : entry.title || entry.heading
                    Accessible.description: entry.path || ""
                    ToolTip.text: entry.path || ""
                    ToolTip.visible: hovered && !heading && !drag.active
                    ToolTip.delay: 550
                    background: Rectangle {
                        radius: 5
                        color: drop.containsDrag || row.highlighted || row.hovered ? palette.button : "transparent"
                        border.width: row.visualFocus ? 2 : 0
                        border.color: palette.windowText
                    }
                    contentItem: RowLayout {
                        spacing: 6
                        Glyph {
                            visible: !row.heading
                            path: row.entry.directory
                                  ? (row.entry.expanded ? "M6 9 L12 15 L18 9" : "M9 6 L15 12 L9 18")
                                  : "M6 3 H14 L19 8 V21 H6 Z M14 3 V8 H19 M9 12 H16 M9 16 H14"
                            tint: row.highlighted ? palette.highlight : palette.dark
                        }
                        ColumnLayout {
                            spacing: 0
                            Layout.fillWidth: true
                            Label {
                                text: row.recovery ? "Drafts & recovery" : row.entry.title || row.entry.heading
                                textFormat: Text.PlainText
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                                color: row.entry.missing ? palette.brightText
                                       : row.heading ? palette.dark : row.highlighted ? palette.highlight : palette.text
                                font.weight: row.heading || row.highlighted ? Font.DemiBold : Font.Medium
                                font.pixelSize: row.heading ? 13 : 14
                            }
                            Label {
                                visible: row.details
                                text: row.entry.parentFolder || ""
                                Layout.fillWidth: true
                                elide: Text.ElideMiddle
                                font.pixelSize: 12
                                color: palette.dark
                                textFormat: Text.PlainText
                            }
                        }
                        Glyph {
                            visible: row.recovery
                            path: "M10 7 L15 12 L10 17"
                            tint: row.palette.dark
                        }
                    }
                    function activate() {
                        if (heading) root.reviewDrafts()
                        else if (entry.directory) root.workspace.expand(entry.path)
                        else root.choose(entry.path)
                    }
                    onClicked: activate()
                    Keys.onReturnPressed: activate()
                    Keys.onMenuPressed: if (!heading) root.actions(entry)
                    onPressAndHold: if (!heading) root.actions(entry)
                    TapHandler {
                        enabled: !row.heading
                        acceptedButtons: Qt.RightButton
                        onTapped: root.actions(row.entry)
                    }
                    TapHandler {
                        enabled: !row.heading && !row.entry.directory
                        acceptedModifiers: Qt.ControlModifier
                        gesturePolicy: TapHandler.ReleaseWithinBounds
                        onTapped: {
                            const path = row.entry.path
                            root.selected = root.selected.includes(path) ? root.selected.filter(p => p !== path)
                                                                        : root.selected.concat([path])
                        }
                    }
                    DragHandler {
                        id: drag
                        enabled: !row.heading && !row.entry.draft
                        target: proxy
                        onActiveChanged: {
                            if (active) {
                                proxy.path = row.entry.path
                                proxy.text = row.entry.title
                                const point = row.mapToItem(panel, centroid.position)
                                proxy.x = point.x
                                proxy.y = point.y
                                proxy.Drag.active = true
                            } else {
                                proxy.Drag.drop()
                            }
                        }
                    }
                    DropArea {
                        id: drop
                        anchors.fill: parent
                        enabled: row.entry.directory === true
                        keys: ["folio-file"]
                        onDropped: event => {
                            if (root.prepare(proxy.path))
                                root.workspace.transfer(proxy.path, root.workspace.location(row.entry.path), false)
                        }
                    }
                }
                Label {
                    anchors.centerIn: parent
                    visible: files.count === 0 || (files.count === 1 && files.model[0]?.heading === "Drafts")
                    text: root.draftsOnly ? "No saved drafts" : find.text.trim() ? "No matches"
                          : "Start a draft or open a folder."
                    color: palette.dark
                }
            }
            RowLayout {
                visible: root.selected.length > 0
                ActionButton { text: "Export " + root.selected.length; onClicked: root.send(root.selected.slice()) }
                ActionButton { text: "Clear"; onClicked: root.selected = [] }
            }
            RowLayout {
                ActionButton {
                    objectName: "openFolder"
                    text: "Open Folder"
                    path: "M3 6 H10 L12 8 H21 V19 H3 Z"
                    showName: true
                    onClicked: pinDialog.open()
                }
                Item { Layout.fillWidth: true }
                ActionButton {
                    text: "Settings"
                    path: "M3 7 H8 M12 7 H21 M3 17 H13 M17 17 H21 M8 4 H12 V10 H8 Z M13 14 H17 V20 H13 Z"
                    onClicked: root.settings()
                }
                ActionButton {
                    text: "Import and recover"
                    path: "M5 12 H5.1 M12 12 H12.1 M19 12 H19.1"
                    onClicked: more.popup()
                }
            }
            RowLayout {
                visible: root.workspace.converting
                Label { text: "Converting…"; Layout.fillWidth: true }
                ActionButton { text: "Cancel"; onClicked: root.workspace.cancel() }
            }
        }
        Label {
            id: proxy
            property string path
            Drag.keys: ["folio-file"]
            visible: Drag.active
            z: 3
            padding: 6
            textFormat: Text.PlainText
            background: Rectangle { radius: 5; color: palette.button }
        }
        Rectangle {
            anchors.right: parent.right
            width: 1
            height: parent.height
            color: palette.mid
            MouseArea {
                width: 9
                height: parent.height
                x: -4
                enabled: root.pinned
                cursorShape: Qt.SplitHCursor
                onPositionChanged: event => {
                    if (pressed) panel.preferred = Math.max(264, mapToItem(panel, event.x, event.y).x)
                }
            }
        }
    }

    FolioMenu {
        id: more
        MenuItem { text: "Review drafts and recovery"; onTriggered: root.reviewDrafts() }
        MenuItem { text: "Import .wcanvas…"; onTriggered: root.importNote() }
        MenuItem { text: "Convert library…"; onTriggered: root.convert() }
        MenuItem { text: "Recover document…"; onTriggered: root.recover() }
    }
    FolioMenu {
        id: menu
        component Choice: MenuItem {
            enabled: visible
            height: visible ? implicitHeight : 0
        }
        Choice { text: "New Document…"; visible: !!root.target.directory; onTriggered: nameDialog.ask("New Document") }
        Choice { text: "New Folder…"; visible: !!root.target.directory; onTriggered: nameDialog.ask("New Folder") }
        Choice {
            text: root.target.favorite ? "Remove from Favorites" : "Add to Favorites"
            visible: !root.target.directory && !root.target.draft
            onTriggered: root.workspace.favorite(root.target.path)
        }
        Choice {
            text: root.selected.includes(root.target.path) ? "Deselect" : "Select for export"
            visible: !root.target.directory
            onTriggered: {
                const path = root.target.path
                root.selected = root.selected.includes(path) ? root.selected.filter(p => p !== path)
                                                            : root.selected.concat([path])
            }
        }
        Choice { text: "Rename…"; visible: !root.target.draft; onTriggered: nameDialog.ask("Rename") }
        Choice { text: "Duplicate"; visible: !root.target.draft; onTriggered: {
                if (root.prepare(root.target.path)) root.workspace.duplicate(root.target.path)
            }
        }
        Choice { text: "Copy to…"; onTriggered: transfer.ask(true) }
        Choice { text: "Move to…"; visible: !root.target.draft; onTriggered: transfer.ask(false) }
        Choice { text: "Export…"; onTriggered: root.send([root.target.path]) }
        Choice { text: "Open location"; onTriggered: Qt.openUrlExternally(root.workspace.location(root.target.path)) }
        Choice { text: "Unpin folder"; visible: !!root.target.pin; onTriggered: root.workspace.unpin(root.target.path) }
        Choice {
            text: root.target.draft ? "Discard draft…" : "Move to trash…"
            palette.windowText: root.palette.brightText
            onTriggered: {
                if (root.target.draft) {
                    draftPreview.show(root.target.path, root.target.title)
                    return
                }
                confirm.message = root.workspace.confirmTrash(root.target.path)
                if (confirm.message) confirm.open()
                else root.workspace.failed("The selection is unavailable or cannot be inspected.")
            }
        }
    }
    FolioDialog {
        id: nameDialog
        parent: Overlay.overlay
        width: 430
        standardButtons: Dialog.Ok | Dialog.Cancel
        readonly property bool renaming: title === "Rename"
        readonly property bool directory: renaming ? !!root.target.directory : title === "New Folder"
        readonly property string folder: (renaming ? root.target.parentFolder : root.target.path) || ""
        function ask(action) {
            title = action
            paperNote.checked = false
            name.text = renaming ? root.target.title : ""
            open()
        }
        onOpened: { name.forceActiveFocus(); name.selectAll() }
        contentItem: ColumnLayout {
            TextField {
                id: name
                placeholderText: nameDialog.directory ? "Folder name" : "Document name"
                Accessible.name: placeholderText
                Layout.fillWidth: true
                onAccepted: if (!validation.text) nameDialog.accept()
            }
            CheckBox {
                id: paperNote
                visible: !nameDialog.directory && !nameDialog.renaming
                text: "Use paper pages"
            }
            Label {
                id: validation
                color: palette.brightText
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: nameDialog.visible ? root.workspace.nameError(nameDialog.folder, name.text, nameDialog.directory) : ""
                visible: !!text && !!name.text
                onTextChanged: if (nameDialog.visible) nameDialog.standardButton(Dialog.Ok).enabled = !text
            }
        }
        onAccepted: {
            if (renaming) {
                if (root.prepare(root.target.path)) root.workspace.rename(root.target.path, name.text)
            } else {
                const path = root.workspace.create(folder, name.text, directory, paperNote.checked)
                if (path && !directory) root.choose(path)
            }
        }
    }
    FolioDialog {
        id: draftPreview
        objectName: "draftPreview"
        parent: Overlay.overlay
        property string path
        property string draftTitle
        readonly property bool deleting: !!draftTitle
        title: deleting ? "Discard draft?" : "Saved recovery page"
        width: 460
        height: Math.min(540, parent.height - 24)
        function show(file, name) {
            path = file
            draftTitle = name
            problem.text = ""
            open()
        }
        contentItem: ColumnLayout {
            Label {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: draftPreview.deleting
                      ? draftPreview.draftTitle + "\nAll pages will be permanently deleted."
                        + (problem.text ? "" : "\nPreview of the first saved page")
                      : root.ink.pageCount > 1
                        ? "Your original stays open. Use Save page to keep this page before switching documents."
                        : "Your original stays open. Use Save As to save a new copy before switching documents."
            }
            PagePreview {
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: !problem.text
                draftPath: draftPreview.visible ? draftPreview.path : ""
                index: 0
                thumbnail: draftPreview.deleting
                onPreviewFailed: reason => problem.text = reason
            }
            Label {
                id: problem
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: !!text
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: palette.brightText
            }
            RowLayout {
                Item { Layout.fillWidth: true }
                ActionButton {
                    text: draftPreview.deleting ? "Cancel" : "Close"
                    onClicked: draftPreview.reject()
                }
                ActionButton {
                    visible: draftPreview.deleting
                    text: "Delete permanently"
                    palette.buttonText: root.palette.brightText
                    onClicked: { draftPreview.close(); root.discardRequested(draftPreview.path) }
                }
            }
        }
    }
    FolioDialog {
        id: confirm
        parent: Overlay.overlay
        property string message
        width: 430
        title: "Move to trash"
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label { text: confirm.message; textFormat: Text.PlainText; wrapMode: Text.Wrap }
        onAccepted: {
            if (root.prepare(root.target.path)) root.workspace.trash(root.target.path, message)
        }
    }
    Files.FolderDialog {
        id: pinDialog
        title: "Open Folder"
        onAccepted: root.workspace.pin(selectedFolder)
    }
    Files.FolderDialog {
        id: transfer
        property bool copy
        function ask(duplicate) { copy = duplicate; open() }
        title: copy ? "Copy to folder" : "Move to folder"
        onAccepted: if (root.prepare(root.target.path)) root.workspace.transfer(root.target.path, selectedFolder, copy)
    }
    Files.FolderDialog {
        id: library
        title: "Choose a library with native.json or index.json"
        onAccepted: destination.choose(selectedFolder)
    }
    Files.FileDialog {
        id: source
        property bool archive
        title: archive ? "Import a note" : "Recover a Folio document"
        nameFilters: archive ? ["WriteCanvas (*.wcanvas)"] : ["Folio (*.folio)"]
        onAccepted: destination.choose(selectedFile)
    }
    Files.FolderDialog {
        id: destination
        property url sourceUrl
        title: "Choose where to save converted documents"
        function choose(url) { sourceUrl = url; open() }
        onAccepted: {
            if (!root.shown) root.show(false)
            root.workspace.convert(sourceUrl, selectedFolder)
        }
    }
    Connections {
        target: root.workspace
        function onEntriesChanged() {
            if (!find.openFirst) return
            find.openFirst = false
            const first = root.workspace.entries[0]
            if (first?.path) root.choose(first.path)
        }
        function onCopied(path, directory) {
            summary.title = directory ? "Folder copied" : "Document copied"
            summary.paths = directory ? [] : [path]
            reportText.text = path
            summary.open()
        }
        function onConverted(report, folder, paths) {
            summary.title = "Conversion report"
            summary.paths = paths
            summary.folder = folder
            reportText.text = report
            summary.open()
        }
    }
    FolioDialog {
        id: summary
        parent: Overlay.overlay
        property list<string> paths
        property string folder
        width: 590
        height: Math.min(420, parent.height - 24)
        standardButtons: Dialog.Close
        contentItem: ColumnLayout {
            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                TextArea { id: reportText; readOnly: true; textFormat: Text.PlainText; wrapMode: Text.Wrap }
            }
            ActionButton {
                visible: summary.paths.length > 0
                text: summary.paths.length === 1 ? "Open document" : "Pin converted folder"
                onClicked: {
                    summary.close()
                    if (summary.paths.length === 1) root.choose(summary.paths[0])
                    else root.workspace.pin(root.workspace.location(summary.folder))
                }
            }
        }
    }
}
