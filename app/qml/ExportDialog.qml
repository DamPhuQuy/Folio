pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs as Files

Item {
    id: root
    anchors.fill: parent
    required property WritingSheet ink
    readonly property alias progressItem: progress
    readonly property bool running: exporter.running
    readonly property bool merged: merge.visible && merge.checked
    property bool batch
    property bool clean
    property bool configuring
    property url folder
    onFolderChanged: refresh(index)
    property var plan: ({})
    property int index: 0
    property string summary
    property list<string> details
    property list<url> written
    property bool retry
    readonly property list<string> formats: ["pdf", "png", "jpg"]

    function choose(selection = [], paths = [], editable = false) {
        if (running) {
            showProgress()
            return
        }
        progress.visible = false
        configuring = true
        clean = editable
        batch = paths.length > 0
        if (!dialog.visible) {
            const defaults = exporter.defaults()
            format.currentIndex = Math.max(0, formats.indexOf(defaults.format))
            background.checked = defaults.background !== false
            pattern.checked = defaults.pattern !== false
            folder = defaults.destination
            merge.checked = false
        }
        collision.currentIndex = 0
        scope.model = selection.length ? ["Current page", "Whole document", "Selected pages", "Page range"]
                                       : ["Current page", "Whole document", "Page range"]
        scope.currentIndex = selection.length ? 2 : 1
        range.text = ""
        filename.text = exporter.prepare(ink, selection, paths) + (editable ? " (shared)" : "")
        configuring = false
        dialog.open()
        refresh()
    }

    function shareCopy() { choose([], [], true) }
    function showProgress() { progress.visible = true }
    function refresh(page = 0) {
        if (configuring || !dialog.visible || running) return
        plan = exporter.plan(scope.custom ? 3 : scope.currentIndex, range.text, clean ? "folio" : formats[format.currentIndex],
                             filename.text, merged, background.checked, pattern.checked,
                             collision.currentIndex === 0 ? folder : "")
        issue.text = plan.error || ""
        flip(page)
    }

    function flip(page) {
        index = page
        caption.text = plan.error ? "" : exporter.preview(index)
    }

    Files.FolderDialog {
        id: destination
        title: "Export to folder"
        onAccepted: root.folder = selectedFolder
    }

    FolioDialog {
        id: dialog
        objectName: "exportDialog"
        title: root.clean ? "Share editable copy" : "Export"
        width: Math.min(root.width - 24, 800)
        height: Math.min(root.height - 20, 560)
        onRejected: exporter.clear()
        contentItem: ColumnLayout {
            spacing: 8
            RowLayout {
                Layout.fillHeight: true
                spacing: 20
                ColumnLayout {
                    Layout.preferredWidth: 288
                    Layout.fillHeight: true
                    Rectangle {
                        Layout.fillHeight: true
                        Layout.fillWidth: true
                        color: dialog.palette.button
                        radius: 5
                        Exporter {
                            id: exporter
                            objectName: "exporter"
                            visible: !root.plan.error
                            anchors.fill: parent
                            anchors.margins: 12
                            onDocumentsChosen: paths => root.choose([], paths)
                            onPreviewReady: (error) => {
                                if (error && !root.plan.error) caption.text += " — " + error
                            }
                            onFinished: (summary, details, written, retry) => {
                                root.summary = summary
                                root.details = details
                                root.written = written
                                root.retry = retry
                            }
                        }
                    }
                    Label {
                        id: caption
                        Layout.fillWidth: true
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                        horizontalAlignment: Text.AlignHCenter
                        ToolTip.text: text
                        ToolTip.visible: truncated && hover.hovered
                        HoverHandler { id: hover }
                    }
                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        visible: root.batch || !root.ink.canvasMode
                        ActionButton {
                            text: "Previous page"
                            path: "M15 6 L9 12 L15 18"
                            enabled: !root.plan.error && root.index > 0
                            onClicked: root.flip(root.index - 1)
                        }
                        Label { text: (root.plan.pages ? root.index + 1 : 0) + " / " + (root.plan.pages || 0) }
                        ActionButton {
                            text: "Next page"
                            path: "M9 6 L15 12 L9 18"
                            enabled: root.index + 1 < (root.plan.pages || 0)
                            onClicked: root.flip(root.index + 1)
                        }
                    }
                }
                ScrollView {
                    id: controls
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumWidth: 330
                    contentWidth: availableWidth
                    clip: true
                    ColumnLayout {
                        width: controls.availableWidth - 12
                        spacing: 8
                        RowLayout {
                            visible: !root.clean
                            FolioMenu.Choice {
                                id: format
                                objectName: "exportFormat"
                                Layout.fillWidth: true
                                Accessible.name: "Format"
                                model: ["PDF", "PNG", "JPEG"]
                                onActivated: root.refresh()
                            }
                            ActionButton { text: "Choose documents…"; onClicked: exporter.chooseDocuments() }
                        }
                        FolioMenu.Choice {
                            id: scope
                            objectName: "exportScope"
                            readonly property bool custom: currentIndex === count - 1
                            Layout.fillWidth: true
                            visible: !root.batch && !root.clean && !root.ink.canvasMode
                            Accessible.name: "Page scope"
                            onActivated: root.refresh()
                        }
                        TextField {
                            id: range
                            objectName: "exportRange"
                            Layout.fillWidth: true
                            visible: scope.visible && scope.custom
                            placeholderText: "1–5, 8, 12–15"
                            Accessible.name: "Page range"
                            onTextEdited: root.refresh()
                        }
                        CheckBox {
                            id: merge
                            visible: root.batch && format.currentIndex === 0
                            text: "Merge into one PDF in this order"
                            onClicked: root.refresh()
                        }
                        ListView {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 80
                            visible: root.batch
                            clip: true
                            model: root.plan.order || []
                            ScrollBar.vertical: ScrollBar {}
                            delegate: Label {
                                required property int index
                                required property string modelData
                                width: ListView.view.width - 10
                                textFormat: Text.PlainText
                                text: (index + 1) + ". " + modelData
                                elide: Text.ElideMiddle
                            }
                        }
                        RowLayout {
                            visible: !root.clean && (root.batch || !root.ink.canvasMode)
                            CheckBox { id: background; text: "Paper background"; onClicked: root.refresh() }
                            CheckBox { id: pattern; text: "Lines and pattern"; onClicked: root.refresh() }
                        }
                        Label {
                            Layout.fillWidth: true
                            visible: !root.clean && !root.batch && root.ink.canvasMode
                            wrapMode: Text.Wrap
                            text: "Includes all writing on the canvas, even outside the current view."
                        }
                        Label {
                            Layout.fillWidth: true
                            visible: root.clean
                            wrapMode: Text.Wrap
                            text: "The copy includes every page. It leaves out deleted items and history. Recipients can move objects and reveal what they cover. Delete sensitive objects before sharing."
                        }
                        TextField {
                            id: filename
                            objectName: "exportName"
                            visible: !root.batch || root.merged || (root.plan.order?.length ?? 1) === 1
                            Layout.fillWidth: true
                            placeholderText: "File name"
                            Accessible.name: "File name without extension"
                            onTextEdited: root.refresh(root.index)
                        }
                        RowLayout {
                            ActionButton {
                                text: "Save in…"
                                onClicked: { destination.currentFolder = root.folder; destination.open() }
                            }
                            Label {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                text: exporter.localPath(root.folder)
                                elide: Text.ElideMiddle
                                ToolTip.text: text
                                ToolTip.visible: truncated && folderHover.hovered
                                HoverHandler { id: folderHover }
                            }
                        }
                        RowLayout {
                            visible: !root.clean
                            Label { text: "Existing files" }
                            FolioMenu.Choice {
                                id: collision
                                Layout.fillWidth: true
                                Accessible.name: "Existing files"
                                model: ["Keep both", "Skip", "Replace"]
                                onActivated: root.refresh(root.index)
                            }
                        }
                    }
                }
            }
            Label {
                id: issue
                objectName: "exportIssue"
                Layout.fillWidth: true
                visible: text.length > 0
                color: palette.brightText
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
            RowLayout {
                Label {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    text: root.plan.files ? (root.plan.renamed ? "Name conflict • " : "")
                                            + (root.plan.files.length > 1 ? root.plan.files.length + " files • " : "")
                                            + root.plan.files[0] : ""
                    ToolTip.text: text
                    ToolTip.visible: truncated && nameHover.hovered
                    HoverHandler { id: nameHover }
                }
                ActionButton {
                    visible: (root.plan.files?.length ?? 0) > 1
                    text: "View files"
                    onClicked: results.open()
                }
                ActionButton { text: "Cancel"; onClicked: dialog.reject() }
                ActionButton {
                    objectName: "confirmExport"
                    text: root.clean ? "Create copy" : "Export"
                    horizontalPadding: 18
                    highlighted: true
                    enabled: !root.plan.error && !root.running
                    onClicked: {
                        issue.text = exporter.start(root.ink, root.folder, collision.currentIndex)
                        if (!issue.text) {
                            dialog.accept()
                            root.showProgress()
                        }
                    }
                }
            }
        }
    }

    // Modal overlays suspend the pen. Keep progress in the window's normal item tree.
    Pane {
        id: progress
        objectName: "exportProgress"
        visible: false
        x: parent.width - width - 16
        y: parent.height - height - 16
        width: 460
        background: Rectangle { color: dialog.palette.window; radius: 8; border.color: dialog.palette.mid }
        contentItem: ColumnLayout {
            ProgressBar { Layout.fillWidth: true; visible: root.running; value: exporter.progress }
            RowLayout {
                Label {
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                    text: root.running ? "Exporting " + exporter.activity : root.summary
                }
                ActionButton { visible: root.running; text: "Cancel"; onClicked: exporter.cancel() }
                ActionButton { visible: !root.running; text: "Results"; onClicked: results.open() }
                ActionButton {
                    visible: !root.running
                    text: "Dismiss"
                    onClicked: { progress.visible = false; exporter.clear() }
                }
            }
        }
    }

    FolioDialog {
        id: results
        title: dialog.visible ? "Files to export" : root.summary
        width: 650
        height: Math.min(root.height - 24, 420)
        contentItem: ColumnLayout {
            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 8
                ScrollBar.vertical: ScrollBar {}
                model: dialog.visible ? root.plan.files : root.details
                delegate: RowLayout {
                    id: result
                    required property int index
                    required property string modelData
                    readonly property int fileIndex: index - (root.details.length - root.written.length)
                    width: ListView.view.width - 12
                    Label {
                        Layout.fillWidth: true
                        text: result.modelData
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                    }
                    ActionButton {
                        visible: !dialog.visible && result.fileIndex >= 0
                        text: "Open"
                        Accessible.name: "Open " + result.modelData
                        onClicked: Qt.openUrlExternally(root.written[result.fileIndex])
                    }
                }
            }
            RowLayout {
                ActionButton { visible: !dialog.visible; text: "Open folder"; onClicked: Qt.openUrlExternally(root.folder) }
                Item { Layout.fillWidth: true }
                ActionButton {
                    visible: root.retry && !dialog.visible
                    text: "Retry failed"
                    highlighted: true
                    onClicked: { results.close(); exporter.retry() }
                }
                ActionButton { text: "Close"; onClicked: results.close() }
            }
        }
    }
}
