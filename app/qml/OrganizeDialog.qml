import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Dialog {
    id: organize
    required property WritingSheet ink
    signal finished(bool ok)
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
            model: organize.ink.folders
            Accessible.name: "Destination folder"
        }
    }
    onAccepted: {
        if (title === "New folder") finished(ink.addFolder(itemName.text, folderList.currentIndex))
        else if (title === "Move note") finished(ink.moveNote(folderList.currentIndex))
        else finished(ink.renameNote(itemName.text))
    }
}
