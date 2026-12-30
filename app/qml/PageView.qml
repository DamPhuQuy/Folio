pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Shapes

Flickable {
    id: view
    objectName: "pageView"
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    property real zoom: 0

    property bool blocked
    property bool typing: false
    property bool placing: false
    property bool continuous: true
    property bool scrolling: false
    readonly property bool stacked: continuous && ink.standalone && ink.pageCount > 1
    property var layout: []
    readonly property real offset: stacked && layout[ink.pageIndex] ? layout[ink.pageIndex].top : 0
    required property real headerHeight
    readonly property alias sheet: ink
    signal failed(string reason)
    signal pasteFailed(string reason)
    signal notice(string message)
    onPlacingChanged: if (placing) {
        cancelFlick()
        notice("Tap the page to paste")
    }

    Shortcut { sequences: ["Ctrl+=", "Ctrl++"]; enabled: ink.enabled || view.typing; onActivated: view.zoomBy(1.25) }
    Shortcut { sequence: "Ctrl+-"; enabled: ink.enabled || view.typing; onActivated: view.zoomBy(0.8) }
    Shortcut { sequence: "Ctrl+0"; enabled: ink.enabled || view.typing; onActivated: view.zoomBy(0) }

    function visibleCenter(): point {
        const start = ink.mapFromItem(view, 0, 0)
        const end = ink.mapFromItem(view, width, height)
        return Qt.point((Math.max(0, start.x) + Math.min(ink.width, end.x)) / 2,
                        (Math.max(0, start.y) + Math.min(ink.height, end.y)) / 2)
    }
    function placePicture(file) {
        const issue = ink.insertPicture(file, visibleCenter())
        if (issue) failed(issue)
    }
    function paste(at: point) {
        placing = false
        const issue = ink.pasteAt(at)
        if (issue) pasteFailed(issue)
    }
    function pasteInView() {
        cancelFlick()
        if (stacked && (ink.y + ink.height * ink.scale <= contentY || ink.y >= contentY + height))
            focusAt(contentY + height / 2, true)
        if (ink.y + ink.height * ink.scale <= contentY || ink.y >= contentY + height ||
            ink.x + ink.width * ink.scale <= contentX || ink.x >= contentX + width) {
            pasteFailed(ink.error || "Scroll to the page to paste.")
            return
        }
        paste(visibleCenter())
    }

    function chooseGuide(kind: int) {
        if (kind !== InkCanvas.NoGuide && Math.min(ink.width, ink.height) * ink.scale < 200)
            zoomBy(0)
        const center = ink.mapFromItem(view, width / 2, Math.min(height, contentHeight) / 2)
        ink.setGuide(kind, center)
    }

    function zoomBy(factor, at = Qt.point(width / 2, height / 2)) {
        ink.finishStroke()
        cancelFlick()
        const paperPoint = ink.mapFromItem(view, at)
        zoom = factor ? Math.max(0.25, Math.min(4, ink.scale * factor)) : 0
        if (ink.guide !== InkCanvas.NoGuide && Math.min(ink.width, ink.height) * ink.scale < 200)
            ink.setGuide(InkCanvas.NoGuide, Qt.point(0, 0))
        const mapped = ink.mapToItem(view, paperPoint)
        contentX = Math.max(0, Math.min(contentWidth - width, contentX + mapped.x - at.x))
        contentY = Math.max(0, Math.min(contentHeight - height, contentY + mapped.y - at.y))
    }
    function reflow() {
        const positions = []
        let top = 0
        let widest = width
        if (stacked && width > 24) {
            for (let n = 0; n < ink.pageCount; ++n) {
                const size = ink.pageSize(n)
                const factor = zoom || Math.min(1, (width - 24) / size.width)
                const w = size.width * factor
                const h = size.height * factor
                positions.push({top: top, width: w, height: h})
                widest = Math.max(widest, w + 24)
                top += h + 16
            }
        }
        stackWidth = widest
        layout = positions
    }
    function pageAt(at: real): int {
        let lo = 0, hi = layout.length
        while (lo + 1 < hi) {
            const mid = (lo + hi) >> 1
            if (layout[mid].top <= at) lo = mid
            else hi = mid
        }
        return lo
    }
    function changeMode() {
        continuous = !continuous
        reflow()
        reveal(ink.pageIndex)
    }
    function reveal(index: int) {
        if (scrolling) return
        cancelFlick()
        const page = stacked && layout[index]
        if (page) {
            const left = (contentWidth - page.width) / 2
            if (contentX + width <= left || contentX >= left + page.width)
                contentX = (contentWidth - width) / 2
        }
        contentY = Math.max(0, Math.min(contentHeight - height, page ? page.top : 0))
    }
    function focusAt(y: real, pressed: bool) {
        if (!stacked || !layout.length || blocked || !ink.enabled) return
        const n = pageAt(y)
        if (n === ink.pageIndex || y >= layout[n].top + layout[n].height) return
        scrolling = true
        if (!ink.focusPage(n, pressed) && ink.saving) follow.restart()
        scrolling = false
    }
    property real stackWidth: 0
    onWidthChanged: reflow()
    onZoomChanged: reflow()
    onStackedChanged: reflow()
    onContentYChanged: if (stacked && moving) follow.restart()
    onMovementEnded: if (stacked) follow.restart()
    Timer {
        id: follow
        interval: 60
        onTriggered: view.focusAt(view.contentY + view.height / 2, false)
    }
    contentWidth: stacked ? stackWidth : Math.max(width, ink.width * ink.scale + 24)
    contentHeight: stacked && layout.length ? layout[layout.length - 1].top + layout[layout.length - 1].height
                                           : ink.height * ink.scale
    Repeater {
        readonly property int first: view.stacked ? view.pageAt(view.contentY) : 0
        model: view.stacked && view.layout.length ? view.pageAt(view.contentY + view.height) - first + 1 : 0
        id: neighbors
        delegate: Loader {
            id: neighbor
            required property int index
            readonly property int number: neighbors.first + index
            readonly property var rect: view.layout[number]
            active: !!rect && number !== ink.pageIndex
            x: (view.contentWidth - width) / 2
            y: rect ? rect.top : 0
            width: rect ? rect.width : 0
            height: rect ? rect.height : 0
            sourceComponent: PagePreview {
                source: ink
                index: neighbor.number
                textureSize: Qt.size(Math.min(1600, width), Math.min(1600, height))
            }
        }
    }
    ScrollBar.vertical: ScrollBar { }
    ScrollBar.horizontal: ScrollBar { }
    WheelHandler {
        target: null
        enabled: ink.enabled || view.typing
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
        y: Math.round((topOffset + view.offset) * pixelDensity.height) / pixelDensity.height - topOffset
        scale: view.zoom || Math.min(1, (view.width - 24) / implicitWidth)
        transformOrigin: Item.TopLeft
        neighborVisible: neighbors.count > 1
        enabled: !view.blocked && !busy
        onPanRequested: delta => {
            view.cancelFlick()
            view.contentX = Math.max(0, Math.min(view.contentWidth - view.width, view.contentX - delta.x))
            view.contentY = Math.max(0, Math.min(view.contentHeight - view.height, view.contentY - delta.y))
        }
        onPageLoaded: if (!standalone) { view.contentY = 0; view.contentX = 0 }
        onDocumentChanged: if (!view.scrolling) view.reflow()
        onPageRequested: index => view.reveal(index)
        onCaptureRequested: captureView(view.zoom, view.contentX, view.contentY)
        onRestoreView: (factor, horizontal, vertical) => {
            view.cancelFlick()
            view.zoom = factor
            view.reflow()
            view.contentX = Math.max(0, Math.min(horizontal, view.contentWidth - view.width))
            view.contentY = Math.max(0, Math.min(vertical, view.contentHeight - view.height))
        }
        placingPaste: view.placing
        // Wayland may announce our own selection again after the Paste button was pressed.
        onClipboardChanged: if (!hasClipboardSelection) view.placing = false
        onToolChanged: view.placing = false
        onPasteScaled: factor => view.notice("Scaled to " + Number((factor * 100).toPrecision(3)) + "% to fit the page")
        onPastePressed: point => {
            view.focusAt(view.contentY + point.y, true)
            const at = ink.mapFromItem(view, point)
            if (ink.contains(at)) view.paste(at)
            else if (ink.error) view.pasteFailed(ink.error)
        }
        onOutsidePress: point => {
            const local = view.mapFromItem(null, point)
            if (local.x >= 0 && local.x < view.width && local.y >= 0 && local.y < view.height)
                view.focusAt(view.contentY + local.y, true)
        }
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
            rotation: ink.selectionAngle
            visible: width > 0 && height > 0
            color: Qt.alpha(view.palette.highlight, 0.09)
            border.color: ink.angleFits ? view.palette.highlight : view.palette.brightText
            border.width: Math.max(1, 1 / ink.scale)
        }
    }
}
