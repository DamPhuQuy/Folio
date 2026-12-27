pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs as Files

ToolButton {
    id: colorButton
    required property InkCanvas ink
    objectName: "colorButton"
    Accessible.name: "Ink color " + colorButton.ink.inkColor
    ToolTip.visible: hovered && !colorPicker.visible
    ToolTip.text: "Choose ink color"
    ToolTip.delay: 600
    padding: 7
    onClicked: colorPicker.open()
    contentItem: Row {
        spacing: 6
        Rectangle {
            width: 24; height: 24; radius: 12
            color: colorButton.ink.inkColor
            border.color: "#45172f49"
        }
        Glyph {
            visible: Window.width >= 1000
            width: 12
            height: 12
            path: "M2 4 L6 8 L10 4"
            tint: colorButton.palette.windowText
            anchors.verticalCenter: parent.verticalCenter
        }
    }
    background: Rectangle {
        radius: 7
        color: colorButton.hovered || colorPicker.visible ? colorButton.palette.button : "transparent"
        border.color: colorButton.visualFocus ? colorButton.palette.windowText : "transparent"
    }
    Popup {
        id: colorPicker
        y: parent.height + 6
        x: -width / 2 + parent.width / 2
        modal: true
        dim: false
        focus: true
        padding: 12
        background: Rectangle { color: "white"; radius: 10; border.color: colorButton.palette.mid }
        contentItem: Column {
            spacing: 8
            Grid {
                columns: 6
                Repeater {
                    model: ["#172f49", "#000000", "#004de6", "#008055", "#6600cc", "#cc243d",
                            "#ffffff", "#ffe600", "#ff8b21", "#32ff5c", "#2ef0ff", "#ff80ff"]
                    ToolButton {
                        id: swatch
                        required property string modelData
                        width: 38; height: 38
                        Accessible.name: "Ink " + modelData
                        onClicked: { colorButton.ink.inkColor = modelData; colorPicker.close() }
                        background: Rectangle {
                            radius: 19
                            border.width: swatch.visualFocus || Qt.colorEqual(colorButton.ink.inkColor, swatch.modelData) ? 2 : 0
                            border.color: colorButton.palette.highlight
                            color: swatch.hovered ? swatch.palette.button : "transparent"
                            Rectangle {
                                anchors.fill: parent
                                anchors.margins: 6
                                radius: 13
                                color: swatch.modelData
                                border.color: "#30172f49"
                            }
                        }
                    }
                }
            }
            ActionButton {
                width: parent.width
                text: "Custom color…"
                onClicked: {
                    colorPicker.close()
                    customColor.selectedColor = colorButton.ink.inkColor
                    customColor.open()
                }
            }
        }
    }

    Files.ColorDialog {
        id: customColor
        title: "Choose ink color"
        onAccepted: colorButton.ink.inkColor = selectedColor
    }
}
