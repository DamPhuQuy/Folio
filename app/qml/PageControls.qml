import QtQuick
import QtQuick.Controls.Basic

Column {
    id: bar
    required property WritingSheet ink
    signal zoomRequested(real factor)
    signal paperRequested()
    signal failed(string reason)

    readonly property bool hasLibrary: ink.folder.length > 0
    width: Window.width < 1020 ? 60 : 96
    spacing: 2
    Accessible.role: Accessible.ToolBar
    Accessible.name: "Pages and zoom"

    function check(ok) {
        if (!ok) failed(ink.error)
    }

    component PageButton: ActionButton {
        width: Math.min(parent.width - 4, 68)
        anchors.horizontalCenter: parent.horizontalCenter
        font.pixelSize: 13
        horizontalPadding: 2
    }

    PageButton {
        text: "Previous page"
        path: "M5 15L12 8 19 15"
        enabled: bar.hasLibrary && bar.ink.pageIndex > 0
        onClicked: bar.check(bar.ink.select(bar.ink.noteIndex, bar.ink.pageIndex - 1))
    }
    PageButton {
        objectName: "pageActions"
        text: bar.hasLibrary ? (bar.ink.pageIndex + 1) + " / " + bar.ink.pageCount : "1 / 1"
        font.pixelSize: text.length > 7 ? 11 : 13
        hint: bar.hasLibrary ? "Manage page " + (bar.ink.pageIndex + 1) + " of " + bar.ink.pageCount : "Page paper"
        Accessible.name: hint
        down: pressed || pageMenu.visible
        onClicked: bar.hasLibrary ? pageMenu.open() : bar.paperRequested()
        FolioMenu {
            id: pageMenu
            width: 210
            y: (parent.height - height) / 2
            x: -width - 6
            FolioMenu.Entry { text: "Page paper…"; onTriggered: bar.paperRequested() }
            FolioMenu.Entry { text: "Duplicate page"; onTriggered: bar.check(bar.ink.duplicatePage()) }
            FolioMenu.Entry {
                text: "Move page earlier"
                enabled: bar.ink.pageIndex > 0
                onTriggered: bar.check(bar.ink.movePage(bar.ink.pageIndex - 1))
            }
            FolioMenu.Entry {
                text: "Move page later"
                enabled: bar.ink.pageIndex + 1 < bar.ink.pageCount
                onTriggered: bar.check(bar.ink.movePage(bar.ink.pageIndex + 1))
            }
            MenuSeparator {}
            FolioMenu.Entry { text: "Remove page…"; enabled: bar.ink.pageCount > 1; onTriggered: removePage.open() }
        }
    }
    PageButton {
        text: "Next page"
        path: "M5 9L12 16 19 9"
        enabled: bar.hasLibrary && bar.ink.pageIndex + 1 < bar.ink.pageCount
        onClicked: bar.check(bar.ink.select(bar.ink.noteIndex, bar.ink.pageIndex + 1))
    }
    PageButton {
        objectName: "addPage"
        visible: bar.hasLibrary
        text: "Add page"
        path: "M13 3H4V21H20V10L13 3V10H20 M8 15H15 M11.5 11.5V18.5"
        onClicked: bar.check(bar.ink.addPage())
    }
    Item {
        width: parent.width
        height: 29
        Rectangle { width: 30; height: 1; color: bar.palette.mid; anchors.centerIn: parent }
    }
    PageButton {
        objectName: "zoomIn"
        text: "Zoom in"
        path: "M5 12H19 M12 5V19"
        enabled: bar.ink.scale < 4
        onClicked: bar.zoomRequested(1.25)
    }
    PageButton {
        objectName: "resetZoom"
        text: Math.round(bar.ink.scale * 100) + "%"
        hint: "Reset zoom"
        Accessible.name: hint
        onClicked: bar.zoomRequested(0)
    }
    PageButton {
        objectName: "zoomOut"
        text: "Zoom out"
        path: "M5 12H19"
        enabled: bar.ink.scale > 0.25
        onClicked: bar.zoomRequested(0.8)
    }

    FolioDialog {
        id: removePage
        width: 410
        parent: bar.ApplicationWindow.contentItem
        title: "Remove page " + (bar.ink.pageIndex + 1) + "?"
        standardButtons: Dialog.Yes | Dialog.No
        contentItem: Label { text: "The page will leave this note. This cannot be undone." }
        onAccepted: bar.check(bar.ink.removePage())
    }
}
