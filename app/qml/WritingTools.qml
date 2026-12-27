pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Shapes

GridLayout {
    id: tools
    required property WritingSheet ink
    required property FolioAppearance appearance
    required property real viewport
    required property bool minimal
    required property bool sidebarOpen
    required property bool shortcutsEnabled
    readonly property bool canUseKeys: ink.enabled && shortcutsEnabled
    readonly property bool small: viewport < 820 || minimal
    readonly property bool overflow: small && (minimal || viewport < 725 || show("Editing") || show("Extras"))
    readonly property int target: appearance.dense ? 32 : 36
    function show(group: string): bool { return !appearance.options.hiddenGroups.includes(group) }
    function order(group: string): int { return appearance.options.toolbarOrder.indexOf(group) }
    signal settingsRequested()
    signal saveRequested()
    signal exportRequested()
    signal libraryRequested()
    required property Replay replay
    readonly property bool compact: viewport < 1140 || appearance.dense || appearance.scale < 1
    readonly property bool mac: Qt.platform.os === "osx"
    property int lastPen: InkCanvas.Calligraphy

    signal guideRequested(int kind)
    signal pictureRequested()
    signal pasteRequested()
    signal playRequested(bool saved)
    signal removeReplayRequested()
    signal failed(string reason)

    Connections {
        target: tools.ink
        function onToolChanged() {
            const tool = tools.ink.tool
            if (tool === InkCanvas.Pen || tool === InkCanvas.Calligraphy || tool === InkCanvas.Highlighter)
                tools.lastPen = tool
        }
    }

    function resizeSelection(factor) {
        const issue = tools.ink.resizeSelection(factor)
        if (issue) failed(issue)
    }

    Shortcut {
        sequences: [StandardKey.Undo]
        enabled: tools.canUseKeys && tools.ink.canUndo
        onActivated: tools.ink.undo()
    }
    Shortcut {
        sequences: tools.mac ? ["Ctrl+Shift+Z"] : ["Ctrl+Y", "Ctrl+Shift+Z"]
        enabled: tools.canUseKeys && tools.ink.canRedo
        onActivated: tools.ink.redo()
    }
    Shortcut {
        sequence: "E"
        autoRepeat: false
        enabled: tools.canUseKeys && !penSize.pressed
        onActivated: tools.ink.tool = tools.ink.tool === InkCanvas.Eraser ? tools.lastPen : InkCanvas.Eraser
    }
    Shortcut { sequence: "H"; enabled: tools.canUseKeys; onActivated: tools.ink.tool = InkCanvas.Highlighter }
    Shortcut {
        sequence: "P"
        autoRepeat: false
        enabled: tools.canUseKeys
        onActivated: tools.ink.tool = tools.ink.tool === InkCanvas.Laser ? tools.lastPen : InkCanvas.Laser
    }
    Shortcut { sequence: "S"; enabled: tools.canUseKeys; onActivated: tools.ink.tool = InkCanvas.Select }
    Shortcut { sequence: "T"; enabled: tools.canUseKeys; onActivated: tools.ink.tool = InkCanvas.Text }
    Shortcut { sequence: "L"; enabled: tools.canUseKeys; onActivated: tools.ink.tool = InkCanvas.Line }
    Shortcut { sequence: "R"; enabled: tools.canUseKeys; onActivated: tools.ink.tool = InkCanvas.Rectangle }
    Shortcut { sequence: "O"; enabled: tools.canUseKeys; onActivated: tools.ink.tool = InkCanvas.Ellipse }
    Shortcut { sequences: [StandardKey.Paste]; enabled: tools.canUseKeys; onActivated: tools.pasteRequested() }
    Shortcut {
        sequences: ["Delete", "Backspace"]
        enabled: tools.canUseKeys && tools.ink.hasSelection
        onActivated: tools.ink.deleteSelection()
    }
    Shortcut {
        sequence: "Escape"
        enabled: tools.canUseKeys && !tools.sidebarOpen && (tools.ink.tool >= InkCanvas.Select || tools.ink.guide !== InkCanvas.NoGuide)
        onActivated: {
            if (tools.ink.guide !== InkCanvas.NoGuide) tools.ink.setGuide(InkCanvas.NoGuide, Qt.point(0, 0))
            else if (tools.ink.hasSelection) tools.ink.clearSelection()
            else tools.ink.tool = tools.lastPen
        }
    }

    component Tool: ActionButton {
        id: button
        property int toolIndex: -1
        checkable: toolIndex >= 0
        autoExclusive: checkable
        checked: tools.ink.tool === toolIndex
        onClicked: if (checkable) tools.ink.tool = toolIndex
        iconSize: tools.appearance.iconSize
        horizontalPadding: tools.compact ? 4 : 9
        Layout.minimumWidth: tools.target
        Layout.preferredHeight: Math.max(tools.target, tools.appearance.dense ? 36 : 40)
        background: Rectangle {
            implicitWidth: tools.compact ? tools.target : Math.max(42, tools.target)
            radius: 5
            color: button.down ? button.palette.midlight : button.hovered ? button.palette.button : "transparent"
            border.width: button.visualFocus ? 2 : 0
            border.color: button.palette.windowText
            Rectangle {
                height: 3
                radius: 1.5
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                color: button.palette.highlight
                width: button.checked ? 20 : 0
                Behavior on width {
                    enabled: !tools.appearance.options.reduceMotion
                    NumberAnimation { duration: 95; easing.type: Easing.OutExpo }
                }
            }
        }
    }

    component Divider: Rectangle {
        Layout.leftMargin: tools.compact ? 3 : 10
        Layout.rightMargin: tools.compact ? 3 : 10
        implicitWidth: 1
        implicitHeight: 22
        color: tools.palette.mid
    }

    columns: 5
    columnSpacing: 0
    rowSpacing: 0
    Accessible.role: Accessible.ToolBar
    Accessible.name: "Writing tools"

    RowLayout {
        Layout.row: 0
        Layout.column: tools.order("Writing")
        visible: tools.show("Writing")
        spacing: 0
        Layout.fillWidth: true
        Tool {
            objectName: "calligraphy"
            toolIndex: InkCanvas.Calligraphy
            text: "Calligraphy"
            hint: "Thin upstrokes, thick downstrokes. Press harder for a wider line."
            path: "M3 21 L6 10 L14 7 L17 10 L14 18 Z M3 21 L9 15 M9 14 A1 1 0 1 1 10 15 M13 6 L16 3 L21 8 L18 11 Z"
        }
        Tool {
            objectName: "pen"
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
        Divider {}
        RowLayout {
            visible: tools.ink.tool === InkCanvas.Select
            ActionButton {
                text: "Box"
                visible: !tools.ink.hasSelection
                checked: !tools.ink.lassoMode
                onClicked: tools.ink.lassoMode = false
            }
            ActionButton {
                objectName: "lassoMode"
                text: "Lasso"
                visible: !tools.ink.hasSelection
                checked: tools.ink.lassoMode
                onClicked: tools.ink.lassoMode = true
            }
            ActionButton {
                objectName: "shrinkSelection"
                text: "Shrink selection"
                path: "M5 12H19"
                visible: tools.ink.hasSelection
                onClicked: tools.resizeSelection(0.8)
            }
            ActionButton {
                objectName: "enlargeSelection"
                text: "Enlarge selection"
                path: "M5 12H19 M12 5V19"
                visible: tools.ink.hasSelection
                onClicked: tools.resizeSelection(1.25)
            }
            ActionButton {
                text: "Delete"
                visible: tools.ink.hasSelection
                palette.buttonText: tools.palette.brightText
                onClicked: tools.ink.deleteSelection()
            }
            Label {
                visible: tools.ink.hasSelection && tools.viewport >= 1850
                color: tools.palette.dark
                text: "Drag to move · Esc to clear"
            }
        }
        RowLayout {
            visible: tools.ink.tool === InkCanvas.Eraser
            ActionButton {
                objectName: "wholeEraser"
                text: tools.compact ? "Whole" : "Whole stroke"
                hint: "Erase whole strokes"
                checked: !tools.ink.segmentEraser
                onClicked: tools.ink.segmentEraser = false
            }
            ActionButton {
                objectName: "segmentEraser"
                text: "Segment"
                checked: tools.ink.segmentEraser
                onClicked: tools.ink.segmentEraser = true
                hint: "Erase part of handwriting or highlighting"
            }
            Slider {
                objectName: "eraserSize"
                visible: tools.viewport >= 840
                Layout.preferredWidth: tools.compact ? 76 : 108
                Layout.minimumWidth: 60
                from: 1
                to: 30
                stepSize: 0.5
                snapMode: Slider.SnapAlways
                value: tools.ink.widthMm
                onMoved: tools.ink.widthMm = value
                Accessible.name: "Eraser diameter in millimetres"
                ToolTip.text: value.toFixed(1) + " mm"
                ToolTip.visible: pressed || hovered
            }
        }
        Label {
            visible: tools.ink.tool === InkCanvas.Laser
            color: tools.palette.brightText
            text: tools.viewport >= 1450 ? "Laser · Fades without saving · Esc to exit" : "Laser · Esc to exit"
        }
        RowLayout {
            visible: tools.ink.tool !== InkCanvas.Select && tools.ink.tool !== InkCanvas.Eraser && tools.ink.tool !== InkCanvas.Laser
            spacing: tools.compact ? 2 : 8
            InkColorButton {
                ink: tools.ink
                compact: tools.appearance.dense
                expanded: tools.viewport >= 1080
            }
            Label {
                visible: tools.ink.tool === InkCanvas.Text
                text: tools.compact ? "Tap to edit" : "Tap to add or edit"
                color: tools.palette.windowText
            }
            Slider {
                id: penSize
                objectName: "penSize"
                visible: tools.ink.tool !== InkCanvas.Text
                Layout.fillWidth: true
                Layout.minimumWidth: 60
                Layout.preferredWidth: tools.compact ? 80 : 122
                Layout.maximumWidth: Layout.preferredWidth
                Layout.preferredHeight: 42
                from: tools.ink.tool === InkCanvas.Highlighter ? 1 : 0.1
                to: tools.ink.tool === InkCanvas.Highlighter ? 20 : 4
                stepSize: tools.ink.tool === InkCanvas.Highlighter ? 0.5 : 0.1
                snapMode: Slider.SnapAlways
                value: tools.ink.widthMm
                onMoved: tools.ink.widthMm = value
                Accessible.name: "Pen width in millimetres"
                ToolTip.text: "Pen width in millimetres"
                ToolTip.visible: hovered
                ToolTip.delay: 600
                background: Shape {
                    x: penSize.leftPadding
                    anchors.verticalCenter: parent.verticalCenter
                    width: penSize.availableWidth
                    height: 8
                    ShapePath {
                        strokeWidth: -1
                        fillColor: tools.palette.dark
                        startX: 0; startY: 3.5
                        PathLine { x: penSize.availableWidth; y: 0 }
                        PathLine { x: penSize.availableWidth; y: 8 }
                        PathLine { x: 0; y: 4.5 }
                    }
                }
                handle: Rectangle {
                    x: penSize.leftPadding + penSize.visualPosition * (penSize.availableWidth - width)
                    anchors.verticalCenter: parent.verticalCenter
                    implicitWidth: 16
                    implicitHeight: 16
                    radius: 9
                    color: penSize.pressed ? tools.palette.midlight : "white"
                    border.color: penSize.visualFocus ? tools.palette.windowText : tools.palette.highlight
                    border.width: penSize.visualFocus ? 4 : 2
                }
            }
            Label {
                visible: penSize.visible && tools.viewport >= 680
                Layout.preferredWidth: 54
                text: penSize.value.toFixed(1) + " mm"
                font.weight: Font.DemiBold
                font.pixelSize: 13
                color: tools.palette.dark
            }
        }
        Item { Layout.fillWidth: true }
    }
    RowLayout {
        Layout.row: 0
        Layout.column: tools.order("Editing")
        visible: tools.show("Editing")
        spacing: 0
        Tool {
            objectName: "eraser"
            toolIndex: InkCanvas.Eraser
            text: "Eraser"
            hint: "Erase whole strokes or parts of handwriting (E)"
            path: "M8 20 L3.5 15.5 Q2 14 3.5 12.5 L12 4 Q13.5 2.5 15 4 L20 9 Q21.5 10.5 20 12 L12 20 H8 M7 9 L15 17 M12 20 H21"
        }
        Tool {
            objectName: "selectInk"
            visible: !tools.small
            toolIndex: InkCanvas.Select
            text: "Select"
            hint: "Tap a stroke or drag around several strokes (S)"
            path: "M8 3 H4 Q3 3 3 4 V8 M12 3 H15 M20 3 Q21 3 21 4 V8 M3 12 V15 M3 19 V20 Q3 21 4 21 H8 M11 11 L21 15 L17 17 L15 21 Z"
        }
        Tool {
            objectName: "guidesButton"
            visible: !tools.small
            checked: tools.ink.guide !== InkCanvas.NoGuide || tools.ink.tool === InkCanvas.Laser
            text: "Guides"
            hint: "Ruler, protractor and laser pointer"
            path: "M2 15 L15 2 L22 9 L9 22 Z M6 11 L9 14 M9 8 L11 10 M12 5 L15 8"
            down: pressed || guides.visible
            onClicked: guides.open()
            FolioMenu {
                id: guides
                y: parent.height + 5
                width: 232
                function choose(kind: int) {
                    tools.ink.tool = tools.lastPen
                    tools.guideRequested(kind)
                }
                FolioMenu.Entry { objectName: "showRuler"; text: "Ruler"; onTriggered: guides.choose(InkCanvas.Ruler) }
                FolioMenu.Entry { objectName: "showProtractor"; text: "Protractor"; onTriggered: guides.choose(InkCanvas.Protractor) }
                FolioMenu.Entry { text: "Rotate left 10°"; enabled: tools.ink.guide !== InkCanvas.NoGuide; onTriggered: tools.ink.turnGuide(-10) }
                FolioMenu.Entry { text: "Rotate right 10°"; enabled: tools.ink.guide !== InkCanvas.NoGuide; onTriggered: tools.ink.turnGuide(10) }
                FolioMenu.Entry { text: "Hide guide   (Esc)"; enabled: tools.ink.guide !== InkCanvas.NoGuide; onTriggered: guides.choose(InkCanvas.NoGuide) }
                MenuSeparator {}
                FolioMenu.Entry { text: "Laser pointer   (P)"; onTriggered: tools.ink.tool = InkCanvas.Laser }
            }
        }
        Tool {
            objectName: "insertButton"
            visible: !tools.small
            checked: tools.ink.tool >= InkCanvas.Line && tools.ink.tool <= InkCanvas.Text
            text: checked ? ["Line", "Arrow", "Rectangle", "Ellipse", "Text"][tools.ink.tool - InkCanvas.Line] : "Insert"
            hint: "Add text, pictures or shapes"
            path: !checked ? "M12 4V20 M4 12H20" : [
                "M4 20L20 4", "M4 20L20 4 M10 4H20V14", "M3 5H21V19H3Z",
                "M3 12 A9 7 0 1 0 21 12 A9 7 0 1 0 3 12", "M5 8V4H19V8 M12 4V20 M8 20H16"
            ][tools.ink.tool - InkCanvas.Line]
            down: pressed || insertMenu.visible
            onClicked: insertMenu.open()
            FolioMenu {
                id: insertMenu
                y: parent.height + 5
                width: 220
                FolioMenu.Entry { text: "Text   (T)"; onTriggered: tools.ink.tool = InkCanvas.Text }
                FolioMenu.Entry { text: "Picture…"; onTriggered: tools.pictureRequested() }
                FolioMenu.Entry { text: "Paste picture"; onTriggered: tools.pasteRequested() }
                MenuSeparator {}
                FolioMenu.Entry { text: "Line   (L)"; onTriggered: tools.ink.tool = InkCanvas.Line }
                FolioMenu.Entry { text: "Arrow"; onTriggered: tools.ink.tool = InkCanvas.Arrow }
                FolioMenu.Entry { text: "Rectangle   (R)"; onTriggered: tools.ink.tool = InkCanvas.Rectangle }
                FolioMenu.Entry { text: "Ellipse   (O)"; onTriggered: tools.ink.tool = InkCanvas.Ellipse }
            }
        }
    }
    RowLayout {
        Layout.row: 0
        Layout.column: tools.order("History")
        visible: tools.show("History")
        spacing: 0
        Divider { visible: !tools.compact && !tools.minimal }
        Tool {
            objectName: "undo"
            text: "Undo"
            hint: tools.mac ? "Undo (⌘Z)" : "Undo (Ctrl+Z)"
            enabled: tools.ink.canUndo
            path: "M8.5 5.5 L3 11 L8.5 16.5 M3 11 H13 Q21 11 21 19"
            onClicked: tools.ink.undo()
        }
        Tool {
            objectName: "redo"
            text: "Redo"
            hint: tools.mac ? "Redo (⇧⌘Z)" : "Redo (Ctrl+Y)"
            enabled: tools.ink.canRedo
            path: "M15.5 5.5 L21 11 L15.5 16.5 M21 11 H11 Q3 11 3 19"
            onClicked: tools.ink.redo()
        }
    }
    Tool {
        objectName: "replayButton"
        Layout.row: 0
        Layout.column: tools.order("Extras")
        visible: tools.show("Extras") && !tools.small
        text: "Replay"
        hint: "Replay this page"
        path: "M7 4 L20 12 L7 20 Z"
        enabled: tools.replay.available || tools.replay.hasRecording
        down: pressed || replayMenu.visible
        onClicked: {
            if (tools.replay.hasRecording && (tools.replay.available || !tools.replay.hasOriginal)) replayMenu.open()
            else tools.playRequested(tools.replay.hasOriginal)
        }
        FolioMenu {
            id: replayMenu
            y: parent.height + 5
            x: parent.width - width
            width: 220
            FolioMenu.Entry { text: "Replay this session"; enabled: tools.replay.available; onTriggered: tools.playRequested(false) }
            FolioMenu.Entry {
                text: tools.replay.hasOriginal ? "Play saved recording" : "Remove unreadable replay…"
                onTriggered: tools.replay.hasOriginal ? tools.playRequested(true) : tools.removeReplayRequested()
            }
        }
    }
    Item {
        Layout.row: 0
        Layout.column: tools.order("Writing")
        visible: !tools.show("Writing")
        Layout.fillWidth: true
    }
    Tool {
        id: more
        Layout.row: 0
        Layout.column: 4
        objectName: "moreTools"
        visible: tools.overflow
        text: "More tools"
        path: "M4 12H5 M11.5 12H12.5 M19 12H20"
        down: pressed || extra.visible
        onClicked: extra.open()
        FolioMenu {
            id: extra
            y: parent.height + 4
            x: parent.width - width
            width: 242
            FolioMenu.Entry {
                visible: tools.show("Editing")
                text: "Select"
                onTriggered: tools.ink.tool = InkCanvas.Select
            }
            FolioMenu.Entry {
                visible: tools.show("Editing")
                text: "Guides…"
                onTriggered: guides.popup(more, 0, more.height)
            }
            FolioMenu.Entry {
                visible: tools.show("Editing")
                text: "Insert…"
                onTriggered: insertMenu.popup(more, 0, more.height)
            }
            FolioMenu.Entry {
                visible: tools.show("Extras")
                text: "Replay"
                enabled: tools.replay.available || tools.replay.hasRecording
                onTriggered: {
                    if (tools.replay.hasRecording && (tools.replay.available || !tools.replay.hasOriginal))
                        replayMenu.popup(more, 0, more.height)
                    else tools.playRequested(tools.replay.hasOriginal)
                }
            }
            MenuSeparator { visible: tools.show("Editing") || tools.show("Extras") }
            FolioMenu.Entry {
                visible: tools.ink.standalone
                text: "Files and drafts"
                onTriggered: tools.libraryRequested()
            }
            FolioMenu.Entry { text: "Save"; onTriggered: tools.saveRequested() }
            FolioMenu.Entry { visible: tools.ink.standalone; text: "Export…"; onTriggered: tools.exportRequested() }
            FolioMenu.Entry { text: "Settings…"; onTriggered: tools.settingsRequested() }
        }
    }
}
