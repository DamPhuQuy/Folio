import QtQuick
import QtQuick.Controls.Basic

ToolButton {
    id: action
    horizontalPadding: Window.width < 840 ? 6 : 10
    background: Rectangle {
        implicitWidth: 36
        implicitHeight: 36
        radius: 7
        color: action.highlighted ? action.palette.dark : action.down ? "#dbe6e8"
               : action.hovered ? "#edf3f4" : "transparent"
        border.width: action.visualFocus ? 2 : 0
        border.color: action.palette.windowText
    }
}
