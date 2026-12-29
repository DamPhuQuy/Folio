pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs as Files

FolioDialog {
    id: panel
    objectName: "pagesPanel"
    required property WritingSheet ink
    required property bool continuous
    property list<int> selection
    property int rangeAnchor: -1
    onSelectionChanged: if (selection.length && !selection.includes(rangeAnchor)) rangeAnchor = selection[0]
    readonly property bool canEditSelection: !ink.readOnly && selection.length > 0
    signal modeRequested()
    signal exportRequested(list<int> selection)
    signal paperRequested()
    signal failed(string reason)
    title: "Pages"
    width: Math.min(740, parent.width - 24)
    height: Math.min(620, parent.height - 30)
    onOpened: {
        selection = [ink.pageIndex]
        grid.positionViewAtIndex(ink.pageIndex, GridView.Contain)
    }

    function operate(action, target = -1) {
        if (ink.editPages(selection, action, target)) selection = [ink.pageIndex]
        else failed(ink.error)
    }
    function choose(index, modifiers) {
        const at = selection.indexOf(index)
        if (modifiers & Qt.ShiftModifier) {
            const first = selection.length ? rangeAnchor : index
            const range = []
            for (let n = Math.min(first, index); n <= Math.max(first, index); ++n) range.push(n)
            selection = range
        } else if (modifiers & (Qt.ControlModifier | Qt.MetaModifier)) {
            if (at === -1) selection.push(index)
            else selection.splice(at, 1)
        } else if (ink.goTo(index)) close()
        else failed(ink.error)
    }

    contentItem: ColumnLayout {
        RowLayout {
            Label { text: "Go to" }
            SpinBox {
                id: pageNumber
                editable: true
                from: 1
                to: panel.ink.pageCount
                value: panel.ink.pageIndex + 1
                onValueModified: grid.positionViewAtIndex(value - 1, GridView.Contain)
            }
            ActionButton { text: "Go"; onClicked: panel.choose(pageNumber.value - 1, 0) }
            Item { Layout.fillWidth: true }
            CheckBox { text: "Continuous"; checked: panel.continuous; onClicked: panel.modeRequested() }
            ActionButton {
                objectName: "selectedPagePaper"
                enabled: panel.canEditSelection && panel.selection.length === 1
                text: panel.selection.length === 1 ? "Paper for page " + (panel.selection[0] + 1) + "…" : "Page paper…"
                onClicked: {
                    const target = panel.selection[0]
                    if (target !== panel.ink.pageIndex && !panel.ink.goTo(target)) {
                        panel.failed(panel.ink.error)
                        return
                    }
                    panel.close()
                    panel.paperRequested()
                }
            }
        }
        GridView {
            id: grid
            objectName: "pageGrid"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: panel.visible ? panel.ink.pageCount : 0
            cellWidth: width / Math.max(1, Math.floor(width / 142))
            cellHeight: 172
            cacheBuffer: 0
            ScrollBar.vertical: ScrollBar {}
            delegate: Item {
                id: slot
                required property int index
                readonly property bool chosen: panel.selection.includes(index)
                width: grid.cellWidth
                height: grid.cellHeight
                DropArea {
                    anchors.fill: parent
                    onDropped: drop => {
                        if (panel.ink.readOnly) return
                        panel.operate("move", slot.index)
                        drop.acceptProposedAction()
                    }
                    Rectangle {
                        id: tile
                        width: slot.width - 12
                        height: slot.height - 12
                        radius: 7
                        color: slot.chosen ? panel.palette.light : "transparent"
                        border.color: slot.chosen || parent.containsDrag ? panel.palette.highlight : panel.palette.mid
                        Drag.source: slot
                        Drag.hotSpot: Qt.point(width / 2, height / 2)
                        PagePreview {
                            objectName: "pageThumbnail"
                            source: panel.ink
                            index: slot.index
                            thumbnail: true
                            anchors.centerIn: parent
                            anchors.verticalCenterOffset: -10
                            // PagePreview.index also notifies when pages change order without changing count.
                            readonly property size extent: panel.ink.pageSize(index)
                            readonly property real factor: Math.min((tile.width - 22) / extent.width, 116 / extent.height)
                            width: extent.width * factor
                            height: extent.height * factor
                        }
                        MouseArea {
                            anchors.fill: parent
                            drag.target: panel.ink.readOnly ? null : tile
                            onClicked: mouse => panel.choose(slot.index, mouse.modifiers)
                            onPositionChanged: {
                                if (!drag.active || tile.Drag.active) return
                                if (!slot.chosen) panel.selection = [slot.index]
                                slot.z = 2
                                tile.Drag.active = true
                            }
                            function reset() {
                                slot.z = 0
                                tile.x = 0
                                tile.y = 0
                            }
                            onReleased: {
                                if (tile.Drag.active) tile.Drag.drop()
                                reset()
                            }
                            onCanceled: { tile.Drag.cancel(); reset() }
                        }
                        CheckBox {
                            objectName: "selectPage"
                            anchors.right: parent.right
                            checked: slot.chosen
                            Accessible.name: "Select page " + (slot.index + 1)
                            onClicked: panel.choose(slot.index, Qt.ControlModifier)
                        }
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 3
                            text: slot.index + 1
                        }
                    }
                }
            }
        }
        RowLayout {
            Label { Layout.fillWidth: true; text: panel.selection.length + " selected" }
            ActionButton { text: "Duplicate"; enabled: panel.canEditSelection; onClicked: panel.operate("duplicate") }
            ActionButton { text: "Move to…"; enabled: panel.canEditSelection; onClicked: destination.open() }
            ActionButton {
                objectName: "deletePages"
                text: "Delete"
                enabled: panel.canEditSelection
                onClicked: panel.operate("remove")
            }
            ActionButton {
                objectName: "exportPages"
                text: "Export…"
                enabled: panel.selection.length > 0
                onClicked: { panel.close(); panel.exportRequested(panel.selection) }
            }
            ActionButton { text: "Done"; highlighted: true; onClicked: panel.close() }
        }
    }
    Files.FileDialog {
        id: destination
        title: "Move pages to another document"
        nameFilters: ["Folio (*.folio *.FOLIO)"]
        onAccepted: {
            if (panel.ink.transferToUrl(panel.selection, selectedFile)) panel.close()
            else panel.failed(panel.ink.error)
        }
    }
}
