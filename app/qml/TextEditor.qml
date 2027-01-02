pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs as Files

FocusScope {
    id: editor
    objectName: "textBox"
    required property PageView pageView
    required property FolioAppearance appearance
    readonly property WritingSheet ink: pageView.sheet
    readonly property int target: Math.round((appearance.dense ? 32 : 36) * Math.max(1, appearance.scale))
    readonly property real unit: ink.documentUnit * ink.scale
    property int itemId
    property int containerId
    property point at
    property real originalSize: 55
    property real fixedWidth: 0
    property color tint
    readonly property real pointSize: fontSize.value === Math.round(originalSize) ? originalSize : fontSize.value
    readonly property var typography: ({size: pointSize, bold: bold.checked, italic: italic.checked, underline: underline.checked})
    readonly property var textStyle: Object.assign({txt: words.text, frameWidth: fixedWidth,
                                                   containerId: containerId, color: tint.toString()}, typography)
    readonly property string fitIssue: visible && words.text.trim() ? ink.textIssue(textStyle, at.x) : ""
    property string applyIssue
    readonly property int available: Math.min(16384, Math.floor((ink.width - at.x) / ink.documentUnit + 1e-6))
    readonly property real paperX: ink.x - pageView.contentX + at.x * ink.scale
    readonly property real paperY: ink.y - pageView.contentY - pageView.controlsTop + Math.min(
                                    at.y * ink.scale - (containerId ? field.height / 2 : 0),
                                    Math.max(0, ink.height * ink.scale - field.height))
    readonly property real cursorY: paperY + words.y + words.cursorRectangle.y * unit
    visible: false
    clip: true
    onTextStyleChanged: applyIssue = ""
    onPointSizeChanged: if (visible) ink.setEditorSpacing(words.textDocument, pointSize)

    Connections {
        target: editor.ink
        function onTextRequested(id, point, style) {
            editor.itemId = id
            editor.containerId = style.containerId || 0
            editor.at = editor.ink.canvasMode ? point : Qt.point(Math.max(0, Math.min(point.x, editor.ink.width -
                                (id || style.frameWidth ? 0 : 100 * editor.ink.documentUnit))), point.y)
            editor.fixedWidth = style.frameWidth || 0
            editor.originalSize = style.size || 55
            fontSize.value = Math.round(editor.originalSize)
            bold.checked = !!style.bold
            italic.checked = !!style.italic
            underline.checked = !!style.underline
            editor.tint = style.color || editor.ink.inkColor
            words.y = 0
            words.text = style.txt || ""
            editor.ink.previewText(id)
            editor.ink.setEditorSpacing(words.textDocument, editor.pointSize)
            editor.applyIssue = ""
            editor.visible = true
            words.forceActiveFocus()
            words.cursorPosition = words.length
            Qt.callLater(editor.revealCursor)
        }
    }
    Connections {
        target: editor.pageView
        function onZoomChanged() { if (editor.visible) Qt.callLater(editor.revealCursor) }
    }

    function finish(apply: bool) {
        if (words.inputMethodComposing) {
            if (apply) InputMethod.commit()
            else InputMethod.reset()
            return
        }
        if (apply) {
            applyIssue = ink.putText(itemId, at, textStyle)
            if (applyIssue) return
        }
        ink.previewText(0)
        visible = false
        words.clear()
        ink.forceActiveFocus()
    }
    function revealCursor() {
        if (!visible || !words.activeFocus) return
        const rect = words.cursorRectangle
        const x = paperX + rect.x * unit
        const low = Math.min(0, field.height - words.height * unit)
        const atBottom = field.height - (rect.y + rect.height) * unit
        words.y = Math.min(0, Math.max(low, Math.min(-rect.y * unit, Math.max(words.y, atBottom))))
        const y = cursorY
        const dx = Math.min(0, x - 8) + Math.max(0, x + 16 - width)
        const dy = Math.min(0, y - 6) + Math.max(0, y + rect.height * unit + 10 - height)
        pageView.moveView(pageView.contentX + dx, pageView.contentY + dy)
    }
    Shortcut {
        sequence: "Escape"
        autoRepeat: false
        enabled: editor.visible && !picker.visible && !words.inputMethodComposing
        onActivated: if (!words.compositionEnded) editor.finish(false)
    }
    Shortcut {
        sequences: ["Ctrl+Return", "Ctrl+Enter"]
        enabled: editor.visible && !picker.visible && !words.inputMethodComposing && confirm.enabled
        onActivated: editor.finish(true)
    }

    Rectangle {
        id: field
        objectName: "textFrame"
        x: editor.paperX
        y: editor.paperY
        width: Math.min(editor.available, editor.fixedWidth || Math.max(100, words.contentWidth + 4)) * editor.unit
        height: Math.min(editor.ink.height * editor.ink.scale, words.height * editor.unit)
        clip: words.height * editor.unit > height
        color: Qt.alpha(palette.highlight, 0.045)
        border.color: editor.fitIssue || editor.applyIssue ? palette.brightText : palette.highlight
        border.width: 2
        TextArea {
            id: words
            objectName: "textInput"
            width: Math.max(1, editor.fixedWidth || editor.available)
            height: Math.max(contentHeight, editor.pointSize * 1.25)
            transformOrigin: Item.TopLeft
            scale: editor.unit
            padding: 0
            color: editor.tint
            background: null
            selectByMouse: true
            textFormat: TextEdit.PlainText
            horizontalAlignment: editor.containerId ? TextEdit.AlignHCenter : TextEdit.AlignLeft
            wrapMode: TextEdit.Wrap
            font: editor.ink.editorFont(editor.typography)
            Accessible.name: "Text on page"
            Accessible.description: error.text
            onCursorRectangleChanged: if (activeFocus) Qt.callLater(editor.revealCursor)
            // Fcitx can commit the preedit and then forward the same Escape to Qt.
            property bool compositionEnded: false
            onInputMethodComposingChanged: compositionEnded = !inputMethodComposing
            onActiveFocusChanged: compositionEnded = false
            Keys.onReleased: event => { compositionEnded = false; event.accepted = false }
            Keys.onEscapePressed: event => {
                if (!event.isAutoRepeat && !compositionEnded) editor.finish(false)
            }
            KeyNavigation.priority: KeyNavigation.BeforeItem
            KeyNavigation.tab: editor.containerId ? fontSize : edge
            KeyNavigation.backtab: confirm.enabled ? confirm : cancel
        }
    }

    Rectangle {
        id: edge
        objectName: "textWidthHandle"
        visible: !editor.containerId
        width: editor.target
        height: width
        radius: 6
        x: Math.max(4, Math.min(editor.width - width - 4, field.x + field.width + 3))
        y: {
            const center = field.y + (field.height - height) / 2
            const side = x >= field.x + field.width
            const above = editor.cursorY > editor.height / 2
            const pos = side ? center : above ? field.y - height - 4 : field.y + field.height + 4
            return Math.max(4, Math.min(editor.height - height - 4, pos))
        }
        color: editor.appearance.panel
        border.width: activeFocus ? 2 : 1
        border.color: palette.highlight
        focusPolicy: Qt.StrongFocus
        KeyNavigation.tab: fontSize
        Accessible.role: Accessible.Slider
        Accessible.name: "Text frame width"
        Accessible.description: "Drag or press Left and Right to reflow the text."
        function resize(value: real) {
            editor.fixedWidth = Math.max(1, Math.min(editor.available, Math.round(value)))
        }
        function adjust(delta: int) { resize(field.width / editor.unit + delta) }
        Keys.onLeftPressed: adjust(-10)
        Keys.onRightPressed: adjust(10)
        Accessible.onIncreaseAction: adjust(10)
        Accessible.onDecreaseAction: adjust(-10)
        Glyph {
            anchors.centerIn: parent
            path: "M3 12H21 M8 7L3 12L8 17 M16 7L21 12L16 17"
            tint: edge.palette.highlight
        }
        MouseArea {
            anchors.fill: parent
            preventStealing: true
            cursorShape: Qt.SizeHorCursor
            property real offset
            onPressed: event => { offset = mapToItem(editor, event.x, event.y).x - field.width }
            onPositionChanged: event => {
                if (pressed) edge.resize((mapToItem(editor, event.x, event.y).x - offset) / editor.unit)
            }
            onReleased: words.forceActiveFocus()
        }
    }

    component FormatButton: ActionButton {
        width: editor.target
        height: width
        horizontalPadding: 2
        checkable: true
        Keys.onReturnPressed: click()
        onClicked: if (!visualFocus) words.forceActiveFocus()
    }

    Rectangle {
        id: commands
        objectName: "textTools"
        color: editor.appearance.panel
        border.color: editor.appearance.border
        radius: 7
        x: Math.max(4, Math.min(editor.width - width - 4, field.x))
        y: {
            const top = Math.min(field.y, edge.y) - height - 8
            const bottom = Math.max(field.y + field.height, edge.y + edge.height) + 8
            const end = editor.height - height - 4
            if (top >= 4) return Math.min(end, top)
            if (bottom <= end) return bottom
            return editor.cursorY > editor.height / 2 ? 4 : end
        }
        width: actions.implicitWidth + 10
        height: actions.implicitHeight + 10 + (error.visible ? error.implicitHeight + 6 : 0)
        MouseArea { anchors.fill: parent }
        Grid {
            id: actions
            x: 5
            y: 5
            spacing: 2
            columns: editor.width >= fontSize.width + 6 * editor.target + 32 ? 7 : 4
            SpinBox {
                id: fontSize
                objectName: "textSize"
                from: 1
                to: 1024
                value: 55
                editable: true
                width: Math.max(120, editor.target * 2 + 56)
                height: editor.target
                Accessible.name: "Text size in document pixels"
                Component.onCompleted: contentItem.Accessible.name = Accessible.name
                KeyNavigation.backtab: edge
            }
            FormatButton { id: bold; objectName: "textBold"; text: "B"; font.bold: true; Accessible.name: "Bold" }
            FormatButton { id: italic; objectName: "textItalic"; text: "I"; font.italic: true; Accessible.name: "Italic" }
            FormatButton { id: underline; objectName: "textUnderline"; text: "U"; font.underline: true; Accessible.name: "Underline" }
            FormatButton {
                objectName: "textColor"
                text: "Text color"
                showName: false
                checkable: false
                onClicked: { picker.selectedColor = editor.tint; picker.open() }
                Rectangle {
                    anchors.centerIn: parent
                    width: 20
                    height: 20
                    radius: 10
                    border.color: palette.mid
                    color: editor.tint
                }
            }
            FormatButton {
                id: cancel
                objectName: "cancelText"
                text: "Cancel (Esc)"
                path: "M6 6L18 18 M6 18L18 6"
                checkable: false
                KeyNavigation.tab: confirm.enabled ? confirm : words
                onClicked: editor.finish(false)
            }
            FormatButton {
                id: confirm
                objectName: "applyText"
                text: "Apply text (Ctrl+Enter)"
                path: "M4 12L9 17L20 6"
                checkable: false
                highlighted: true
                KeyNavigation.tab: words
                enabled: !!words.text.trim() && !editor.fitIssue
                onClicked: editor.finish(true)
            }
        }
        Label {
            id: error
            x: 6
            y: actions.height + 9
            width: parent.width - 12
            text: editor.fitIssue || editor.applyIssue
            visible: !!text
            wrapMode: Text.Wrap
            color: palette.brightText
            onTextChanged: if (text && editor.visible) Accessible.announce(text, Accessible.Polite)
        }
    }
    Files.ColorDialog {
        id: picker
        title: "Text color"
        onAccepted: { editor.tint = selectedColor; words.forceActiveFocus() }
    }
}
