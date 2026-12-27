import QtQuick
import QtQuick.Controls.Basic

ToolButton {
    id: action
    property string path
    property int iconSize: 24
    property string hint: text
    property bool showName: !path
    property bool dropdown: false
    readonly property color tint: !enabled ? Qt.alpha(palette.buttonText, 0.46)
                                  : highlighted ? palette.highlightedText
                                  : checked ? palette.highlight : palette.buttonText
    hoverEnabled: true
    padding: 6
    horizontalPadding: 8
    focusPolicy: Qt.StrongFocus
    Accessible.name: text
    Accessible.description: hint
    ToolTip.text: hint
    ToolTip.visible: hovered && !down && hint !== "" && (!showName || hint !== text)
    ToolTip.delay: 550

    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 6
            Glyph {
                visible: action.path !== ""
                path: action.path
                scale: action.iconSize / 24
                tint: action.tint
                anchors.verticalCenter: parent.verticalCenter
            }
            Label {
                visible: action.showName
                text: action.text
                horizontalAlignment: Text.AlignHCenter
                font: action.font
                color: action.tint
                anchors.verticalCenter: parent.verticalCenter
            }
            Glyph {
                visible: action.dropdown
                width: 12
                height: 12
                path: "M2 4 L6 8 L10 4"
                tint: action.tint
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    background: Rectangle {
        implicitWidth: 36
        implicitHeight: 36
        radius: 5
        color: action.highlighted && !action.enabled ? action.palette.button
               : action.highlighted ? (action.down ? Qt.darker(action.palette.highlight, 1.3)
                : action.hovered ? Qt.darker(action.palette.highlight, 1.1) : action.palette.highlight)
               : action.down ? action.palette.midlight : action.hovered || action.checked ? action.palette.button
               : "transparent"
        border.width: action.visualFocus ? 2 : 0
        border.color: action.palette.windowText
    }
}
