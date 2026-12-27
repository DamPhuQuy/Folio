import QtQuick
import QtQuick.Controls.Basic

Menu {
    id: menu
    component Entry: MenuItem {
        implicitHeight: Math.max(36, implicitContentHeight + 6)
        opacity: enabled ? 1 : 0.52
    }
    padding: 6
    margins: 6
    background: Rectangle {
        implicitWidth: 240
        radius: 8
        color: menu.palette.window
        border.color: menu.palette.mid
    }
}
