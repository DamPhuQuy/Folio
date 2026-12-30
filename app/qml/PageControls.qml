pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

Column {
    id: bar
    required property WritingSheet ink
    required property bool leftSide
    required property real uiScale
    required property int iconSize
    required property real availableHeight
    readonly property bool showArrows: ink.pageCount > 1 && availableHeight >= 266
    signal zoomRequested(real factor)
    signal paperRequested()
    signal pagesRequested()
    signal failed(string reason)

    width: Math.max(56, Math.round((Window.width < 1000 ? 56 : 72) * uiScale))
    spacing: 2
    Accessible.role: Accessible.ToolBar
    Accessible.name: "Pages and zoom"

    function check(ok) {
        if (!ok) failed(ink.error)
    }

    component PageButton: ActionButton {
        width: parent.width - 4
        height: Math.max(36, Math.min(Math.round(36 * bar.uiScale),
                    Math.floor((bar.availableHeight - 38) / (bar.showArrows ? 7 : 5))))
        iconSize: Math.min(height - 6, Math.round(bar.iconSize * Math.max(1, bar.uiScale)))
        anchors.horizontalCenter: parent.horizontalCenter
        font.pixelSize: Math.round(13 * bar.uiScale)
        palette.buttonText: bar.palette.dark
        horizontalPadding: 2
    }

    PageButton {
        visible: bar.showArrows
        text: "Previous page"
        path: "M5 15L12 8 19 15"
        enabled: bar.ink.enabled && bar.ink.pageIndex > 0
        onClicked: bar.check(bar.ink.select(bar.ink.noteIndex, bar.ink.pageIndex - 1))
    }
    PageButton {
        objectName: "pageActions"
        enabled: bar.ink.enabled
        text: {
            const count = bar.ink.pageCount
            const separator = count < 100 ? " / " : count < 1000 ? "/" : "\n"
            return (bar.ink.pageIndex + 1) + separator + count
        }
        font.pixelSize: Math.round((bar.ink.pageCount >= 100 ? 11 : 13) * bar.uiScale)
        font.weight: Font.Bold
        palette.buttonText: bar.palette.windowText
        hint: "Manage page " + (bar.ink.pageIndex + 1) + " of " + bar.ink.pageCount
        Accessible.name: hint
        down: pressed || pageMenu.visible
        onClicked: bar.ink.standalone ? bar.pagesRequested() : pageMenu.open()
        FolioMenu {
            id: pageMenu
            width: 210
            y: (parent.height - height) / 2
            x: bar.leftSide ? parent.width + 6 : -width - 6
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
        visible: bar.showArrows
        text: "Next page"
        path: "M5 9L12 16 19 9"
        enabled: bar.ink.enabled && bar.ink.pageIndex + 1 < bar.ink.pageCount
        onClicked: bar.check(bar.ink.select(bar.ink.noteIndex, bar.ink.pageIndex + 1))
    }
    PageButton {
        objectName: "addPage"
        enabled: bar.ink.enabled && !bar.ink.readOnly
        text: "Add page"
        path: "M13 3H4V21H20V10L13 3V10H20 M8 15H15 M11.5 11.5V18.5"
        onClicked: bar.check(bar.ink.addPage())
    }
    Item {
        visible: bar.availableHeight >= 294
        width: parent.width
        height: 21
        Rectangle { width: 24; height: 1; color: bar.palette.mid; anchors.centerIn: parent }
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
