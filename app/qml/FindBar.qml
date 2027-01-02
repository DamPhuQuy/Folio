pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: bar
    required property PageView pageView
    required property FolioAppearance appearance
    readonly property WritingSheet ink: pageView.sheet
    readonly property bool editing: field.activeFocus
    readonly property int target: Math.round((appearance.dense ? 32 : 36) * Math.max(1, appearance.scale))
    property var matches: []
    property int index: 0
    readonly property rect hit: visible && matches.length ? matches[index] : Qt.rect(0, 0, 0, 0)
    objectName: "findBar"
    visible: false
    width: Math.min(pageView.width - 16, Math.max(354, 390 * appearance.scale))
    height: target + 12
    radius: 8
    color: appearance.panel
    border.color: appearance.border

    function open() {
        visible = true
        field.forceActiveFocus()
        field.selectAll()
        search()
    }
    function close() {
        visible = false
        matches = []
        ink.forceActiveFocus()
    }
    function search() {
        index = 0
        matches = ink.findText(field.text)
        if (matches.length) show(0)
    }
    function show(delta: int) {
        if (!matches.length) return
        index = (index + delta + matches.length) % matches.length
        const bounds = matches[index]
        pageView.cancelFlick()
        const space = pageView.usableHeight - height - 32
        const fit = Math.min((pageView.width - 48) / bounds.width, space / bounds.height)
        if (ink.scale < 1 || ink.scale > fit)
            pageView.zoom = Math.max(pageView.minimumZoom, Math.min(1, fit))
        const center = ink.mapToItem(pageView, bounds.x + bounds.width / 2, bounds.y + bounds.height / 2)
        pageView.moveView(pageView.contentX + center.x - pageView.width / 2,
                          pageView.contentY + center.y - pageView.controlsTop - (pageView.usableHeight + height) / 2)
    }
    Connections {
        target: bar.ink
        function onPageLoaded() {
            bar.visible = false
            bar.matches = []
            field.clear()
        }
    }
    Connections {
        target: bar.visible ? bar.ink : null
        function onWritingChanged() { if (bar.ink.writing) bar.close() }
        function onEdited() {
            bar.index = 0
            bar.matches = bar.ink.findText(field.text)
        }
    }
    Shortcut {
        sequence: "Escape"
        enabled: bar.visible && bar.ink.enabled && !field.inputMethodComposing
        onActivated: bar.close()
    }

    MouseArea { anchors.fill: parent }
    RowLayout {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 2
        TextField {
            id: field
            objectName: "findText"
            Layout.fillWidth: true
            Layout.preferredHeight: bar.target
            Layout.minimumWidth: 40
            selectByMouse: true
            placeholderText: bar.ink.canvasMode ? "Find on canvas" : "Find on this page"
            Accessible.name: placeholderText
            Accessible.description: count.text
            onTextChanged: if (bar.visible && !inputMethodComposing) bar.search()
            onInputMethodComposingChanged: if (bar.visible && !inputMethodComposing) bar.search()
            Keys.onPressed: event => {
                if (!inputMethodComposing && (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)) {
                    bar.show(event.modifiers & Qt.ShiftModifier ? -1 : 1)
                    event.accepted = true
                }
            }
        }
        Label {
            id: count
            objectName: "findCount"
            leftPadding: 6
            rightPadding: 6
            text: !field.text.trim() ? "" : bar.matches.length ? (bar.index + 1) + " / " + bar.matches.length : "No matches"
            color: bar.appearance.muted
            font.pixelSize: 13
        }
        ActionButton {
            text: "Previous match"
            hint: "Previous match (Shift+Enter)"
            path: "M5 15L12 8 19 15"
            enabled: bar.matches.length > 0
            implicitWidth: bar.target
            implicitHeight: bar.target
            onClicked: bar.show(-1)
        }
        ActionButton {
            text: "Next match"
            hint: "Next match (Enter)"
            path: "M5 9L12 16 19 9"
            enabled: bar.matches.length > 0
            implicitWidth: bar.target
            implicitHeight: bar.target
            onClicked: bar.show(1)
        }
        ActionButton {
            text: "Close find"
            hint: "Close find (Esc)"
            path: "M6 6L18 18 M6 18L18 6"
            implicitWidth: bar.target
            implicitHeight: bar.target
            onClicked: bar.close()
        }
    }
}
