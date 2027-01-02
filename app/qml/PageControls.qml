pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

Grid {
    id: bar
    required property WritingSheet ink
    required property bool leftSide
    required property real uiScale
    required property int iconSize
    required property real availableHeight
    required property real minimumZoom
    readonly property bool showArrows: ink.pageCount > 1 && availableHeight >= 266
    readonly property bool canvasMode: ink.canvasMode
    readonly property alias mapVisible: mapButton.checked
    readonly property real pageWidth: Math.max(56, Math.round((Window.width < 1000 ? 56 : 72) * uiScale))
    signal zoomRequested(real factor)
    signal fitRequested()
    signal paperRequested()
    signal pagesRequested()
    signal failed(string reason)

    columns: canvasMode ? 5 : 1
    padding: canvasMode ? 4 : 0
    leftPadding: canvasMode ? 4 : 2
    rightPadding: leftPadding
    spacing: 2
    Accessible.role: Accessible.ToolBar
    Accessible.name: canvasMode ? "Canvas zoom" : "Pages and zoom"

    function check(ok) {
        if (!ok) failed(ink.error)
    }

    component PageButton: ActionButton {
        width: bar.canvasMode ? height : bar.pageWidth - 4
        height: Math.max(36, Math.min(Math.round(36 * bar.uiScale),
                    Math.floor((bar.availableHeight - 38) / (bar.showArrows ? 7 : 5))))
        iconSize: Math.min(height - 6, Math.round(bar.iconSize * Math.max(1, bar.uiScale)))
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
        visible: !bar.canvasMode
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
        visible: !bar.canvasMode
        enabled: bar.ink.enabled && !bar.ink.readOnly
        text: "Add page"
        path: "M13 3H4V21H20V10L13 3V10H20 M8 15H15 M11.5 11.5V18.5"
        onClicked: bar.check(bar.ink.addPage())
    }
    Item {
        visible: !bar.canvasMode && bar.availableHeight >= 294
        width: bar.pageWidth - 4
        height: 21
        Rectangle { width: 24; height: 1; color: bar.palette.mid; anchors.centerIn: parent }
    }
    component ZoomButton: PageButton {
        required property bool enlarge
        objectName: enlarge ? "zoomIn" : "zoomOut"
        text: enlarge ? "Zoom in" : "Zoom out"
        path: enlarge ? "M5 12H19 M12 5V19" : "M5 12H19"
        enabled: enlarge ? bar.ink.scale < 4 : bar.ink.scale > bar.minimumZoom
        onClicked: bar.zoomRequested(enlarge ? 1.25 : 0.8)
    }
    ZoomButton { enlarge: !bar.canvasMode }
    PageButton {
        objectName: "resetZoom"
        width: bar.canvasMode ? Math.round(62 * bar.uiScale) : bar.pageWidth - 4
        text: (bar.ink.scale * 100).toFixed(bar.ink.scale < 0.001 ? 2 : bar.ink.scale < 0.01 ? 1 : 0) + "%"
        hint: "Reset zoom"
        Accessible.name: hint
        onClicked: bar.zoomRequested(0)
    }
    ZoomButton { enlarge: bar.canvasMode }
    PageButton {
        visible: bar.canvasMode
        objectName: "fitCanvas"
        text: "Fit all writing"
        hint: "Fit all writing (Shift+1) · Pan with Space + drag or middle mouse"
        path: "M4 9V4H9 M15 4H20V9 M20 15V20H15 M9 20H4V15 M9 9H15V15H9Z"
        onClicked: bar.fitRequested()
    }

    PageButton {
        id: mapButton
        objectName: "toggleMinimap"
        visible: bar.canvasMode
        text: "Minimap"
        hint: checked ? "Hide minimap" : "Show minimap"
        checkable: true
        checked: true
        path: "M3 4H21V20H3Z M7 8H15V14H7Z M17 16H18"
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
