pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs as Files

ApplicationWindow {
    id: window
    title: view.sheet.draft ? "Folio" : view.sheet.noteTitle + " — Folio"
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
    property bool closingAfterSave: false

    Workspace {
        id: filesModel
        objectName: "workspace"
        drafts: view.sheet.drafts
        current: view.sheet.draft ? "" : view.sheet.filePath
        onMoved: (from, to) => view.sheet.filesMoved(from, to)
        onUnavailable: path => view.sheet.fileUnavailable(path)
        onTrashed: path => view.sheet.filesTrashed(path)
        onFailed: reason => failure.show(reason)
    }
    Connections {
        target: view.sheet
        function onFileOpened(path) { filesModel.recordOpen(path) }
        function onFileSaved(path) { filesModel.recordSave(path) }
    }

    onClosing: event => {
        if (exportDialog.running) { event.accepted = false; exportDialog.showProgress(); return }
        if (textBox.visible || view.sheet.busy) { event.accepted = false; return }
        if (!view.sheet.finishSession()) {
            event.accepted = false
            confirmClose.open()
        }
    }

    header: Rectangle {
        height: 52
        color: window.palette.window
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: window.palette.mid }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: window.compact ? 4 : 12
            anchors.rightMargin: window.compact ? 6 : 14
            spacing: window.compact ? 4 : 10
            DocumentBar {
                id: documents
                visible: view.sheet.standalone
                Layout.preferredWidth: Math.min(210, 114 + (window.width - 750) / 4)
                Layout.minimumWidth: Layout.preferredWidth
                Layout.maximumWidth: Layout.preferredWidth
                Layout.fillHeight: true
                ink: view.sheet
                workspace: filesModel
                explorer: sidebar
                exports: exportDialog
                onSaved: {
                    if (window.closingAfterSave) window.close()
                    window.closingAfterSave = false
                }
                onCanceled: window.closingAfterSave = false
                onPaperRequested: paperDialog.choose()
                onFailed: reason => failure.show(reason)
            }
            LibraryBar {
                visible: hasLibrary
                id: library
                Layout.preferredWidth: Math.min(300, 146 + Math.max(0, window.width - 1000) / 3
                                                + (library.hasLibrary && window.width >= 1150 ? 26 : 0))
                Layout.minimumWidth: Layout.preferredWidth
                Layout.maximumWidth: Layout.preferredWidth
                Layout.fillHeight: true
                ink: view.sheet
                onPaperRequested: paperDialog.choose()
                onCloseRequested: window.close()
                onFailed: reason => failure.show(reason)
            }
            WritingTools {
                Layout.leftMargin: Math.max(0, (window.width - 1180) / 2)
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
                text: view.sheet.readOnly && !window.compact ? "Save As" : "Save"
                hint: view.sheet.draft ? "Choose a name and folder" : "Save document"
                highlighted: view.sheet.modified || view.sheet.readOnly
                palette.buttonText: window.palette.highlight
                horizontalPadding: window.compact ? 8 : 14
                font.weight: Font.DemiBold
                onClicked: library.hasLibrary ? library.saveSheet() : documents.save()
            }
            ActionButton {
                objectName: "exportButton"
                visible: view.sheet.standalone
                text: "Export"
                showName: window.width >= 1180
                path: "M12 15V3 M6 9L12 3L18 9 M4 14V21H20V14"
                onClicked: exportDialog.choose()
            }
        }
    }

    Explorer {
        id: sidebar
        objectName: "explorer"
        visible: view.sheet.standalone
        ink: view.sheet
        workspace: filesModel
        onOpenRequested: path => documents.check(ink.openDocument(path))
        onDraftRequested: documents.check(ink.newDocument())
        onDiscardRequested: path => documents.check(ink.discardDraft(path))
        onExportRequested: paths => exportDialog.choose([], paths)
        onDismissed: ink.forceActiveFocus()
    }

    ListView {
        id: tabs
        objectName: "tabs"
        anchors.left: parent.left
        anchors.leftMargin: sidebar.inset
        anchors.right: parent.right
        height: visible ? 36 : 0
        visible: view.sheet.standalone && count > 1
        clip: true
        orientation: ListView.Horizontal
        currentIndex: view.sheet.tabIndex
        onWidthChanged: if (visible) positionViewAtIndex(currentIndex, ListView.Contain)
        model: view.sheet.tabs
        delegate: Rectangle {
            required property int index
            required property string modelData
            id: tab
            readonly property bool active: index === view.sheet.tabIndex
            width: Math.min(window.compact ? 156 : 192, Math.max(128, Math.floor(tabs.width / tabs.count)))
            height: tabs.height
            color: active ? window.palette.window : "transparent"
            ToolButton {
                anchors.fill: parent
                anchors.rightMargin: 36
                id: tabButton
                leftPadding: 12
                text: tab.modelData
                Accessible.role: Accessible.PageTab
                Accessible.selected: tab.active
                contentItem: Label {
                    text: tabButton.text
                    textFormat: Text.PlainText
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                    font.weight: tab.active ? Font.Bold : Font.Medium
                    color: tab.active ? window.palette.highlight : window.palette.dark
                }
                background: Rectangle {
                    color: tabButton.hovered ? window.palette.button : "transparent"
                    border.width: tabButton.visualFocus ? 2 : 0
                    border.color: window.plum
                }
                ToolTip.text: view.sheet.tabPaths[tab.index] || "Draft"
                ToolTip.visible: hovered
                ToolTip.delay: 400
                onClicked: documents.check(view.sheet.activateTab(tab.index))
            }
            ActionButton {
                anchors.right: parent.right
                width: 36
                path: "M7 7L17 17M17 7L7 17"
                text: "Close tab"
                Accessible.name: "Close " + tab.modelData
                onClicked: documents.check(view.sheet.closeTab(tab.index))
            }
        }
    }

    Rectangle {
        id: warning
        anchors.left: parent.left
        anchors.leftMargin: sidebar.inset
        anchors.right: parent.right
        anchors.top: tabs.bottom
        visible: view.sheet.standalone && !!view.sheet.error
        height: visible ? message.implicitHeight + 8 : 0
        color: window.palette.light
        GridLayout {
            id: message
            anchors.fill: parent
            anchors.margins: 4
            columns: width < 640 ? 1 : 2
            rowSpacing: 0
            Label {
                Layout.fillWidth: true
                text: view.sheet.error
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: palette.brightText
                TapHandler { onTapped: failure.show(view.sheet.error) }
            }
            RowLayout {
                spacing: message.columns === 1 ? 0 : 4
                ActionButton { visible: view.sheet.modified; text: "Retry"; onClicked: documents.check(view.sheet.save()) }
                ActionButton { text: "Save As…"; onClicked: documents.save(true) }
                ActionButton { text: "Save page…"; visible: view.sheet.pageCount > 1; onClicked: documents.save(true, true) }
                ActionButton {
                    visible: !!view.sheet.filePath
                    text: "Reload"
                    enabled: !view.sheet.modified || !!view.sheet.recovery
                    onClicked: documents.check(view.sheet.reload())
                }
                ActionButton { visible: !!view.sheet.recovery; text: "Drafts"; onClicked: sidebar.reviewDrafts() }
            }
        }
    }

    PageView {
        id: view
        anchors.fill: parent
        anchors.topMargin: tabs.height + warning.height + (window.compact ? 8 : 12)
        anchors.rightMargin: pages.width
        anchors.leftMargin: Math.max(sidebar.inset, Math.min(pages.width, Math.max(0, window.width - pages.width - sheet.implicitWidth - 24)))
        headerHeight: window.header.height
        sheet.inputExclusion: exportDialog.progressItem
        blocked: sidebar.blockingInput || documents.blocked
        onFailed: reason => failure.show(reason)
    }

    PageControls {
        id: pages
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: (warning.height + tabs.height) / 2
        ink: view.sheet
        onPaperRequested: paperDialog.choose()
        onZoomRequested: factor => view.zoomBy(factor)
        onPagesRequested: thumbnails.open()
        onFailed: reason => failure.show(reason)
    }

    PagesPanel {
        id: thumbnails
        ink: view.sheet
        continuous: view.continuous
        onModeRequested: view.changeMode()
        onExportRequested: selection => exportDialog.choose(selection)
        onPaperRequested: paperDialog.choose()
        onFailed: reason => failure.show(reason)
    }
    ExportDialog {
        id: exportDialog
        ink: view.sheet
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
            view.contentX = 0
            view.reflow()
            view.reveal(view.sheet.pageIndex)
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
        title: "Changes are still unsaved"
        standardButtons: Dialog.Save | Dialog.Cancel
        contentItem: Label {
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: view.sheet.error
        }
        onAccepted: {
            if (library.hasLibrary) window.close()
            else { window.closingAfterSave = true; documents.save(true) }
        }
    }
}
