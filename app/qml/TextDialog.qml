import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Dialog {
    id: textBox
    required property InkCanvas ink

    Connections {
        target: textBox.ink
        function onTextRequested(id, point, style) { textBox.edit(id, point, style) }
    }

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
