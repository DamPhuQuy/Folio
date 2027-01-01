pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

Item {
    id: tools
    required property PageView pageView
    required property FolioAppearance appearance
    required property bool shortcutsEnabled
    readonly property WritingSheet ink: pageView.sheet
    readonly property bool canUseKeys: ink.enabled && shortcutsEnabled
    readonly property bool canCopy: ink.hasSelection && !ink.writing && !ink.busy && !pageView.placing
    readonly property bool canTurn: canCopy && !ink.readOnly && ink.canRotate
    readonly property int target: Math.round((appearance.dense ? 32 : 36) * Math.max(1, appearance.scale))
    readonly property real topEdge: pageView.controlsTop + 4
    readonly property real bottomEdge: height - pageView.controlsBottom - 4
    readonly property rect box: Qt.rect(ink.x - pageView.contentX + ink.selectionRect.x * ink.scale,
                                       ink.y - pageView.contentY + ink.selectionRect.y * ink.scale,
                                       ink.selectionRect.width * ink.scale, ink.selectionRect.height * ink.scale)
    signal failed(string reason)
    signal notice(string reason)

    function copySelection(cut: bool) {
        if (cut ? ink.cutSelection() : ink.copySelection())
            notice(cut ? "Selection cut" : "Selection copied")
        else
            failed(ink.error)
    }

    function resizeSelection(factor) {
        const issue = tools.ink.resizeSelection(factor)
        if (issue) failed(issue)
    }
    function rotate(degrees: real) {
        const issue = ink.rotateSelection(degrees)
        if (issue) failed(issue)
    }

    Shortcut {
        sequences: [StandardKey.Copy]
        enabled: tools.canUseKeys && tools.canCopy
        onActivated: tools.copySelection(false)
    }
    Shortcut {
        sequences: [StandardKey.Cut]
        enabled: tools.canUseKeys && tools.canCopy && !tools.ink.readOnly
        onActivated: tools.copySelection(true)
    }
    Shortcut {
        sequences: [StandardKey.Paste]
        enabled: tools.canUseKeys && !tools.ink.readOnly && !tools.ink.writing
        onActivated: tools.pageView.pasteInView()
    }
    Shortcut {
        sequences: ["Delete", "Backspace"]
        enabled: tools.canUseKeys && tools.canCopy && !tools.ink.readOnly
        onActivated: tools.ink.deleteSelection()
    }
    Shortcut {
        sequence: "Ctrl+R"
        enabled: tools.canUseKeys && tools.canTurn
        onActivated: tools.rotate(90)
    }
    Shortcut {
        sequence: "Ctrl+Shift+R"
        enabled: tools.canUseKeys && tools.canTurn
        onActivated: tools.rotate(-90)
    }

    component Command: ActionButton {
        width: tools.target
        height: tools.target
        iconSize: tools.appearance.iconSize
        enabled: !tools.ink.readOnly
        Keys.onReturnPressed: click()
    }

    Rectangle {
        id: bar
        objectName: "selectionBar"
        visible: tools.canCopy && tools.ink.enabled && tools.box.x < tools.width && tools.box.y < tools.height
                 && tools.box.right > 0 && tools.box.bottom > 0
        width: commands.implicitWidth + 8
        height: commands.implicitHeight + 8
        x: Math.max(4, Math.min(tools.width - width - 4, tools.box.x + (tools.box.width - width) / 2))
        readonly property bool above: tools.box.y >= tools.topEdge + height + 8
        y: above ? Math.max(tools.topEdge, Math.min(tools.bottomEdge - tools.target - height - 8, tools.box.y - height - 8))
                 : Math.min(tools.bottomEdge - height, Math.max(tools.topEdge + tools.target + 8, tools.box.bottom + 8))
        radius: 8
        color: tools.appearance.panel
        border.color: tools.appearance.border
        MouseArea { anchors.fill: parent }
        Grid {
            id: commands
            columns: tools.width >= tools.target * 8 + 16 ? 8 : 4
            anchors.centerIn: parent
            Command {
                objectName: "copySelection"
                text: "Copy"
                hint: "Copy selection (Ctrl+C)"
                path: "M8 8H20V21H8Z M5 16H3V3H15V5"
                enabled: tools.canCopy
                onClicked: tools.copySelection(false)
            }
            Command {
                objectName: "cutSelection"
                text: "Cut"
                hint: "Cut selection (Ctrl+X)"
                path: "M8 8L21 21 M8 16L21 3 M9 6A3 3 0 1 1 3 6A3 3 0 1 1 9 6 M9 18A3 3 0 1 1 3 18A3 3 0 1 1 9 18"
                onClicked: tools.copySelection(true)
            }
            Command {
                objectName: "shrinkSelection"
                text: "Shrink selection"
                path: "M5 12H19"
                onClicked: tools.resizeSelection(0.8)
            }
            Command {
                objectName: "enlargeSelection"
                text: "Enlarge selection"
                path: "M5 12H19 M12 5V19"
                onClicked: tools.resizeSelection(1.25)
            }
            Command {
                objectName: "rotateLeft"
                text: "Rotate left 90°"
                hint: "Rotate left 90° (Ctrl+Shift+R)"
                path: "M3 4V10H9 M3 10A9 9 0 1 1 5 18"
                enabled: tools.canTurn
                onClicked: tools.rotate(-90)
            }
            Command {
                objectName: "rotateRight"
                text: "Rotate right 90°"
                hint: "Rotate right 90° (Ctrl+R)"
                path: "M21 4V10H15 M21 10A9 9 0 1 0 19 18"
                enabled: tools.canTurn
                onClicked: tools.rotate(90)
            }
            Command {
                id: snap
                objectName: "snapRotation"
                text: "15°"
                hint: "Snap rotation to 15° (Shift)"
                Accessible.name: hint
                checkable: true
                enabled: tools.canTurn
                horizontalPadding: 2
            }
            Command {
                objectName: "deleteSelection"
                text: "Delete selection"
                hint: "Delete selection (Delete)"
                path: "M4 6H20 M9 6V3H15V6 M6 6L7 21H17L18 6 M10 10V17 M14 10V17"
                palette.buttonText: tools.palette.brightText
                onClicked: tools.ink.deleteSelection()
            }
        }
    }

    Rectangle {
        id: handle
        objectName: "rotationHandle"
        visible: tools.ink.rotating || (bar.visible && tools.canTurn)
        width: tools.target
        height: width
        radius: width / 2
        color: tools.appearance.panel
        border.color: tools.ink.angleFits ? tools.palette.highlight : tools.palette.brightText
        border.width: activeFocus ? 3 : 1
        focusPolicy: Qt.StrongFocus
        Accessible.role: Accessible.Button
        Accessible.name: "Rotate selection"
        Accessible.description: "Drag to rotate. Use the arrow keys for 15° steps."
        Accessible.onPressAction: tools.rotate(15)
        Keys.onLeftPressed: tools.rotate(-15)
        Keys.onRightPressed: tools.rotate(15)
        Keys.onReturnPressed: tools.rotate(15)
        Keys.onSpacePressed: tools.rotate(15)
        readonly property real cx: tools.box.x + tools.box.width / 2
        readonly property real cy: tools.box.y + tools.box.height / 2
        readonly property real edgeY: bar.above ? tools.box.bottom + 8 : tools.box.y - height - 8
        readonly property bool side: edgeY < tools.topEdge || edgeY + height > tools.bottomEdge
        readonly property real edgeX: cx < tools.width / 2 ? tools.box.right + 8 : tools.box.left - width - 8
        x: Math.max(4, Math.min(tools.width - width - 4,
                    tools.ink.rotating ? turn.pointer.x - radius : side ? edgeX : cx - radius))
        readonly property real restingY: side ? cy - radius : edgeY
        y: Math.max(tools.topEdge, Math.min(tools.bottomEdge - height, tools.ink.rotating ? turn.pointer.y - radius
                    : bar.above ? Math.max(bar.y + bar.height + 4, restingY) : Math.min(bar.y - height - 4, restingY)))
        Glyph {
            anchors.centerIn: parent
            path: "M20 4V10H14 M20 10A8 8 0 1 0 18 18 M10 12H14 M12 10V14"
            tint: handle.border.color
        }
        MouseArea {
            id: turn
            anchors.fill: parent
            preventStealing: true
            cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
            property point pointer
            property point pivot
            property real startAngle
            function direction(): real {
                return Math.atan2(pointer.y - pivot.y, pointer.x - pivot.x) * 180 / Math.PI
            }
            function preview(event: MouseEvent) {
                pointer = mapToItem(tools, event.x, event.y)
                tools.ink.previewRotation(direction() - startAngle, snap.checked || !!(event.modifiers & Qt.ShiftModifier))
            }
            onPressed: event => {
                pointer = mapToItem(tools, event.x, event.y)
                pivot = Qt.point(handle.cx, handle.cy)
                startAngle = direction()
                event.accepted = tools.ink.beginRotation()
            }
            onPositionChanged: event => { if (pressed && tools.ink.rotating) preview(event) }
            onReleased: event => {
                if (tools.ink.rotating) {
                    preview(event)
                    tools.rotate(tools.ink.selectionAngle)
                }
            }
            onCanceled: tools.ink.cancelTransform()
        }
    }

    Label {
        objectName: "rotationAngle"
        visible: tools.ink.rotating
        text: Math.round(tools.ink.selectionAngle) + "°" + (tools.ink.angleFits ? "" : " · Won’t fit")
        color: tools.ink.angleFits ? palette.text : palette.brightText
        x: Math.max(4, Math.min(tools.width - width - 4, handle.x + handle.radius - width / 2))
        y: handle.y >= height + 10 ? handle.y - height - 6 : handle.y + handle.height + 6
        padding: 6
        background: Rectangle { color: tools.appearance.panel; radius: 4 }
    }

    ActionButton {
        id: paste
        objectName: "pasteSelection"
        visible: (tools.ink.hasClipboardSelection || tools.pageView.placing)
                 && tools.ink.enabled && !tools.ink.readOnly && !tools.ink.writing
        text: tools.pageView.placing ? "Cancel paste" : "Paste"
        hint: tools.pageView.placing ? "Cancel paste (Esc)" : "Tap the page to place the selection"
        highlighted: true
        height: tools.target
        width: Math.max(implicitWidth, tools.target)
        x: tools.width - width - 8
        function overlaps(item: Item, top: real): bool {
            return item.visible && item.x + item.width + 8 > x &&
                   item.y + item.height + 8 > top && item.y < top + height + 8
        }
        y: {
            const middle = (tools.height - height) / 2
            if (!overlaps(bar, middle) && !overlaps(handle, middle)
                && !(bar.visible && tools.box.right > x && tools.box.y < middle + height && tools.box.bottom > middle))
                return middle
            const top = tools.topEdge + 4
            return overlaps(bar, top) || overlaps(handle, top) ? tools.bottomEdge - height - 4 : top
        }
        onClicked: tools.pageView.placing = !tools.pageView.placing
        Keys.onReturnPressed: click()
    }
}
