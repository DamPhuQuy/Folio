import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

FolioDialog {
    id: textBox
    required property InkCanvas ink

    Connections {
        target: textBox.ink
        function onTextRequested(id, point, style) { textBox.edit(id, point, style) }
    }

    objectName: "textBox"
    property int itemId
    property point at
    property real originalSize
    readonly property var textStyle: ({ txt: words.text,
        size: fontSize.value === Math.round(originalSize) ? originalSize : fontSize.value,
        bold: bold.checked, italic: italic.checked, underline: underline.checked })
    readonly property string fitIssue: visible && words.text.trim() ? ink.textIssue(textStyle) : ""
    property string applyIssue
    onTextStyleChanged: applyIssue = ""
    closePolicy: Popup.CloseOnEscape
    width: 470
    title: itemId ? "Edit text" : "Add text"
    function edit(id, point, style) {
        itemId = id
        at = point
        words.text = style.txt || ""
        originalSize = style.size || 55
        fontSize.value = Math.round(originalSize)
        bold.checked = !!style.bold
        italic.checked = !!style.italic
        underline.checked = !!style.underline
        applyIssue = ""
        open()
    }
    function applyText() {
        applyIssue = ink.putText(itemId, at, textStyle)
        if (!applyIssue) accept()
    }
    onOpened: words.forceActiveFocus()
    contentItem: ColumnLayout {
        spacing: 12
        RowLayout {
            Label { text: "Size" }
            SpinBox {
                id: fontSize
                from: 1; to: 1024; editable: true
                Accessible.name: "Text size in document pixels"
            }
            Item { Layout.fillWidth: true }
            ActionButton { id: bold; text: "B"; font.bold: true; checkable: true; Accessible.name: "Bold" }
            ActionButton { id: italic; text: "I"; font.italic: true; checkable: true; Accessible.name: "Italic" }
            ActionButton { id: underline; text: "U"; font.underline: true; checkable: true; Accessible.name: "Underline" }
        }
        ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: 132
            TextArea {
                id: words
                objectName: "textInput"
                padding: 10
                background: Rectangle {
                    color: words.palette.base
                    radius: 5
                    border.width: words.activeFocus ? 2 : 1
                    border.color: words.activeFocus ? words.palette.highlight : words.palette.mid
                }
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
            text: textBox.fitIssue || textBox.applyIssue
            Layout.fillWidth: true
            visible: text.length > 0
            color: palette.brightText
            wrapMode: Text.Wrap
        }
        RowLayout {
            Item { Layout.fillWidth: true }
            ActionButton { horizontalPadding: 16; text: "Cancel"; onClicked: textBox.reject() }
            ActionButton {
                objectName: "applyText"
                text: textBox.itemId ? "Apply" : "Add"
                horizontalPadding: 20
                highlighted: true
                enabled: !!words.text.trim() && !textBox.fitIssue
                onClicked: textBox.applyText()
            }
        }
    }
}
