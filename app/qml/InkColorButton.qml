pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs as Files

Row {
    id: colors
    required property InkCanvas ink
    readonly property bool highlight: ink.tool === InkCanvas.Highlighter
    readonly property bool expanded: Window.width >= 1080

    component Swatch: ToolButton {
        id: swatch
        required property color sample
        width: 32
        height: 36
        checked: Qt.colorEqual(colors.ink.inkColor, sample)
        Accessible.name: text
        ToolTip.visible: hovered && !down
        ToolTip.text: text
        ToolTip.delay: 500
        onClicked: {
            colors.ink.inkColor = sample
            colorPicker.close()
        }
        contentItem: Item {}
        background: Rectangle {
            color: swatch.hovered ? swatch.palette.button : "transparent"
            radius: 5
            border.width: swatch.visualFocus ? 2 : 0
            border.color: swatch.palette.windowText
            Rectangle {
                anchors.centerIn: parent
                width: swatch.width - 6
                height: width
                radius: width / 2
                color: "transparent"
                border.width: swatch.checked ? 2 : 0
                border.color: swatch.palette.highlight
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 4
                    radius: width / 2
                    color: swatch.sample
                    border.color: "#30172f49"
                }
            }
        }
    }

    Swatch {
        id: first
        visible: colors.expanded
        text: colors.highlight ? "Yellow" : "Navy"
        sample: colors.highlight ? "#ffe600" : "#172f49"
    }
    Swatch {
        id: second
        objectName: "secondInk"
        visible: colors.expanded
        text: colors.highlight ? "Cyan" : "Blue"
        sample: colors.highlight ? "#2ef0ff" : "#004de6"
    }
    Swatch {
        id: third
        visible: colors.expanded
        text: colors.highlight ? "Pink" : "Red"
        sample: colors.highlight ? "#ff80ff" : "#cc243d"
    }
    ToolButton {
        id: colorButton
        objectName: "colorButton"
        width: 36
        height: 36
        Accessible.name: "Choose ink color " + colors.ink.inkColor
        ToolTip.visible: hovered && !colorPicker.visible
        ToolTip.text: "Choose ink color"
        ToolTip.delay: 500
        onClicked: colorPicker.open()
        contentItem: Item {
            Rectangle {
                id: current
                visible: !colors.expanded || !(first.checked || second.checked || third.checked)
                anchors.centerIn: parent
                width: 20; height: 20; radius: 10
                color: colors.ink.inkColor
                border.color: "#45172f49"
            }
            Glyph {
                visible: !current.visible
                anchors.centerIn: parent
                width: 12
                height: 12
                path: "M2 4 L6 8 L10 4"
                tint: colorButton.palette.windowText
            }
        }
        background: Rectangle {
            radius: 5
            color: colorButton.hovered || colorPicker.visible ? colorButton.palette.button : "transparent"
            border.color: colorButton.visualFocus ? colorButton.palette.windowText : "transparent"
        }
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
                    Swatch {
                        required property string modelData
                        width: 38; height: 38
                        sample: modelData
                        text: "Ink " + modelData
                    }
                }
            }
            ActionButton {
                width: parent.width
                text: "Custom color…"
                onClicked: {
                    colorPicker.close()
                    customColor.selectedColor = colors.ink.inkColor
                    customColor.open()
                }
            }
        }
    }

    Files.ColorDialog {
        id: customColor
        title: "Choose ink color"
        onAccepted: colors.ink.inkColor = selectedColor
    }
}
