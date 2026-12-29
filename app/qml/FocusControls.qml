pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic

ActionButton {
    id: handle
    required property string position
    required property bool writing
    required property bool sidebarOpen
    property bool expanded: false
    signal exitRequested()
    objectName: "focusControls"
    anchors.bottom: parent.bottom
    x: position === "Left" ? 8 : position === "Right" ? parent.width - width - 8 : (parent.width - width) / 2
    width: 56
    height: 36
    text: expanded ? "Leave Focus" : "Show writing tools"
    hint: expanded ? "" : text
    path: expanded ? "M3 9H9V3 M15 3V9H21 M21 15H15V21 M9 21V15H3"
                   : "M4 15L12 8L20 15"
    checked: expanded
    onClicked: {
        if (expanded) exitRequested()
        else if (!writing) expanded = true
    }
    onVisibleChanged: if (!visible) expanded = false
    onExpandedChanged: if (expanded) interact()
    function interact() {
        if (expanded) hide.restart()
    }
    Timer {
        id: hide
        objectName: "focusHideTimer"
        interval: 3000
        onTriggered: {
            if (handle.writing || handle.sidebarOpen || handle.Overlay.overlay.visible) restart()
            else handle.expanded = false
        }
    }
}
