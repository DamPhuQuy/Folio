import QtQuick
import QtQuick.Controls.Basic

Menu {
    id: menu
    component Choice: ComboBox {
        // Basic paints highlighted rows with light (midlight while pressed).
        palette.light: parent?.palette.highlight ?? "transparent"
        palette.midlight: parent?.palette.highlight ?? "transparent"
        palette.mid: parent?.palette.midlight ?? "transparent"
    }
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
