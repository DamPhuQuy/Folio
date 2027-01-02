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
    color: look.desk
    FontLoader { id: nunito; source: "resources/nunito/Nunito.ttf" }
    font.family: nunito.name
    font.pixelSize: 14
    font.weight: Font.Medium

    FolioSettings {
        id: profile
        objectName: "settings"
        writing: view.sheet.writing
        onValuesChanged: {
            if (view.sheet.writing) window.pendingValues = true
            else window.applySettings(false)
        }
    }
    FolioAppearance {
        id: look
        options: profile.values
    }
    property bool pendingValues: false
    property bool pendingSettings: false
    property bool pendingFocus: false
    property string sessionLayout: "Standard"
    property string previewLayout
    readonly property string displayedLayout: previewLayout || sessionLayout
    readonly property bool sessionSidebar: sidebar.shown && sidebar.pinned
    readonly property bool focusMode: displayedLayout === "Focus"
    onActiveFocusItemChanged: if (window.focusMode && window.header.activeFocus) handle.interact()
    readonly property bool minimal: displayedLayout !== "Standard"
    readonly property bool canvasMode: view.sheet.canvasMode
    readonly property real toolInset: canvasMode ? (width < 900 ? 6 : 12) : 0
    readonly property real available: Math.min(canvasMode && minimal ? 600 : Infinity,
                                               (width - 2 * toolInset) / Math.max(1, look.scale))
    readonly property bool compact: available < 1000 || look.dense || look.scale < 1
    readonly property bool showPages: !focusMode && !canvasMode
    // The shared tooltip lives in the overlay alongside menus and dialogs.
    readonly property bool inputBlocked: textBox.visible || documents.blocked || Overlay.overlay.visibleChildren.some(
        item => item !== view.ToolTip.toolTip.contentItem.parent)
    readonly property bool writingKeys: !sidebar.editing && !sidebar.blockingInput
                                        && !(activeFocusItem instanceof TextInput)
                                        && !(activeFocusItem instanceof TextEdit)
    readonly property bool pagesOnLeft: look.options.pageSide === "Left"
    readonly property real pageMargin: showPages ? pages.width : 0
    property bool closingAfterSave: false

    function applySettings(initialize: bool) {
        const mode = look.options.layout
        // Detach the map from the live model until the next change at a safe point.
        const values = Object.assign({}, profile.values)
        look.options = values
        const paper = {size: values.paperSize, orientation: values.paperOrientation,
                       template: values.paperPattern, bg: values.paperColor, borderLines: values.paperMargins}
        filesModel.setDefaultPaper(paper)
        view.sheet.setDefaults(paper, values.alwaysDefaultPaper,
                               values.rememberLastUsed ? Object.assign({}, values, values.lastTools) : values, initialize)
        if (profile.previewing) {
            if (mode !== values.layout) previewLayout = values.layout
        } else if (previewLayout) {
            // Keep publishes the previewed mode. Revert leaves the window's own mode intact.
            if (previewLayout === values.layout) {
                sessionLayout = values.layout
                if (focusMode && sidebar.shown) sidebar.dismiss()
            }
            previewLayout = ""
        } else if (mode !== values.layout && !focusMode && values.layout !== "Focus") {
            sessionLayout = values.layout
        }
        pendingValues = false
    }
    Component.onCompleted: {
        applySettings(true)
        sessionLayout = look.options.layout
    }
    function restoreLayout(mode: string, pinned: bool) {
        if (["Focus", "Standard", "Minimal"].includes(mode)) sessionLayout = mode
        sidebar.pinned = pinned
        if (pinned && !focusMode) {
            sidebar.show(false)
            view.sheet.forceActiveFocus()
        }
    }
    function toggleFocus() {
        if (view.sheet.writing) {
            pendingFocus = !pendingFocus
            return
        }
        sessionLayout = focusMode ? (look.options.layout === "Minimal" ? "Minimal" : "Standard") : "Focus"
    }
    function openSettings() {
        if (view.sheet.writing) pendingSettings = true
        else settingsLayer.open(activeFocusItem)
    }
    Shortcut {
        sequence: "Ctrl+,"
        enabled: !settingsLayer.active && !window.inputBlocked
        onActivated: window.openSettings()
    }
    Shortcut {
        sequence: "F11"
        enabled: !window.inputBlocked
        onActivated: window.toggleFocus()
    }
    Shortcut {
        sequences: [StandardKey.Find]
        enabled: !settingsLayer.active && view.sheet.enabled && !view.placing && !view.sheet.writing
                 && (window.writingKeys || finder.editing)
        onActivated: finder.open()
    }
    Shortcut {
        sequence: "Escape"
        enabled: window.writingKeys && !finder.visible && !sidebar.shown && view.sheet.enabled
                 && (view.placing || view.sheet.guide !== InkCanvas.NoGuide
                     || view.sheet.tool >= InkCanvas.Select || window.focusMode)
        onActivated: {
            const ink = view.sheet
            if (view.placing) view.placing = false
            else if (ink.tool === InkCanvas.Select && ink.writing && ink.hasSelection) ink.cancelTransform()
            else if (ink.tool === InkCanvas.Select && (ink.hasSelection || ink.writing)) ink.clearSelection()
            else if (ink.guide !== InkCanvas.NoGuide) ink.setGuide(InkCanvas.NoGuide, Qt.point(0, 0))
            else if (ink.tool >= InkCanvas.Select) ink.tool = ink.lastPen()
            else window.toggleFocus()
        }
    }

    palette.window: look.panel
    palette.windowText: look.text
    palette.base: look.dark ? "#17161a" : "white"
    palette.text: look.text
    palette.button: look.button
    palette.buttonText: look.text
    palette.brightText: look.dark ? "#ffabb1" : "#a12b27"
    palette.dark: look.muted
    // Qt's file pickers use highlightedText on a lightly tinted row.
    palette.highlight: Qt.tint(look.panel, Qt.alpha(look.accentOn(look.panel), 0.3))
    palette.highlightedText: look.text
    contentItem.palette.highlight: look.accent
    contentItem.palette.highlightedText: look.textOn(look.accent)
    palette.light: look.button
    palette.shadow: look.dark ? "black" : look.text
    palette.mid: look.border
    palette.midlight: Qt.tint(look.button, Qt.alpha(look.text, 0.09))
    palette.placeholderText: look.muted
    palette.disabled.windowText: Qt.alpha(look.text, 0.55)

    Workspace {
        id: filesModel
        objectName: "workspace"
        drafts: view.sheet.drafts
        current: view.sheet.draft ? "" : view.sheet.filePath
        onMoved: (from, to) => view.sheet.filesMoved(from, to)
        onUnavailable: path => view.sheet.fileUnavailable(path)
        onTrashed: path => view.sheet.filesTrashed(path)
        onFailed: reason => failure.show(reason)
        onBackgroundError: reason => settingsLayer.report(reason)
        onRestored: path => {
            settingsLayer.close()
            if (path.toLowerCase().endsWith(".folio")) sidebar.choose(path)
            else Qt.openUrlExternally(location(path))
        }
    }
    Connections {
        target: view.sheet
        function onToolsEdited() {
            handle.interact()
            if (!profile.safeMode && look.options.rememberLastUsed)
                profile.setValue("lastTools", view.sheet.toolState())
        }
        function onFileOpened(path) { filesModel.recordOpen(path) }
        function onFileSaved(path) { filesModel.recordSave(path) }
    }
    Connections {
        target: view.sheet
        enabled: window.pendingValues || window.pendingFocus || window.pendingSettings
        function onWritingChanged() {
            if (view.sheet.writing) return
            if (window.pendingValues) window.applySettings(false)
            if (window.pendingFocus) {
                window.pendingFocus = false
                window.toggleFocus()
            }
            if (window.pendingSettings) {
                window.pendingSettings = false
                window.openSettings()
            }
        }
    }

    onClosing: event => {
        if (exportDialog.running) { event.accepted = false; exportDialog.showProgress(); return }
        if (textBox.visible || view.sheet.busy) { event.accepted = false; return }
        if (profile.previewing) profile.revert()
        if (!view.sheet.finishSession()) {
            event.accepted = false
            confirmClose.open()
        } else if (!profile.savePending()) {
            event.accepted = false
            unsavedSettings.open()
        }
    }

    component ToolSurface: Rectangle {
        color: look.toolbar
        radius: window.canvasMode ? 12 : 0
        border.width: window.canvasMode ? 1 : 0
        border.color: look.border
        Rectangle {
            visible: window.canvasMode
            z: -1
            anchors.fill: parent
            anchors.topMargin: 2
            anchors.bottomMargin: -2
            radius: parent.radius
            color: Qt.alpha(look.text, 0.07)
        }
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }
    }
    header: FocusScope {
        id: headerBar
        readonly property bool split: window.canvasMode && !window.minimal && window.available >= 1000
        enabled: !textBox.visible
        visible: !window.focusMode || handle.expanded
        onVisibleChanged: if (!visible && activeFocus) handle.forceActiveFocus(Qt.TabFocusReason)
        // Reuse the toolbar while only the ink changes.
        layer.enabled: visible && GraphicsInfo.api !== GraphicsInfo.Software && width * Screen.devicePixelRatio <= 4096
        layer.samples: 4
        height: visible ? Math.round((look.dense ? 46 : 52) * look.scale) + 2 * window.toolInset : 0
        ToolSurface {
            id: toolbarSurface
            objectName: "toolbarSurface"
            TapHandler { onPressedChanged: handle.interact() }
            anchors.verticalCenter: parent.verticalCenter
            x: headerBar.split ? toolRow.x + (brushes.x - 8) * toolRow.scale : (parent.width - width) / 2
            width: (headerBar.split ? brushes.width + 16 : window.available) * toolRow.scale
            height: Math.max(0, parent.height - 2 * window.toolInset)
        }
        ToolSurface {
            id: filesSurface
            visible: headerBar.split
            y: toolbarSurface.y
            x: toolRow.x - 6 * toolRow.scale
            width: (documents.controlsWidth + 12) * toolRow.scale
            height: toolbarSurface.height
        }
        ToolSurface {
            id: saveSurface
            visible: headerBar.split
            y: toolbarSurface.y
            x: toolRow.x + (saveButton.x - 6) * toolRow.scale
            width: (toolRow.width - saveButton.x + 12) * toolRow.scale
            height: toolbarSurface.height
        }
        palette.window: look.toolbar
        palette.windowText: look.textOn(look.toolbar)
        palette.buttonText: look.textOn(look.toolbar)
        palette.dark: look.secondaryOn(look.toolbar)
        palette.button: look.buttonOn(look.toolbar)
        palette.highlight: look.accentOn(look.toolbar)
        palette.highlightedText: look.textOn(look.accentOn(look.toolbar))
        Rectangle { visible: !window.canvasMode; anchors.bottom: parent.bottom; width: parent.width; height: 1; color: window.palette.mid }
        RowLayout {
            id: toolRow
            x: (parent.width - window.available * scale) / 2 + (window.compact ? 4 : 12) * scale
            y: toolbarSurface.y
            width: window.available - (window.compact ? 10 : 26)
            height: toolbarSurface.height / scale
            scale: Math.max(1, look.scale)
            transformOrigin: Item.TopLeft
            spacing: window.compact ? 4 : 10
            DocumentBar {
                id: documents
                visible: view.sheet.standalone && !window.minimal && window.available >= 725
                Layout.preferredWidth: Math.min(210, 114 + (window.available - 750) / 4)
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
                onNotice: reason => settingsLayer.report(reason)
                onPaperRequested: paperDialog.choose()
                onFindRequested: Qt.callLater(finder.open)
                onFailed: reason => failure.show(reason)
            }
            LibraryBar {
                visible: hasLibrary && !window.minimal && window.available >= 725
                id: library
                Layout.preferredWidth: Math.min(300, 146 + Math.max(0, window.available - 1000) / 3
                                                + (library.hasLibrary && window.available >= 1150 ? 26 : 0))
                Layout.minimumWidth: Layout.preferredWidth
                Layout.maximumWidth: Layout.preferredWidth
                Layout.fillHeight: true
                ink: view.sheet
                onPaperRequested: paperDialog.choose()
                onCloseRequested: window.close()
                onSettingsRequested: window.openSettings()
                onFailed: reason => failure.show(reason)
            }
            WritingTools {
                id: brushes
                readonly property real groupWidth: Math.min(636, toolRow.width - 2 * (documents.Layout.preferredWidth + 24))
                Layout.leftMargin: headerBar.split ? (toolRow.width - groupWidth) / 2 - documents.Layout.preferredWidth - toolRow.spacing
                                                   : Math.max(0, (window.available - 1180) / 2)
                Layout.minimumWidth: headerBar.split ? groupWidth : -1
                Layout.maximumWidth: headerBar.split ? groupWidth : Infinity
                documentMenu: view.sheet.standalone && !documents.visible ? documents.actions : null
                shortcutsEnabled: window.writingKeys && !view.placing
                appearance: look
                viewport: headerBar.split ? Math.min(1120, window.available) : window.available
                minimal: window.minimal
                onSettingsRequested: window.openSettings()
                onSaveRequested: library.hasLibrary ? library.saveSheet() : documents.save()
                onExportRequested: exportDialog.choose()
                onLibraryRequested: sidebar.toggle()
                Layout.fillHeight: true
                Layout.fillWidth: true
                ink: view.sheet
                onGuideRequested: kind => view.chooseGuide(kind)
                onPictureRequested: pictureFile.open()
                onPasteRequested: view.placing = true
            }
            Item { visible: headerBar.split; Layout.fillWidth: true }
            ActionButton {
                id: saveButton
                objectName: "saveButton"
                visible: !window.minimal && window.available >= 725
                text: view.sheet.readOnly && !window.compact ? "Save As" : "Save"
                hint: view.sheet.draft ? "Choose a name and folder" : "Save document"
                highlighted: view.sheet.modified || view.sheet.readOnly
                palette.buttonText: look.accentOn(look.toolbar)
                horizontalPadding: window.compact ? 8 : 14
                font.weight: Font.DemiBold
                onClicked: library.hasLibrary ? library.saveSheet() : documents.save()
            }
            ActionButton {
                objectName: "exportButton"
                visible: view.sheet.standalone && !window.minimal && window.available >= 725
                text: "Export"
                path: "M12 15V3 M6 9L12 3L18 9 M4 14V21H20V14"
                onClicked: exportDialog.choose()
            }
        }
    }

    Explorer {
        id: sidebar
        enabled: !textBox.visible
        objectName: "explorer"
        inputBlocked: window.inputBlocked
        previewing: profile.previewing
        visible: view.sheet.standalone && (!window.focusMode || handle.expanded)
        scale: Math.max(1, Math.min(look.scale, window.width * 0.48 / 264))
        onShownChanged: if (shown && window.focusMode) handle.expanded = true
        palette.window: look.sidebar
        palette.windowText: look.textOn(look.sidebar)
        palette.buttonText: look.textOn(look.sidebar)
        palette.button: look.buttonOn(look.sidebar)
        palette.dark: look.secondaryOn(look.sidebar)
        palette.highlight: look.accentOn(look.sidebar)
        palette.highlightedText: look.textOn(look.accentOn(look.sidebar))
        ink: view.sheet
        workspace: filesModel
        onOpenRequested: path => documents.check(ink.openDocument(path))
        onDraftRequested: documents.check(ink.newDocument())
        onDiscardRequested: path => documents.check(ink.discardDraft(path))
        onExportRequested: paths => exportDialog.choose([], paths)
        onDismissed: ink.forceActiveFocus()
        onSettingsRequested: window.openSettings()
    }

    ToolSurface {
        visible: window.canvasMode && tabs.visible
        anchors.fill: tabs
        z: 1
    }
    ListView {
        id: tabs
        z: 2
        enabled: !textBox.visible
        objectName: "tabs"
        anchors.left: parent.left
        anchors.leftMargin: sidebar.inset + (window.canvasMode ? 14 : 0)
        anchors.right: parent.right
        anchors.rightMargin: window.canvasMode ? Math.max(14, parent.width - anchors.leftMargin - count * tabWidth) : 0
        readonly property real tabWidth: window.compact ? 156 : 192
        height: visible ? Math.max(look.dense ? 32 : 36, Math.round(36 * look.scale)) : 0
        visible: view.sheet.standalone && !window.focusMode && look.options.tabBar !== "Hidden"
                 && (count > 1 || look.options.tabBar === "Always")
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
            width: Math.min(tabs.tabWidth, Math.max(128, Math.floor(tabs.width / tabs.count)))
            height: tabs.height
            radius: window.canvasMode ? 10 : 0
            color: !active ? "transparent" : window.canvasMode ? window.palette.button : window.palette.window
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
                    color: tab.active ? look.accentOn(look.panel) : look.secondaryOn(look.desk)
                }
                background: Rectangle {
                    color: tabButton.hovered ? window.palette.button : "transparent"
                    border.width: tabButton.visualFocus ? 2 : 0
                    border.color: look.text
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
        z: 2
        enabled: !textBox.visible
        anchors.left: parent.left
        anchors.leftMargin: sidebar.inset
        anchors.right: parent.right
        anchors.top: tabs.bottom
        visible: view.sheet.standalone && !!view.sheet.error
        height: visible ? message.implicitHeight + 8 : 0
        color: window.palette.light
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }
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
                ActionButton {
                    visible: !!view.sheet.recovery
                    text: "View recovery"
                    onClicked: sidebar.previewRecovery()
                }
            }
        }
    }

    PageView {
        id: view
        anchors.fill: parent
        anchors.topMargin: window.canvasMode ? -window.header.height : tabs.height + warning.height + (window.compact ? 8 : 12)
        anchors.rightMargin: window.pagesOnLeft ? balancedMargin : window.pageMargin
        anchors.leftMargin: window.pagesOnLeft ? sidebar.inset + window.pageMargin : Math.max(sidebar.inset, balancedMargin)
        anchors.bottomMargin: window.focusMode && !window.canvasMode ? handle.height : 0
        readonly property real balancedMargin: Math.min(window.pageMargin,
            Math.max(0, window.width - window.pageMargin - sheet.implicitWidth - 24))
        sheet.writingOptions: look.options
        sheet.adaptivePaper: look.dark && look.options.adaptivePaper
        headerHeight: window.header.height
        controlsTop: canvasMode ? headerHeight + tabs.height + warning.height : 0
        controlsBottom: canvasMode ? (window.focusMode ? handle.height : pages.height + 14) : 0
        sheet.inputExclusions: [exportDialog.progressItem, toolbarSurface, filesSurface, saveSurface,
                                tabs, warning, zoomSurface, handle, finder, overview]
        sheet.selectionControls: selectionTools
        findHit: finder.hit
        onPasteFailed: reason => failure.show(reason, sheet.hasCutSource())
        onNotice: message => settingsLayer.report(message)
        blocked: sidebar.blockingInput || window.inputBlocked
        typing: textBox.visible
        onFailed: reason => failure.show(reason)
    }

    MiniMap {
        id: overview
        visible: window.canvasMode && pages.mapVisible && !window.focusMode && !textBox.visible
        pageView: view
        appearance: look
        anchors.left: pages.left
        anchors.bottom: pages.top
        anchors.bottomMargin: 8
    }

    SelectionTools {
        id: selectionTools
        anchors.fill: view
        pageView: view
        appearance: look
        shortcutsEnabled: window.writingKeys
        onFailed: reason => failure.show(reason)
        onNotice: reason => settingsLayer.report(reason)
    }

    FindBar {
        id: finder
        pageView: view
        appearance: look
        anchors.right: view.right
        anchors.top: view.top
        anchors.rightMargin: 12
        anchors.topMargin: view.controlsTop + 8
    }

    ToolSurface {
        id: zoomSurface
        visible: window.canvasMode && pages.visible
        anchors.fill: pages
    }
    PageControls {
        id: pages
        visible: !window.focusMode
        x: window.canvasMode ? sidebar.inset + 14 : window.pagesOnLeft ? sidebar.inset : parent.width - width
        y: window.canvasMode ? parent.height - height - 14 : (parent.height + warning.height + tabs.height - height) / 2
        leftSide: window.pagesOnLeft
        uiScale: look.scale
        iconSize: look.iconSize
        availableHeight: parent.height - warning.height - tabs.height
        minimumZoom: view.minimumZoom
        readonly property color surface: window.canvasMode ? look.toolbar : look.desk
        palette.windowText: look.textOn(surface)
        palette.dark: look.secondaryOn(surface)
        palette.button: look.buttonOn(surface)
        ink: view.sheet
        onPaperRequested: paperDialog.choose()
        onZoomRequested: factor => view.zoomBy(factor)
        onFitRequested: view.fitContent()
        onPagesRequested: thumbnails.open()
        onFailed: reason => failure.show(reason)
    }

    FocusControls {
        enabled: !textBox.visible
        id: handle
        visible: window.focusMode
        onVisibleChanged: if (!visible && activeFocus) view.sheet.forceActiveFocus()
        position: look.options.focusPosition
        writing: visible && view.sheet.writing
        sidebarOpen: sidebar.shown
        palette.buttonText: look.textOn(window.canvasMode && !view.sheet.adaptivePaper && !hovered && !down
                                        ? "white" : look.desk)
        onExitRequested: window.toggleFocus()
    }
    SettingsOverlay {
        id: settingsLayer
        anchors.fill: parent
        anchors.topMargin: warning.height + tabs.height
        z: 20
        model: profile
        files: filesModel
        sheet: view.sheet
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

    TextEditor {
        id: textBox
        anchors.fill: view
        anchors.topMargin: view.controlsTop
        anchors.bottomMargin: view.controlsBottom
        pageView: view
        appearance: look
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
        property bool afterCut
        function show(message, cut = false) { reason = message; afterCut = cut; open() }
        width: 420
        title: afterCut ? "Could not paste" : "Folio"
        standardButtons: Dialog.Ok
        contentItem: ColumnLayout {
            Label {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: failure.reason
            }
            Label {
                visible: failure.afterCut
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: "To recover without undoing later edits, open Settings → Storage & Recovery → Pages before Cut."
            }
            ActionButton {
                objectName: "returnToCut"
                visible: failure.afterCut
                text: "Return to source page"
                onClicked: {
                    failure.close()
                    if (!view.sheet.returnToCut()) failure.show(view.sheet.error)
                }
            }
        }
    }
    FolioDialog {
        id: unsavedSettings
        objectName: "unsavedSettings"
        width: 480
        title: "Settings are still unsaved"
        standardButtons: Dialog.Retry | Dialog.Cancel | Dialog.Discard
        onOpened: standardButton(Dialog.Discard).text = "Exit without saving settings"
        contentItem: Label {
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: profile.error
        }
        onAccepted: Qt.callLater(() => window.close())
        onDiscarded: {
            profile.discardPending()
            Qt.callLater(() => window.close())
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
