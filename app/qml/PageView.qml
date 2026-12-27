import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Shapes

Flickable {
    id: view
    objectName: "pageView"
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    property real zoom: 0

    required property real headerHeight
    readonly property alias sheet: ink
    signal failed(string reason)

    Shortcut { sequences: ["Ctrl+=", "Ctrl++"]; enabled: ink.enabled; onActivated: view.zoomBy(1.25) }
    Shortcut { sequence: "Ctrl+-"; enabled: ink.enabled; onActivated: view.zoomBy(0.8) }
    Shortcut { sequence: "Ctrl+0"; enabled: ink.enabled; onActivated: view.zoomBy(0) }

    function placePicture(file) {
        const center = ink.mapFromItem(view, view.width / 2, Math.min(view.height, ink.height * ink.scale) / 2)
        const issue = ink.insertPicture(file, center)
        if (issue) failed(issue)
    }

    function chooseGuide(kind: int) {
        if (kind !== InkCanvas.NoGuide && Math.min(ink.width, ink.height) * ink.scale < 200)
            zoomBy(0)
        const center = ink.mapFromItem(view, width / 2, Math.min(height, contentHeight) / 2)
        ink.setGuide(kind, center)
    }

    function zoomBy(factor, at = Qt.point(width / 2, height / 2)) {
        cancelFlick()
        const paperPoint = ink.mapFromItem(view, at)
        zoom = factor ? Math.max(0.25, Math.min(4, ink.scale * factor)) : 0
        if (ink.guide !== InkCanvas.NoGuide && Math.min(ink.width, ink.height) * ink.scale < 200)
            ink.setGuide(InkCanvas.NoGuide, Qt.point(0, 0))
        const mapped = ink.mapToItem(view, paperPoint)
        contentX = Math.max(0, Math.min(contentWidth - width, contentX + mapped.x - at.x))
        contentY = Math.max(0, Math.min(contentHeight - height, contentY + mapped.y - at.y))
    }
    contentWidth: Math.max(width, ink.width * ink.scale + 24)
    contentHeight: ink.height * ink.scale
    ScrollBar.vertical: ScrollBar { }
    ScrollBar.horizontal: ScrollBar { }
    WheelHandler {
        target: null
        enabled: ink.enabled
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        acceptedModifiers: Qt.ControlModifier
        onWheel: event => {
            const delta = event.angleDelta.y || event.pixelDelta.y
            view.zoomBy(Math.pow(1.25, delta / 120), view.contentItem.mapToItem(view, event.x, event.y))
            event.accepted = true
        }
    }
    WritingSheet {
        id: ink
        objectName: "ink"
        // Keep live and cached ink on the same screen pixels as the page scrolls.
        readonly property real leftOffset: view.x - view.contentX
        readonly property real topOffset: view.headerHeight + view.y - view.contentY
        x: Math.round((leftOffset + (view.contentWidth - width * scale) / 2) * pixelDensity.width)
           / pixelDensity.width - leftOffset
        y: Math.round(topOffset * pixelDensity.height) / pixelDensity.height - topOffset
        scale: view.zoom || Math.min(1, (view.width - 24) / implicitWidth)
        transformOrigin: Item.TopLeft
        enabled: !Overlay.overlay.visible && !busy
        onPageLoaded: { view.contentY = 0; view.contentX = 0 }
        Accessible.role: Accessible.Canvas
        Accessible.name: "Writing sheet"
        Shape {
            anchors.fill: parent
            visible: ink.lassoPoints.length > 1
            ShapePath {
                strokeColor: view.palette.highlight
                strokeWidth: 1.5 / ink.scale
                fillColor: Qt.alpha(view.palette.highlight, 0.09)
                fillRule: ShapePath.OddEvenFill
                startX: loop.start.x
                startY: loop.start.y
                PathPolyline { id: loop; objectName: "lassoPath"; path: ink.lassoPoints }
                PathLine { x: loop.start.x; y: loop.start.y }
            }
        }
        Rectangle {
            x: ink.selectionRect.x
            y: ink.selectionRect.y
            width: ink.selectionRect.width
            height: ink.selectionRect.height
            visible: width > 0 && height > 0
            color: Qt.alpha(view.palette.highlight, 0.09)
            border.color: view.palette.highlight
            border.width: Math.max(1, 1 / ink.scale)
        }
    }
}
