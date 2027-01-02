pragma ComponentBehavior: Bound
import QtQuick

Rectangle {
    id: map
    objectName: "minimap"
    required property PageView pageView
    required property FolioAppearance appearance
    readonly property WritingSheet ink: pageView.sheet
    readonly property rect viewport: Qt.rect((pageView.contentX - ink.x) / ink.scale,
        (pageView.contentY + pageView.controlsTop - ink.y) / ink.scale,
        pageView.width / ink.scale, pageView.usableHeight / ink.scale)
    readonly property rect extent: {
        if (dragging) return dragArea
        const a = drawing.area
        if (!a.width) return viewport
        const x = Math.min(a.x, viewport.x)
        const y = Math.min(a.y, viewport.y)
        return Qt.rect(x, y, Math.max(a.right, viewport.right) - x, Math.max(a.bottom, viewport.bottom) - y)
    }
    readonly property real ratio: Math.min((width - 20) / extent.width, (height - 20) / extent.height)
    readonly property real originX: (width - extent.width * ratio) / 2 - extent.x * ratio
    readonly property real originY: (height - extent.height * ratio) / 2 - extent.y * ratio
    property rect dragArea
    property bool dragging: false

    width: Math.round(Math.min(210 * appearance.scale, pageView.width * 0.23, pageView.usableHeight * 0.42))
    height: Math.round(width * 0.59)
    radius: 8
    color: ink.adaptivePaper ? "#1e2228" : "white"
    border.color: activeFocus ? appearance.text : appearance.border
    border.width: activeFocus ? 2 : 1
    // Click focus on the background would cancel the handler's mouse grab.
    focusPolicy: Qt.TabFocus
    clip: true
    Accessible.role: Accessible.Pane
    Accessible.name: "Canvas minimap"
    Accessible.description: "Tap or drag to navigate. Use arrow keys to pan."

    function centerAt(x: real, y: real) {
        if (!ink.enabled || ink.writing) return
        pageView.cancelFlick()
        pageView.moveView(ink.x + x * ink.scale - pageView.width / 2,
                          ink.y + y * ink.scale - pageView.controlsTop - pageView.usableHeight / 2)
    }
    function pan(dx: real, dy: real) {
        centerAt(viewport.x + (1 + dx) * viewport.width / 2,
                 viewport.y + (1 + dy) * viewport.height / 2)
    }
    Keys.onLeftPressed: pan(-1, 0)
    Keys.onRightPressed: pan(1, 0)
    Keys.onUpPressed: pan(0, -1)
    Keys.onDownPressed: pan(0, 1)

    PagePreview {
        id: drawing
        objectName: "minimapDrawing"
        source: map.visible ? map.ink : null
        index: 0
        overview: true
        thumbnail: true
        visible: area.width > 0
        x: map.originX + area.x * map.ratio
        y: map.originY + area.y * map.ratio
        width: Math.max(1, area.width * map.ratio)
        height: Math.max(1, area.height * map.ratio)
    }

    Rectangle {
        id: frame
        objectName: "minimapViewport"
        x: map.originX + (map.viewport.x + map.viewport.width / 2) * map.ratio - width / 2
        y: map.originY + (map.viewport.y + map.viewport.height / 2) * map.ratio - height / 2
        width: Math.max(5, map.viewport.width * map.ratio)
        height: Math.max(5, map.viewport.height * map.ratio)
        radius: 2
        border.color: map.appearance.accentOn(map.color)
        border.width: 2
        color: Qt.alpha(border.color, 0.1)
    }
    HoverHandler { cursorShape: map.dragging ? Qt.ClosedHandCursor : Qt.OpenHandCursor }
    TapHandler {
        gesturePolicy: TapHandler.ReleaseWithinBounds
        property point offset
        function moveTo(pos: point) {
            map.centerAt((pos.x - map.originX - offset.x) / map.ratio,
                         (pos.y - map.originY - offset.y) / map.ratio)
        }
        onPointChanged: if (pressed && map.dragging) moveTo(point.position)
        onPressedChanged: {
            const pos = point.position
            if (pressed) {
                map.dragArea = map.extent
                map.dragging = true
                offset = frame.contains(Qt.point(pos.x - frame.x, pos.y - frame.y))
                         ? Qt.point(pos.x - frame.x - frame.width / 2, pos.y - frame.y - frame.height / 2)
                         : Qt.point(0, 0)
            } else if (Math.abs(pos.x - point.pressPosition.x) + Math.abs(pos.y - point.pressPosition.y) < 3) {
                offset = Qt.point(0, 0)
            }
            moveTo(pos)
            if (!pressed) map.dragging = false
        }
        onCanceled: map.dragging = false
    }
}
