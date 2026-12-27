import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs as Files

FolioDialog {
    id: paperDialog
    required property InkCanvas ink
    required property list<string> pictureFilters
    objectName: "paperDialog"
    title: "Page paper"
    width: 410
    property color backgroundColor: "white"
    property url photo
    onPhotoChanged: paperIssue.text = ""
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
        spacing: 12
        RowLayout {
            FolioMenu.Choice {
                id: sheetSize
                objectName: "sheetSize"
                Accessible.name: "Page size"
                model: ["LETTER", "LEGAL", "TABLOID", "A0", "A1", "A2", "A3", "A4", "A5", "A6", "A7", "A8"]
                Layout.fillWidth: true
            }
            FolioMenu.Choice {
                id: orientation
                objectName: "orientation"
                Accessible.name: "Orientation"
                model: ["Portrait", "Landscape"]
                Layout.fillWidth: true
            }
        }
        FolioMenu.Choice {
            id: pattern
            objectName: "paperPattern"
            Accessible.name: "Paper pattern"
            onActivated: paperIssue.text = ""
            readonly property var keys: ["blank", "ruled", "ruled10", "ruled15", "ruled20", "ruled30", "ruled40",
                "dotted10", "dotted20", "graph", "isometric", "math", "math10", "math15", "math20", "math30", "math40", "music", "todo", "custom"]
            model: ["Blank", "Ruled", "Ruled 10", "Ruled 15", "Ruled 20", "Ruled 30", "Ruled 40",
                "Dots 10", "Dots 20", "Graph", "Isometric", "Math", "Math 10", "Math 15", "Math 20", "Math 30", "Math 40", "Music", "To-do", "Custom picture"]
            Layout.fillWidth: true
        }
        ActionButton {
            visible: pattern.keys[pattern.currentIndex] === "custom"
            Layout.fillWidth: true
            text: paperDialog.photo.toString() ? "Change picture…" : "Choose picture to fill page…"
            onClicked: paperImage.open()
        }
        RowLayout {
            ActionButton {
                text: "Paper color"
                onClicked: { paperColor.selectedColor = paperDialog.backgroundColor; paperColor.open() }
            }
            Rectangle { implicitWidth: 26; implicitHeight: 26; radius: 4; border.color: paperDialog.palette.mid; color: paperDialog.backgroundColor }
            Item { Layout.fillWidth: true }
            CheckBox { id: paperMargins; text: "Margin lines" }
        }
        Label {
            id: paperIssue
            objectName: "paperIssue"
            Layout.fillWidth: true
            visible: text.length > 0
            wrapMode: Text.Wrap
            color: palette.brightText
        }
        RowLayout {
            Item { Layout.fillWidth: true }
            ActionButton { horizontalPadding: 16; text: "Cancel"; onClicked: paperDialog.reject() }
            ActionButton {
                objectName: "applyPaper"
                text: "Apply"
                horizontalPadding: 20
                highlighted: true
                onClicked: {
                    paperIssue.text = paperDialog.ink.setPaper({size: sheetSize.currentText.toLowerCase(),
                        orientation: orientation.currentText.toLowerCase(), template: pattern.keys[pattern.currentIndex],
                        bg: "#FF" + paperDialog.backgroundColor.toString().slice(-6), borderLines: paperMargins.checked}, paperDialog.photo)
                    if (!paperIssue.text) {
                        paperDialog.accept()
                    }
                }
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
        nameFilters: paperDialog.pictureFilters
        onAccepted: paperDialog.photo = selectedFile
    }
}
