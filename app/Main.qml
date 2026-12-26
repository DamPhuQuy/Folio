pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs as Files
import QtQuick.Shapes

ApplicationWindow {
    id: window
    title: hasLibrary ? ink.titles[ink.noteIndex] + " — Folio" : "Folio"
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
    readonly property bool mac: Qt.platform.os === "osx"

    Shortcut {
        sequences: [StandardKey.Undo]
        enabled: ink.enabled && ink.canUndo
        onActivated: ink.undo()
    }
    Shortcut {
        sequences: window.mac ? ["Ctrl+Shift+Z"] : ["Ctrl+Y", "Ctrl+Shift+Z"]
        enabled: ink.enabled && ink.canRedo
        onActivated: ink.redo()
    }
    Shortcut {
        sequence: "E"
        autoRepeat: false
        enabled: ink.enabled && !penSize.pressed
        onActivated: ink.tool = ink.tool === InkCanvas.Eraser ? ink.lastPen : InkCanvas.Eraser
    }
    Shortcut { sequence: "H"; enabled: ink.enabled; onActivated: ink.tool = InkCanvas.Highlighter }
    Shortcut {
        sequence: "P"
        autoRepeat: false
        enabled: ink.enabled
        onActivated: ink.tool = ink.tool === InkCanvas.Laser ? ink.lastPen : InkCanvas.Laser
    }
    Shortcut { sequence: "S"; enabled: ink.enabled; onActivated: ink.tool = InkCanvas.Select }
    Shortcut { sequence: "T"; enabled: ink.enabled; onActivated: ink.tool = InkCanvas.Text }
    Shortcut { sequence: "L"; enabled: ink.enabled; onActivated: ink.tool = InkCanvas.Line }
    Shortcut { sequence: "R"; enabled: ink.enabled; onActivated: ink.tool = InkCanvas.Rectangle }
    Shortcut { sequence: "O"; enabled: ink.enabled; onActivated: ink.tool = InkCanvas.Ellipse }
    Shortcut { sequences: [StandardKey.Paste]; enabled: ink.enabled; onActivated: window.placePicture("") }
    Shortcut {
        sequences: ["Delete", "Backspace"]
        enabled: ink.enabled && ink.hasSelection
        onActivated: ink.deleteSelection()
    }
    Shortcut {
        sequence: "Escape"
        enabled: ink.enabled && (ink.tool >= InkCanvas.Select || ink.guide !== InkCanvas.NoGuide)
        onActivated: {
            if (ink.guide !== InkCanvas.NoGuide) ink.setGuide(InkCanvas.NoGuide, Qt.point(0, 0))
            else if (ink.tool === InkCanvas.Select) ink.clearSelection()
            else ink.tool = ink.lastPen
        }
    }

    component Glyph: Shape {
        id: glyph
        required property string path
        required property color tint
        implicitWidth: 24
        implicitHeight: 24
        ShapePath {
            fillColor: "transparent"
            strokeColor: glyph.tint
            strokeWidth: 1.8
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: glyph.path }
        }
    }

    component Tool: ToolButton {
        id: button
        required property string path
        required property string hint
        property int toolIndex: -1
        property bool showName: false
        readonly property color tint: checked ? "white" : window.navy
        checkable: toolIndex >= 0
        autoExclusive: checkable
        checked: ink.tool === toolIndex
        onClicked: if (checkable) ink.tool = toolIndex
        horizontalPadding: window.width < 1320 ? 6 : 10
        focusPolicy: Qt.StrongFocus
        Accessible.name: text
        Accessible.description: hint
        ToolTip.text: hint
        ToolTip.visible: hovered
        ToolTip.delay: 600
        contentItem: Row {
            spacing: 6
            opacity: button.enabled ? 1 : 0.42
            Glyph {
                anchors.verticalCenter: parent.verticalCenter
                path: button.path
                tint: button.tint
            }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                visible: window.width >= (button.checkable ? 1130 : 1500) || button.showName
                text: button.text
                color: button.tint
                font.weight: Font.DemiBold
            }
        }
        background: Rectangle {
            implicitHeight: 42
            radius: 8
            color: button.checked ? window.teal : button.down ? "#dbe6e8"
                : button.hovered ? "#edf3f4" : "transparent"
            border.color: window.navy
            border.width: button.visualFocus ? 2 : 0
        }
    }

    header: Rectangle {
        height: 66
        color: "#ffffff"
        Accessible.role: Accessible.ToolBar
        Accessible.name: "Writing tools"

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: window.gutter
            anchors.rightMargin: window.gutter
            spacing: 4

            RowLayout {
                visible: window.width >= 1180
                spacing: 7
                Image {
                    source: "folio.png"
                    sourceSize: Qt.size(36, 36)
                    Accessible.ignored: true
                }
                Label {
                    text: "Folio"
                    font.pixelSize: 18
                    font.weight: Font.Bold
                    font.letterSpacing: -0.5
                    color: window.navy
                }
            }

            Item { Layout.fillWidth: true }
            Tool {
                toolIndex: InkCanvas.Calligraphy
                text: "Calligraphy"
                hint: "Thin upstrokes, thick downstrokes. Press harder for a wider line."
                path: "M3 21 L6 10 L14 7 L17 10 L14 18 Z M3 21 L9 15 M9 14 A1 1 0 1 1 10 15 M13 6 L16 3 L21 8 L18 11 Z"
            }
            Tool {
                toolIndex: InkCanvas.Pen
                text: "Pen"
                hint: "Write with a constant stroke thickness"
                path: "M3 21 L5 15 L16 4 Q18 2 20 4 Q22 6 20 8 L9 19 Z M5 15 L9 19 M14 6 L18 10"
            }
            Tool {
                objectName: "highlighter"
                toolIndex: InkCanvas.Highlighter
                text: "Highlighter"
                hint: "Highlight with translucent ink (H)"
                path: "M10 15 L6 11 L15 2 L22 9 L13 18 Z M7 12 L3 16 L8 16 L10 15 M3 21 H17"
            }
            Tool {
                toolIndex: InkCanvas.Eraser
                text: "Eraser"
                hint: "Erase whole strokes or parts of handwriting (E)"
                path: "M8 20 L3.5 15.5 Q2 14 3.5 12.5 L12 4 Q13.5 2.5 15 4 L20 9 Q21.5 10.5 20 12 L12 20 H8 M7 9 L15 17 M12 20 H21"
            }
            Tool {
                objectName: "selectInk"
                toolIndex: InkCanvas.Select
                text: "Select"
                hint: "Tap a stroke or drag around several strokes (S)"
                path: "M8 3 H4 Q3 3 3 4 V8 M12 3 H15 M20 3 Q21 3 21 4 V8 M3 12 V15 M3 19 V20 Q3 21 4 21 H8 M11 11 L21 15 L17 17 L15 21 Z"
            }
            Tool {
                objectName: "guidesButton"
                checked: ink.guide !== InkCanvas.NoGuide || ink.tool === InkCanvas.Laser
                text: "Guides"
                hint: "Ruler, protractor and laser pointer"
                path: "M2 15 L15 2 L22 9 L9 22 Z M6 11 L9 14 M9 8 L11 10 M12 5 L15 8"
                onClicked: guides.open()
                Menu {
                    id: guides
                    y: parent.height + 5
                    width: 232
                    function choose(kind: int) {
                        ink.tool = ink.lastPen
                        if (kind !== InkCanvas.NoGuide && Math.min(ink.width, ink.height) * ink.scale < 200)
                            view.zoomBy(0)
                        const center = ink.mapFromItem(view, view.width / 2, Math.min(view.height, view.contentHeight) / 2)
                        ink.setGuide(kind, center)
                    }
                    MenuItem { objectName: "showRuler"; text: "Ruler"; onTriggered: guides.choose(InkCanvas.Ruler) }
                    MenuItem { objectName: "showProtractor"; text: "Protractor"; onTriggered: guides.choose(InkCanvas.Protractor) }
                    MenuItem { text: "Rotate left 10°"; enabled: ink.guide !== InkCanvas.NoGuide; onTriggered: ink.turnGuide(-10) }
                    MenuItem { text: "Rotate right 10°"; enabled: ink.guide !== InkCanvas.NoGuide; onTriggered: ink.turnGuide(10) }
                    MenuItem { text: "Hide guide   (Esc)"; enabled: ink.guide !== InkCanvas.NoGuide; onTriggered: guides.choose(InkCanvas.NoGuide) }
                    MenuSeparator {}
                    MenuItem { text: "Laser pointer   (P)"; onTriggered: ink.tool = InkCanvas.Laser }
                }
            }
            Tool {
                objectName: "insertButton"
                showName: window.width >= 840
                checked: ink.tool >= InkCanvas.Line && ink.tool <= InkCanvas.Text
                text: (checked ? ["Line", "Arrow", "Rectangle", "Ellipse", "Text"][ink.tool - InkCanvas.Line] : "Insert") + " ▾"
                hint: "Add text, pictures or shapes"
                path: "M12 4 V20 M4 12 H20"
                onClicked: insertMenu.open()
                Menu {
                    id: insertMenu
                    y: parent.height + 5
                    width: 220
                    MenuItem { text: "Text   (T)"; onTriggered: ink.tool = InkCanvas.Text }
                    MenuItem { text: "Picture…"; onTriggered: pictureFile.open() }
                    MenuItem { text: "Paste picture"; onTriggered: window.placePicture("") }
                    MenuSeparator {}
                    MenuItem { text: "Line   (L)"; onTriggered: ink.tool = InkCanvas.Line }
                    MenuItem { text: "Arrow"; onTriggered: ink.tool = InkCanvas.Arrow }
                    MenuItem { text: "Rectangle   (R)"; onTriggered: ink.tool = InkCanvas.Rectangle }
                    MenuItem { text: "Ellipse   (O)"; onTriggered: ink.tool = InkCanvas.Ellipse }
                }
            }
            Rectangle {
                Layout.leftMargin: 9
                Layout.rightMargin: 12
                implicitWidth: 1
                implicitHeight: 26
                color: "#d4dde0"
            }
            RowLayout {
                visible: ink.tool === InkCanvas.Select
                RadioButton {
                    text: "Box"
                    visible: !ink.hasSelection
                    checked: !ink.lassoMode
                    onClicked: ink.lassoMode = false
                }
                RadioButton {
                    objectName: "lassoMode"
                    text: "Lasso"
                    visible: !ink.hasSelection
                    checked: ink.lassoMode
                    onClicked: ink.lassoMode = true
                }
                FileAction {
                    objectName: "shrinkSelection"
                    text: "−"
                    visible: ink.hasSelection
                    Accessible.name: "Shrink selection"
                    onClicked: window.resizeSelection(0.8)
                }
                FileAction {
                    objectName: "enlargeSelection"
                    text: "+"
                    visible: ink.hasSelection
                    Accessible.name: "Enlarge selection"
                    onClicked: window.resizeSelection(1.25)
                }
                FileAction {
                    text: "Delete"
                    visible: ink.hasSelection
                    palette.buttonText: "#a33d32"
                    onClicked: ink.deleteSelection()
                }
                Label {
                    visible: ink.hasSelection && window.width >= 1000
                    color: "#526677"
                    text: "Drag to move · Esc to clear"
                }
            }
            RowLayout {
                visible: ink.tool === InkCanvas.Eraser
                RadioButton {
                    objectName: "wholeEraser"
                    text: "Whole stroke"
                    checked: !ink.segmentEraser
                    onClicked: ink.segmentEraser = false
                }
                RadioButton {
                    objectName: "segmentEraser"
                    text: "Segment"
                    checked: ink.segmentEraser
                    onClicked: ink.segmentEraser = true
                    Accessible.description: "Erase part of handwriting or highlighting"
                    ToolTip.text: Accessible.description
                    ToolTip.visible: hovered
                }
            }
            Label {
                visible: ink.tool === InkCanvas.Laser
                color: "#a33d32"
                text: window.width >= 950 ? "Laser · Fades without saving · Esc to exit" : "Laser · Esc to exit"
            }
            RowLayout {
                visible: ink.tool !== InkCanvas.Select && ink.tool !== InkCanvas.Eraser && ink.tool !== InkCanvas.Laser
                spacing: 8
                ToolButton {
                    id: colorButton
                    objectName: "colorButton"
                    Accessible.name: "Ink color " + ink.inkColor
                    ToolTip.visible: hovered
                    ToolTip.text: "Choose ink color"
                    ToolTip.delay: 600
                    padding: 8
                    onClicked: colorPicker.open()
                    contentItem: Row {
                        spacing: 6
                        Rectangle {
                            width: 24; height: 24; radius: 12
                            color: ink.inkColor
                            border.color: "#45172f49"
                        }
                        Label { text: "▾"; color: window.navy; anchors.verticalCenter: parent.verticalCenter }
                    }
                    background: Rectangle {
                        radius: 7
                        color: colorButton.hovered || colorPicker.visible ? "#edf3f4" : "transparent"
                        border.color: colorButton.visualFocus ? window.navy : "transparent"
                    }
                    Popup {
                        id: colorPicker
                        y: parent.height + 6
                        x: -width / 2 + parent.width / 2
                        modal: true
                        focus: true
                        padding: 12
                        background: Rectangle { color: "white"; radius: 10; border.color: "#cedadc" }
                        contentItem: Column {
                            spacing: 8
                            Grid {
                                columns: 6
                                Repeater {
                                    model: ["#172f49", "#000000", "#004de6", "#008055", "#6600cc", "#cc243d",
                                            "#ffffff", "#ffe600", "#ff8b21", "#32ff5c", "#2ef0ff", "#ff80ff"]
                                    ToolButton {
                                        id: swatch
                                        required property string modelData
                                        width: 38; height: 38
                                        Accessible.name: "Ink " + modelData
                                        onClicked: { ink.inkColor = modelData; colorPicker.close() }
                                        background: Rectangle {
                                            radius: 19
                                            border.width: swatch.visualFocus || Qt.colorEqual(ink.inkColor, swatch.modelData) ? 2 : 0
                                            border.color: window.teal
                                            color: swatch.hovered ? "#dbe6e8" : "transparent"
                                            Rectangle {
                                                anchors.fill: parent
                                                anchors.margins: 6
                                                radius: 13
                                                color: swatch.modelData
                                                border.color: "#30172f49"
                                            }
                                        }
                                    }
                                }
                            }
                            Button {
                                width: parent.width
                                text: "Custom color…"
                                onClicked: {
                                    colorPicker.close()
                                    customColor.selectedColor = ink.inkColor
                                    customColor.open()
                                }
                            }
                        }
                    }
                }
                Label {
                    visible: ink.tool === InkCanvas.Text || window.width >= 1220
                    text: ink.tool === InkCanvas.Text ? "Tap to add or edit" : "Width"
                    color: window.navy
                }
                Slider {
                    id: penSize
                    visible: ink.tool !== InkCanvas.Text
                    Layout.preferredWidth: window.width < 900 ? 104 : 146
                    Layout.preferredHeight: 42
                    from: ink.tool === InkCanvas.Highlighter ? 1 : 0.2
                    to: ink.tool === InkCanvas.Highlighter ? 12 : 2
                    stepSize: ink.tool === InkCanvas.Highlighter ? 0.5 : 0.1
                    snapMode: Slider.SnapAlways
                    value: ink.widthMm
                    onMoved: ink.widthMm = value
                    Accessible.name: "Pen width in millimetres"
                    ToolTip.text: "Pen width in millimetres"
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    palette.midlight: "#d8e3e6"
                    palette.dark: window.teal
                    handle: Rectangle {
                        x: penSize.leftPadding + penSize.visualPosition * (penSize.availableWidth - width)
                        anchors.verticalCenter: parent.verticalCenter
                        implicitWidth: 18
                        implicitHeight: 18
                        radius: 9
                        color: penSize.pressed ? "#d3f4ef" : "white"
                        border.color: penSize.visualFocus ? window.navy : window.teal
                        border.width: penSize.visualFocus ? 5 : 3
                    }
                }
                Label {
                    visible: penSize.visible
                    Layout.preferredWidth: 58
                    text: penSize.value.toFixed(1) + " mm"
                    font.weight: Font.DemiBold
                    color: window.navy
                }
            }
            Item { Layout.fillWidth: true }
            Tool {
                text: "Undo"
                hint: window.mac ? "Undo (⌘Z)" : "Undo (Ctrl+Z)"
                enabled: ink.canUndo
                path: "M8.5 5.5 L3 11 L8.5 16.5 M3 11 H13 Q21 11 21 19"
                onClicked: ink.undo()
            }
            Tool {
                text: "Redo"
                hint: window.mac ? "Redo (⇧⌘Z)" : "Redo (Ctrl+Y)"
                enabled: ink.canRedo
                path: "M15.5 5.5 L21 11 L15.5 16.5 M21 11 H11 Q3 11 3 19"
                onClicked: ink.redo()
            }
            Tool {
                objectName: "replayButton"
                text: "Replay"
                hint: "Replay this page"
                path: "M7 4 L20 12 L7 20 Z"
                enabled: replay.available || replay.hasRecording
                onClicked: {
                    if (replay.hasRecording && (replay.available || !replay.hasOriginal)) replayMenu.open()
                    else playback.start(replay.hasOriginal)
                }
                Menu {
                    id: replayMenu
                    y: parent.height + 5
                    x: parent.width - width
                    width: 220
                    MenuItem { text: "Replay this session"; enabled: replay.available; onTriggered: playback.start(false) }
                    MenuItem {
                        text: replay.hasOriginal ? "Play saved recording" : "Remove unreadable replay…"
                        onTriggered: replay.hasOriginal ? playback.start(true) : confirmReplay.ask(true)
                    }
                }
            }
        }
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: "#d4dde0"
        }
    }

    readonly property bool hasLibrary: ink.folder.length > 0
    Timer { id: copyNotice; interval: 2500 }
    property bool discard: false
    property bool closeAfterSave: false

    function check(ok) {
        if (!ok) { failure.reason = ink.error; failure.open() }
    }
    function resizeSelection(factor) {
        const issue = ink.resizeSelection(factor)
        if (issue) { failure.reason = issue; failure.open() }
    }
    function placePicture(file) {
        const center = ink.mapFromItem(view, view.width / 2, Math.min(view.height, ink.height * ink.scale) / 2)
        const issue = ink.insertPicture(file, center)
        if (issue) { failure.reason = issue; failure.open() }
    }
    function saveSheet() {
        if (hasLibrary) {
            check(ink.save())
        } else {
            noteName.text = "Untitled"
            nameNote.open()
        }
    }
    onClosing: event => {
        if (discard) return
        if (textBox.visible || ink.busy) { event.accepted = false; return }
        if (hasLibrary ? !ink.save() : ink.modified) {
            event.accepted = false
            confirmClose.open()
        }
    }
    Shortcut { sequences: [StandardKey.Save]; enabled: ink.enabled; onActivated: window.saveSheet() }
    Shortcut { sequences: [StandardKey.Open]; enabled: ink.enabled; onActivated: openFolder.open() }
    Shortcut {
        sequences: [StandardKey.New]
        enabled: ink.enabled
        onActivated: { noteName.clear(); nameNote.open() }
    }
    Shortcut { sequences: ["Ctrl+=", "Ctrl++"]; enabled: ink.enabled; onActivated: view.zoomBy(1.25) }
    Shortcut { sequence: "Ctrl+-"; enabled: ink.enabled; onActivated: view.zoomBy(0.8) }
    Shortcut { sequence: "Ctrl+0"; enabled: ink.enabled; onActivated: view.zoomBy(0) }

    Flickable {
        id: view
        objectName: "pageView"
        anchors.fill: parent
        anchors.margins: window.gutter
        anchors.bottomMargin: 12
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        property real zoom: 0
        function zoomBy(factor, at = Qt.point(width / 2, height / 2)) {
            cancelFlick()
            const paperPoint = ink.mapFromItem(view, at)
            zoom = factor ? Math.max(0.25, Math.min(4, ink.scale * factor)) : 0
            if (ink.guide !== InkCanvas.NoGuide && Math.min(ink.width, ink.height) * ink.scale < 200)
                ink.setGuide(InkCanvas.NoGuide, Qt.point(0, 0))
            const mapped = ink.mapToItem(view, paperPoint)
            contentX = Math.max(0, Math.min(contentWidth - width, contentX + mapped.x - at.x))
            contentY = Math.max(0, Math.min(contentHeight - height, contentY + mapped.y - at.y))
        }
        contentWidth: Math.max(width, ink.width * ink.scale + 24)
        contentHeight: ink.height * ink.scale
        ScrollBar.vertical: ScrollBar { }
        ScrollBar.horizontal: ScrollBar { }
        WheelHandler {
            target: null
            enabled: ink.enabled
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            acceptedModifiers: Qt.ControlModifier
            onWheel: event => {
                const delta = event.angleDelta.y || event.pixelDelta.y
                view.zoomBy(Math.pow(1.25, delta / 120), view.contentItem.mapToItem(view, event.x, event.y))
                event.accepted = true
            }
        }
        WritingSheet {
            id: ink
            objectName: "ink"
            // Keep live and cached ink on the same screen pixels as the page scrolls.
            readonly property real leftOffset: view.x - view.contentX
            readonly property real topOffset: window.header.height + view.y - view.contentY
            x: Math.round((leftOffset + (view.contentWidth - width * scale) / 2) * pixelDensity.width)
               / pixelDensity.width - leftOffset
            y: Math.round(topOffset * pixelDensity.height) / pixelDensity.height - topOffset
            scale: view.zoom || Math.min(1, (view.width - 24) / implicitWidth)
            transformOrigin: Item.TopLeft
            enabled: !Overlay.overlay.visible && !busy
            onOutputFinished: (error, copied) => {
                window.check(!error)
                if (copied) copyNotice.restart()
            }
            property int lastPen: InkCanvas.Calligraphy
            onToolChanged: if (tool === InkCanvas.Pen || tool === InkCanvas.Calligraphy || tool === InkCanvas.Highlighter) lastPen = tool
            onTextRequested: (id, point, style) => textBox.edit(id, point, style)
            onPageLoaded: { view.contentY = 0; view.contentX = 0 }
            Accessible.role: Accessible.Canvas
            Accessible.name: "Writing sheet"
            Shape {
                anchors.fill: parent
                visible: ink.lassoPoints.length > 1
                ShapePath {
                    strokeColor: window.teal
                    strokeWidth: 1.5 / ink.scale
                    fillColor: "#16086f70"
                    fillRule: ShapePath.OddEvenFill
                    startX: loop.start.x
                    startY: loop.start.y
                    PathPolyline { id: loop; objectName: "lassoPath"; path: ink.lassoPoints }
                    PathLine { x: loop.start.x; y: loop.start.y }
                }
            }
            Rectangle {
                x: ink.selectionRect.x
                y: ink.selectionRect.y
                width: ink.selectionRect.width
                height: ink.selectionRect.height
                visible: width > 0 && height > 0
                color: "#16086f70"
                border.color: window.teal
                border.width: Math.max(1, 1 / ink.scale)
            }
        }
    }

    component FileAction: ToolButton {
        id: action
        horizontalPadding: window.width < 840 ? 6 : 10
        background: Rectangle {
            implicitWidth: 36
            implicitHeight: 36
            radius: 7
            color: action.highlighted ? window.teal : action.down ? "#dbe6e8"
                   : action.hovered ? "#edf3f4" : "transparent"
            border.width: action.visualFocus ? 2 : 0
            border.color: window.navy
        }
    }
    footer: Rectangle {
        height: 56
        color: "white"
        Rectangle { width: parent.width; height: 1; color: "#d4dde0" }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: window.gutter
            anchors.rightMargin: window.gutter
            spacing: window.width < 840 ? 3 : 8
            FileAction {
                id: libraryButton
                objectName: "libraryButton"
                text: "Library  ▴"
                font.weight: Font.DemiBold
                onClicked: libraryMenu.open()
                ToolTip.text: ink.folder
                ToolTip.visible: hovered && window.hasLibrary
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
                    MenuItem { objectName: "paperAction"; text: "Page paper…"; onTriggered: paperDialog.choose() }
                    MenuItem { text: "New folder…"; enabled: window.hasLibrary; onTriggered: organize.showAction("New folder") }
                    MenuItem { text: "Rename note…"; enabled: window.hasLibrary; onTriggered: organize.showAction("Rename note") }
                    MenuItem { text: "Move note…"; enabled: window.hasLibrary; onTriggered: organize.showAction("Move note") }
                    MenuSeparator { }
                    MenuItem { text: "Import .wcanvas…"; enabled: window.hasLibrary; onTriggered: importFile.open() }
                    Menu {
                        title: "Export"
                        width: 248
                        MenuItem { text: "Page as PNG…"; onTriggered: shareFile.choose("png") }
                        MenuItem { text: "Page as JPEG…"; onTriggered: shareFile.choose("jpg") }
                        MenuItem { text: "Copy page as picture"; onTriggered: window.check(ink.copyPage()) }
                        MenuItem { text: "Note as PDF…"; enabled: window.hasLibrary; onTriggered: shareFile.choose("pdf") }
                        MenuItem { text: "Editable .wcanvas…"; enabled: window.hasLibrary; onTriggered: exportFile.open() }
                    }
                }
            }
            ComboBox {
                id: notes
                objectName: "notes"
                visible: window.hasLibrary
                Layout.fillWidth: true
                Layout.minimumWidth: 110
                Layout.maximumWidth: 380
                model: ink.titles
                currentIndex: ink.noteIndex
                Accessible.name: "Current note"
                background: Rectangle {
                    implicitWidth: 156
                    implicitHeight: 36
                    radius: 7
                    color: "#f6f9fa"
                    border.color: notes.visualFocus ? window.teal : "#d4dde0"
                }
                onActivated: index => {
                    window.check(ink.select(index))
                    currentIndex = Qt.binding(() => ink.noteIndex)
                }
            }
            FileAction {
                visible: window.hasLibrary
                text: "+ Note"
                onClicked: { noteName.clear(); nameNote.open() }
            }
            Label {
                Layout.fillWidth: true
                Layout.minimumWidth: 50
                elide: Text.ElideRight
                color: ink.error ? "#a33d32" : "#526677"
                font.pixelSize: 13
                textFormat: Text.PlainText
                text: ink.error || (copyNotice.running ? "Page copied to clipboard"
                      : !window.hasLibrary ? "Temporary sheet · Save to keep your writing"
                      : (ink.flattened ? "Original locked · " : "")
                      + (ink.saving ? "Saving…" : ink.modified ? "Unsaved" : "Saved"))
            }
            RowLayout {
                spacing: 0
                FileAction {
                    objectName: "zoomOut"
                    text: "−"
                    font.pixelSize: 20
                    enabled: ink.scale > 0.25
                    Accessible.name: "Zoom out"
                    onClicked: view.zoomBy(0.8)
                }
                FileAction {
                    objectName: "resetZoom"
                    text: Math.round(ink.scale * 100) + "%"
                    Accessible.name: "Reset zoom"
                    ToolTip.visible: hovered
                    ToolTip.text: "Reset zoom"
                    onClicked: view.zoomBy(0)
                }
                FileAction {
                    objectName: "zoomIn"
                    text: "+"
                    font.pixelSize: 20
                    enabled: ink.scale < 4
                    Accessible.name: "Zoom in"
                    onClicked: view.zoomBy(1.25)
                }
            }
            RowLayout {
                visible: window.hasLibrary
                spacing: 2
                FileAction {
                    text: "‹"
                    font.pixelSize: 22
                    enabled: ink.pageIndex > 0
                    Accessible.name: "Previous page"
                    onClicked: window.check(ink.select(ink.noteIndex, ink.pageIndex - 1))
                }
                FileAction {
                    objectName: "pageActions"
                    text: (ink.pageIndex + 1) + " / " + ink.pageCount + " ▴"
                    Accessible.name: "Manage page " + (ink.pageIndex + 1) + " of " + ink.pageCount
                    onClicked: pageMenu.open()
                    Menu {
                        id: pageMenu
                        width: 210
                        y: -height
                        x: parent.width - width
                        MenuItem { text: "Page paper…"; onTriggered: paperDialog.choose() }
                        MenuItem { text: "Duplicate page"; onTriggered: window.check(ink.duplicatePage()) }
                        MenuItem {
                            text: "Move page earlier"
                            enabled: ink.pageIndex > 0
                            onTriggered: window.check(ink.movePage(ink.pageIndex - 1))
                        }
                        MenuItem {
                            text: "Move page later"
                            enabled: ink.pageIndex + 1 < ink.pageCount
                            onTriggered: window.check(ink.movePage(ink.pageIndex + 1))
                        }
                        MenuSeparator {}
                        MenuItem { text: "Remove page…"; enabled: ink.pageCount > 1; onTriggered: removePage.open() }
                    }
                }
                FileAction {
                    text: "›"
                    font.pixelSize: 22
                    enabled: ink.pageIndex + 1 < ink.pageCount
                    Accessible.name: "Next page"
                    onClicked: window.check(ink.select(ink.noteIndex, ink.pageIndex + 1))
                }
                FileAction { text: "+ Page"; onClicked: window.check(ink.addPage()) }
            }
            FileAction {
                objectName: "saveButton"
                text: window.hasLibrary ? "Save" : "Save sheet…"
                highlighted: true
                palette.buttonText: "white"
                palette.highlight: "white"
                horizontalPadding: window.width < 840 ? 10 : 20
                onClicked: window.saveSheet()
            }
        }
    }

    Files.ColorDialog {
        id: paperColor
        title: "Choose paper color"
        onAccepted: paperDialog.backgroundColor = selectedColor
    }
    Files.FileDialog {
        id: paperImage
        title: "Choose a paper background"
        nameFilters: pictureFile.nameFilters
        onAccepted: paperDialog.photo = selectedFile
    }
    Dialog {
        id: paperDialog
        objectName: "paperDialog"
        modal: true
        anchors.centerIn: parent
        title: "Page paper"
        width: 410
        property color backgroundColor: "white"
        property url photo
        function choose() {
            const paper = ink.paperSettings()
            sheetSize.currentIndex = Math.max(0, sheetSize.model.indexOf((paper.size || "letter").toUpperCase()))
            orientation.currentIndex = paper.orientation === "landscape" ? 1 : 0
            pattern.currentIndex = Math.max(0, pattern.keys.indexOf(paper.template || "ruled"))
            paperMargins.checked = paper.borderLines !== false
            backgroundColor = paper.bg || "white"
            photo = ""
            paperIssue.text = ""
            open()
        }
        contentItem: ColumnLayout {
            RowLayout {
                ComboBox {
                    id: sheetSize
                    objectName: "sheetSize"
                    Accessible.name: "Page size"
                    model: ["LETTER", "LEGAL", "TABLOID", "A0", "A1", "A2", "A3", "A4", "A5", "A6", "A7", "A8"]
                    Layout.fillWidth: true
                }
                ComboBox {
                    id: orientation
                    objectName: "orientation"
                    Accessible.name: "Orientation"
                    model: ["Portrait", "Landscape"]
                    Layout.fillWidth: true
                }
            }
            ComboBox {
                id: pattern
                objectName: "paperPattern"
                Accessible.name: "Paper pattern"
                readonly property var keys: ["blank", "ruled", "ruled10", "ruled15", "ruled20", "ruled30", "ruled40",
                    "dotted10", "dotted20", "graph", "isometric", "math", "math10", "math15", "math20", "math30", "math40", "music", "todo", "custom"]
                model: ["Blank", "Ruled", "Ruled 10", "Ruled 15", "Ruled 20", "Ruled 30", "Ruled 40",
                    "Dots 10", "Dots 20", "Graph", "Isometric", "Math", "Math 10", "Math 15", "Math 20", "Math 30", "Math 40", "Music", "To-do", "Custom picture"]
                Layout.fillWidth: true
            }
            Button {
                visible: pattern.keys[pattern.currentIndex] === "custom"
                Layout.fillWidth: true
                text: paperDialog.photo.toString() ? "Change picture…" : "Choose picture to fill page…"
                onClicked: paperImage.open()
            }
            RowLayout {
                Button {
                    text: "Paper color"
                    onClicked: { paperColor.selectedColor = paperDialog.backgroundColor; paperColor.open() }
                }
                Rectangle { implicitWidth: 26; implicitHeight: 26; radius: 4; border.color: "#cedadc"; color: paperDialog.backgroundColor }
                Item { Layout.fillWidth: true }
                CheckBox { id: paperMargins; text: "Margin lines" }
            }
            Label {
                id: paperIssue
                Layout.fillWidth: true
                visible: text.length > 0
                wrapMode: Text.Wrap
                color: "#a33d32"
            }
            RowLayout {
                Item { Layout.fillWidth: true }
                Button { text: "Cancel"; onClicked: paperDialog.reject() }
                Button {
                    objectName: "applyPaper"
                    text: "Apply"
                    highlighted: true
                    onClicked: {
                        paperIssue.text = ink.setPaper({size: sheetSize.currentText.toLowerCase(),
                            orientation: orientation.currentText.toLowerCase(), template: pattern.keys[pattern.currentIndex],
                            bg: "#FF" + paperDialog.backgroundColor.toString().slice(-6), borderLines: paperMargins.checked}, paperDialog.photo)
                        if (!paperIssue.text) {
                            view.zoom = 0
                            view.contentX = view.contentY = 0
                            paperDialog.accept()
                        }
                    }
                }
            }
        }
    }

    Files.ColorDialog {
        id: customColor
        title: "Choose ink color"
        onAccepted: ink.inkColor = selectedColor
    }
    Files.FileDialog {
        id: pictureFile
        title: "Insert picture"
        nameFilters: ["Pictures (*.png *.jpg *.jpeg *.PNG *.JPG *.JPEG)"]
        onAccepted: window.placePicture(selectedFile)
    }
    Dialog {
        id: textBox
        objectName: "textBox"
        property int itemId
        property point at
        modal: true
        anchors.centerIn: parent
        width: 470
        title: itemId ? "Edit text" : "Add text"
        function edit(id, point, style) {
            itemId = id
            at = point
            words.text = style.txt || ""
            fontSize.value = style.size || 55
            bold.checked = !!style.bold
            italic.checked = !!style.italic
            underline.checked = !!style.underline
            textIssue.text = ""
            open()
        }
        function applyText() {
            textIssue.text = ink.putText(itemId, at, {txt: words.text, size: fontSize.value,
                bold: bold.checked, italic: italic.checked, underline: underline.checked})
            if (!textIssue.text) accept()
        }
        onOpened: words.forceActiveFocus()
        contentItem: ColumnLayout {
            RowLayout {
                Label { text: "Size" }
                SpinBox {
                    id: fontSize
                    from: 1; to: 1024; editable: true
                    Accessible.name: "Text size in document pixels"
                }
                Item { Layout.fillWidth: true }
                ToolButton { id: bold; text: "B"; font.bold: true; checkable: true; Accessible.name: "Bold" }
                ToolButton { id: italic; text: "I"; font.italic: true; checkable: true; Accessible.name: "Italic" }
                ToolButton { id: underline; text: "U"; font.underline: true; checkable: true; Accessible.name: "Underline" }
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: 132
                TextArea {
                    id: words
                    objectName: "textInput"
                    textFormat: TextEdit.PlainText
                    placeholderText: "Enter text"
                    Accessible.name: "Text on page"
                    font.bold: bold.checked
                    font.italic: italic.checked
                    font.underline: underline.checked
                    font.pixelSize: 18
                    wrapMode: TextEdit.Wrap
                }
            }
            Label {
                id: textIssue
                Layout.fillWidth: true
                visible: text.length > 0
                color: "#a33d32"
                wrapMode: Text.Wrap
            }
            RowLayout {
                Item { Layout.fillWidth: true }
                Button { text: "Cancel"; onClicked: textBox.reject() }
                Button {
                    objectName: "applyText"
                    text: textBox.itemId ? "Apply" : "Add"
                    highlighted: true
                    enabled: !!words.text.trim()
                    onClicked: textBox.applyText()
                }
            }
        }
    }
    Dialog {
        id: removePage
        modal: true
        width: 410
        anchors.centerIn: parent
        title: "Remove page " + (ink.pageIndex + 1) + "?"
        standardButtons: Dialog.Yes | Dialog.No
        contentItem: Label { text: "The page will leave this note. This cannot be undone." }
        onAccepted: window.check(ink.removePage())
    }
    Dialog {
        id: playback
        objectName: "playback"
        anchors.centerIn: parent
        width: Math.min(window.width - 64, 860)
        height: Math.min(view.height - 24, 900)
        modal: true
        title: original ? "Saved recording" : "Replay this session"
        property bool original: false
        function start(saved) {
            original = saved
            open()
            if (saved) replay.playOriginal()
            else replay.play()
        }
        onClosed: replay.stop()
        footer: DialogButtonBox {
            standardButtons: Dialog.Close
            Button {
                objectName: "storeReplay"
                DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
                enabled: window.hasLibrary
                text: !window.hasLibrary ? "Save sheet first to keep a replay"
                      : playback.original ? "Remove saved replay…"
                      : replay.hasRecording ? "Replace saved replay…" : "Save replay to page…"
                onClicked: { playback.close(); confirmReplay.ask(playback.original) }
            }
        }
        contentItem: Replay { id: replay; objectName: "replay"; source: ink }
    }
    Dialog {
        id: confirmReplay
        objectName: "confirmReplay"
        property bool remove: false
        function ask(deleting) { remove = deleting; open() }
        modal: true
        width: 440
        anchors.centerIn: parent
        title: remove ? "Remove the saved replay?" : replay.hasRecording ? "Replace the saved replay?" : "Save replay to this page?"
        standardButtons: Dialog.Yes | Dialog.No
        contentItem: Label {
            wrapMode: Text.Wrap
            text: confirmReplay.remove
                ? "This deletes the recording from this page only. Copies and previous exports will keep it. This cannot be undone."
                : "The last 400 edits in this session may show deleted writing, text and pictures. The recording stays in this page and its .wcanvas exports until you remove or replace it."
                  + (replay.hasRecording ? " Replacing it cannot be undone." : "")
        }
        onAccepted: window.check(ink.storeReplay(replay, remove))
    }
    Popup {
        anchors.centerIn: parent
        modal: true
        visible: ink.busy
        closePolicy: Popup.NoAutoClose
        contentItem: RowLayout {
            BusyIndicator { running: ink.busy }
            Label { text: "Preparing output…" }
        }
    }
    Dialog {
        id: organize
        objectName: "organize"
        anchors.centerIn: parent
        width: 380
        modal: true
        standardButtons: Dialog.Ok | Dialog.Cancel
        function showAction(action) {
            title = action
            folderList.currentIndex = ink.folderIndex
            itemName.text = action === "Rename note" ? ink.noteTitle : ""
            open()
        }
        onAboutToShow: standardButton(Dialog.Ok).enabled = Qt.binding(() =>
            title === "Move note" ? folderList.currentIndex !== ink.folderIndex : !!itemName.text.trim())
        onOpened: {
            if (itemName.visible) { itemName.forceActiveFocus(); itemName.selectAll() }
            else folderList.forceActiveFocus()
        }
        contentItem: ColumnLayout {
            TextField {
                id: itemName
                Layout.fillWidth: true
                visible: organize.title !== "Move note"
                placeholderText: organize.title === "New folder" ? "Folder name" : "Note title"
                maximumLength: 120
                onAccepted: if (text.trim()) organize.accept()
            }
            Label {
                visible: folderList.visible
                text: organize.title === "New folder" ? "Inside" : "Destination"
            }
            ComboBox {
                id: folderList
                Layout.fillWidth: true
                visible: organize.title !== "Rename note"
                model: ink.folders
                Accessible.name: "Destination folder"
            }
        }
        onAccepted: {
            if (title === "New folder") window.check(ink.addFolder(itemName.text, folderList.currentIndex))
            else if (title === "Move note") window.check(ink.moveNote(folderList.currentIndex))
            else window.check(ink.renameNote(itemName.text))
        }
    }
    Files.FolderDialog {
        id: openFolder
        title: "Open a folder containing native.json"
        onAccepted: window.check(ink.openLibrary(selectedFolder))
    }
    Files.FolderDialog {
        id: newFolder
        title: "Choose where to create the Folio library"
        onRejected: window.closeAfterSave = false
        onAccepted: {
            const ok = ink.createLibrary(selectedFolder, noteName.text)
            window.check(ok)
            if (ok && window.closeAfterSave) window.close()
            window.closeAfterSave = false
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
        onAccepted: window.check(ink.importLibrary(sourceFolder.selectedFolder, selectedFolder))
    }
    Files.FileDialog {
        id: importFile
        title: "Import note"
        nameFilters: ["Folio notes (*.wcanvas)"]
        onAccepted: window.check(ink.importNote(selectedFile))
    }
    Files.FileDialog {
        id: exportFile
        title: "Export editable note with saved replays"
        fileMode: Files.FileDialog.SaveFile
        defaultSuffix: "wcanvas"
        nameFilters: ["Folio notes (*.wcanvas)"]
        onAccepted: window.check(ink.exportNote(selectedFile))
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
        onAccepted: window.check(ink.exportFile(selectedFile, format))
    }
    Dialog {
        id: nameNote
        width: 360
        anchors.centerIn: parent
        title: window.hasLibrary ? "New note" : "Save sheet in a new library"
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
            if (window.hasLibrary) window.check(ink.addNote(noteName.text))
            else newFolder.open()
        }
        onRejected: window.closeAfterSave = false
    }
    Dialog {
        id: failure
        property string reason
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
            text: window.hasLibrary ? ink.error : "This sheet has not been saved."
        }
        onDiscarded: { window.discard = true; window.close() }
        onAccepted: {
            if (window.hasLibrary) window.close()
            else { window.closeAfterSave = true; window.saveSheet() }
        }
    }
}
