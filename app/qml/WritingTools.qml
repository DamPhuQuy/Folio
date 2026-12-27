pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Shapes

Rectangle {
    id: tools
    required property InkCanvas ink
    required property Replay replay
    required property int gutter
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
        enabled: tools.ink.enabled && tools.ink.canUndo
        onActivated: tools.ink.undo()
    }
    Shortcut {
        sequences: tools.mac ? ["Ctrl+Shift+Z"] : ["Ctrl+Y", "Ctrl+Shift+Z"]
        enabled: tools.ink.enabled && tools.ink.canRedo
        onActivated: tools.ink.redo()
    }
    Shortcut {
        sequence: "E"
        autoRepeat: false
        enabled: tools.ink.enabled && !penSize.pressed
        onActivated: tools.ink.tool = tools.ink.tool === InkCanvas.Eraser ? tools.lastPen : InkCanvas.Eraser
    }
    Shortcut { sequence: "H"; enabled: tools.ink.enabled; onActivated: tools.ink.tool = InkCanvas.Highlighter }
    Shortcut {
        sequence: "P"
        autoRepeat: false
        enabled: tools.ink.enabled
        onActivated: tools.ink.tool = tools.ink.tool === InkCanvas.Laser ? tools.lastPen : InkCanvas.Laser
    }
    Shortcut { sequence: "S"; enabled: tools.ink.enabled; onActivated: tools.ink.tool = InkCanvas.Select }
    Shortcut { sequence: "T"; enabled: tools.ink.enabled; onActivated: tools.ink.tool = InkCanvas.Text }
    Shortcut { sequence: "L"; enabled: tools.ink.enabled; onActivated: tools.ink.tool = InkCanvas.Line }
    Shortcut { sequence: "R"; enabled: tools.ink.enabled; onActivated: tools.ink.tool = InkCanvas.Rectangle }
    Shortcut { sequence: "O"; enabled: tools.ink.enabled; onActivated: tools.ink.tool = InkCanvas.Ellipse }
    Shortcut { sequences: [StandardKey.Paste]; enabled: tools.ink.enabled; onActivated: tools.pasteRequested() }
    Shortcut {
        sequences: ["Delete", "Backspace"]
        enabled: tools.ink.enabled && tools.ink.hasSelection
        onActivated: tools.ink.deleteSelection()
    }
    Shortcut {
        sequence: "Escape"
        enabled: tools.ink.enabled && (tools.ink.tool >= InkCanvas.Select || tools.ink.guide !== InkCanvas.NoGuide)
        onActivated: {
            if (tools.ink.guide !== InkCanvas.NoGuide) tools.ink.setGuide(InkCanvas.NoGuide, Qt.point(0, 0))
            else if (tools.ink.tool === InkCanvas.Select) tools.ink.clearSelection()
            else tools.ink.tool = tools.lastPen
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
        readonly property color tint: checked ? "white" : tools.palette.windowText
        checkable: toolIndex >= 0
        autoExclusive: checkable
        checked: tools.ink.tool === toolIndex
        onClicked: if (checkable) tools.ink.tool = toolIndex
        horizontalPadding: tools.width < 1320 ? 6 : 10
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
                visible: tools.width >= (button.checkable ? 1130 : 1500) || button.showName
                text: button.text
                color: button.tint
                font.weight: Font.DemiBold
            }
        }
        background: Rectangle {
            implicitHeight: 42
            radius: 8
            color: button.checked ? tools.palette.highlight : button.down ? "#dbe6e8"
                : button.hovered ? "#edf3f4" : "transparent"
            border.color: tools.palette.windowText
            border.width: button.visualFocus ? 2 : 0
        }
    }

    height: 66
    color: "#ffffff"
    Accessible.role: Accessible.ToolBar
    Accessible.name: "Writing tools"

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: tools.gutter
        anchors.rightMargin: tools.gutter
        spacing: 4

        RowLayout {
            visible: tools.width >= 1180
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
                color: tools.palette.windowText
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
            checked: tools.ink.guide !== InkCanvas.NoGuide || tools.ink.tool === InkCanvas.Laser
            text: "Guides"
            hint: "Ruler, protractor and laser pointer"
            path: "M2 15 L15 2 L22 9 L9 22 Z M6 11 L9 14 M9 8 L11 10 M12 5 L15 8"
            onClicked: guides.open()
            Menu {
                id: guides
                y: parent.height + 5
                width: 232
                function choose(kind: int) {
                    tools.ink.tool = tools.lastPen
                    tools.guideRequested(kind)
                }
                MenuItem { objectName: "showRuler"; text: "Ruler"; onTriggered: guides.choose(InkCanvas.Ruler) }
                MenuItem { objectName: "showProtractor"; text: "Protractor"; onTriggered: guides.choose(InkCanvas.Protractor) }
                MenuItem { text: "Rotate left 10°"; enabled: tools.ink.guide !== InkCanvas.NoGuide; onTriggered: tools.ink.turnGuide(-10) }
                MenuItem { text: "Rotate right 10°"; enabled: tools.ink.guide !== InkCanvas.NoGuide; onTriggered: tools.ink.turnGuide(10) }
                MenuItem { text: "Hide guide   (Esc)"; enabled: tools.ink.guide !== InkCanvas.NoGuide; onTriggered: guides.choose(InkCanvas.NoGuide) }
                MenuSeparator {}
                MenuItem { text: "Laser pointer   (P)"; onTriggered: tools.ink.tool = InkCanvas.Laser }
            }
        }
        Tool {
            objectName: "insertButton"
            showName: tools.width >= 840
            checked: tools.ink.tool >= InkCanvas.Line && tools.ink.tool <= InkCanvas.Text
            text: (checked ? ["Line", "Arrow", "Rectangle", "Ellipse", "Text"][tools.ink.tool - InkCanvas.Line] : "Insert") + " ▾"
            hint: "Add text, pictures or shapes"
            path: "M12 4 V20 M4 12 H20"
            onClicked: insertMenu.open()
            Menu {
                id: insertMenu
                y: parent.height + 5
                width: 220
                MenuItem { text: "Text   (T)"; onTriggered: tools.ink.tool = InkCanvas.Text }
                MenuItem { text: "Picture…"; onTriggered: tools.pictureRequested() }
                MenuItem { text: "Paste picture"; onTriggered: tools.pasteRequested() }
                MenuSeparator {}
                MenuItem { text: "Line   (L)"; onTriggered: tools.ink.tool = InkCanvas.Line }
                MenuItem { text: "Arrow"; onTriggered: tools.ink.tool = InkCanvas.Arrow }
                MenuItem { text: "Rectangle   (R)"; onTriggered: tools.ink.tool = InkCanvas.Rectangle }
                MenuItem { text: "Ellipse   (O)"; onTriggered: tools.ink.tool = InkCanvas.Ellipse }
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
            visible: tools.ink.tool === InkCanvas.Select
            RadioButton {
                text: "Box"
                visible: !tools.ink.hasSelection
                checked: !tools.ink.lassoMode
                onClicked: tools.ink.lassoMode = false
            }
            RadioButton {
                objectName: "lassoMode"
                text: "Lasso"
                visible: !tools.ink.hasSelection
                checked: tools.ink.lassoMode
                onClicked: tools.ink.lassoMode = true
            }
            FileAction {
                objectName: "shrinkSelection"
                text: "−"
                visible: tools.ink.hasSelection
                Accessible.name: "Shrink selection"
                onClicked: tools.resizeSelection(0.8)
            }
            FileAction {
                objectName: "enlargeSelection"
                text: "+"
                visible: tools.ink.hasSelection
                Accessible.name: "Enlarge selection"
                onClicked: tools.resizeSelection(1.25)
            }
            FileAction {
                text: "Delete"
                visible: tools.ink.hasSelection
                palette.buttonText: "#a33d32"
                onClicked: tools.ink.deleteSelection()
            }
            Label {
                visible: tools.ink.hasSelection && tools.width >= 1000
                color: "#526677"
                text: "Drag to move · Esc to clear"
            }
        }
        RowLayout {
            visible: tools.ink.tool === InkCanvas.Eraser
            RadioButton {
                objectName: "wholeEraser"
                text: "Whole stroke"
                checked: !tools.ink.segmentEraser
                onClicked: tools.ink.segmentEraser = false
            }
            RadioButton {
                objectName: "segmentEraser"
                text: "Segment"
                checked: tools.ink.segmentEraser
                onClicked: tools.ink.segmentEraser = true
                Accessible.description: "Erase part of handwriting or highlighting"
                ToolTip.text: Accessible.description
                ToolTip.visible: hovered
            }
        }
        Label {
            visible: tools.ink.tool === InkCanvas.Laser
            color: "#a33d32"
            text: tools.width >= 950 ? "Laser · Fades without saving · Esc to exit" : "Laser · Esc to exit"
        }
        RowLayout {
            visible: tools.ink.tool !== InkCanvas.Select && tools.ink.tool !== InkCanvas.Eraser && tools.ink.tool !== InkCanvas.Laser
            spacing: 8
            InkColorButton { ink: tools.ink }
            Label {
                visible: tools.ink.tool === InkCanvas.Text || tools.width >= 1220
                text: tools.ink.tool === InkCanvas.Text ? "Tap to add or edit" : "Width"
                color: tools.palette.windowText
            }
            Slider {
                id: penSize
                visible: tools.ink.tool !== InkCanvas.Text
                Layout.fillWidth: true
                Layout.minimumWidth: 70
                Layout.preferredWidth: tools.width < 900 ? 104 : 146
                Layout.maximumWidth: Layout.preferredWidth
                Layout.preferredHeight: 42
                from: tools.ink.tool === InkCanvas.Highlighter ? 1 : 0.2
                to: tools.ink.tool === InkCanvas.Highlighter ? 12 : 2
                stepSize: tools.ink.tool === InkCanvas.Highlighter ? 0.5 : 0.1
                snapMode: Slider.SnapAlways
                value: tools.ink.widthMm
                onMoved: tools.ink.widthMm = value
                Accessible.name: "Pen width in millimetres"
                ToolTip.text: "Pen width in millimetres"
                ToolTip.visible: hovered
                ToolTip.delay: 600
                palette.midlight: "#d8e3e6"
                palette.dark: tools.palette.highlight
                handle: Rectangle {
                    x: penSize.leftPadding + penSize.visualPosition * (penSize.availableWidth - width)
                    anchors.verticalCenter: parent.verticalCenter
                    implicitWidth: 18
                    implicitHeight: 18
                    radius: 9
                    color: penSize.pressed ? "#d3f4ef" : "white"
                    border.color: penSize.visualFocus ? tools.palette.windowText : tools.palette.highlight
                    border.width: penSize.visualFocus ? 5 : 3
                }
            }
            Label {
                visible: penSize.visible
                Layout.preferredWidth: 58
                text: penSize.value.toFixed(1) + " mm"
                font.weight: Font.DemiBold
                color: tools.palette.windowText
            }
        }
        Item { Layout.fillWidth: true }
        Tool {
            text: "Undo"
            hint: tools.mac ? "Undo (⌘Z)" : "Undo (Ctrl+Z)"
            enabled: tools.ink.canUndo
            path: "M8.5 5.5 L3 11 L8.5 16.5 M3 11 H13 Q21 11 21 19"
            onClicked: tools.ink.undo()
        }
        Tool {
            text: "Redo"
            hint: tools.mac ? "Redo (⇧⌘Z)" : "Redo (Ctrl+Y)"
            enabled: tools.ink.canRedo
            path: "M15.5 5.5 L21 11 L15.5 16.5 M21 11 H11 Q3 11 3 19"
            onClicked: tools.ink.redo()
        }
        Tool {
            objectName: "replayButton"
            text: "Replay"
            hint: "Replay this page"
            path: "M7 4 L20 12 L7 20 Z"
            enabled: tools.replay.available || tools.replay.hasRecording
            onClicked: {
                if (tools.replay.hasRecording && (tools.replay.available || !tools.replay.hasOriginal)) replayMenu.open()
                else tools.playRequested(tools.replay.hasOriginal)
            }
            Menu {
                id: replayMenu
                y: parent.height + 5
                x: parent.width - width
                width: 220
                MenuItem { text: "Replay this session"; enabled: tools.replay.available; onTriggered: tools.playRequested(false) }
                MenuItem {
                    text: tools.replay.hasOriginal ? "Play saved recording" : "Remove unreadable replay…"
                    onTriggered: tools.replay.hasOriginal ? tools.playRequested(true) : tools.removeReplayRequested()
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
