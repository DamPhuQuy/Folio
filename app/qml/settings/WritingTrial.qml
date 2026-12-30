pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ColumnLayout {
    id: trial
    required property FolioSettings settings
    required property bool adaptive
    required property bool shortWindow
    required property string pen
    readonly property var values: settings.values
    readonly property bool buttons: pen === "Pen buttons"
    property string feedback
    Layout.fillWidth: true

    function configure() {
        sample.applyTools(values)
        sample.tool = erase.checked || pen === "Eraser" ? InkCanvas.Eraser :
                      pen === "Highlighter" ? InkCanvas.Highlighter : pen === "Pen" ? InkCanvas.Pen : InkCanvas.Calligraphy
    }
    onValuesChanged: if (sample) configure()
    onPenChanged: {
        feedback = ""
        detector.stop()
        if (sample) configure()
    }
    Component.onCompleted: { sample.clearTrial(); configure() }

    RowLayout {
        Label {
            text: trial.buttons ? "Test pen buttons" : "Try a stroke"
            font.weight: Font.Bold
            Layout.fillWidth: true
        }
        ActionButton {
            objectName: "detectButtons"
            visible: trial.buttons
            text: "Detect"
            onClicked: {
                trial.feedback = "Hold the pen over the pad and press a side button."
                detector.restart()
            }
        }
        ActionButton {
            id: erase
            visible: trial.pen !== "Eraser" && !trial.buttons
            text: "Eraser"
            checkable: true
            onToggled: trial.configure()
        }
        ActionButton { objectName: "clearTrial"; text: "Clear"; onClicked: sample.clearTrial() }
    }
    Timer {
        id: detector
        interval: 5000
        onTriggered: trial.feedback = "No pen button detected. Check the tablet driver’s button mapping."
    }
    Label {
        objectName: "penButtonStatus"
        visible: trial.buttons
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        text: trial.feedback || "Press a side button over the pad. These settings apply to all pens on this device."
        Accessible.role: Accessible.StaticText
        onTextChanged: if (visible && trial.feedback) Accessible.announce(text, Accessible.Polite)
    }
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: trial.shortWindow ? 74 : 112
        color: trial.adaptive ? "#1e2228" : "white"
        radius: 6
        clip: true
        InkCanvas {
            id: sample
            objectName: "trialCanvas"
            width: parent.width * (trial.buttons ? 2 : 1)
            height: parent.height * (trial.buttons ? 2 : 1)
            onWidthChanged: x = (parent.width - width) / 2
            onHeightChanged: y = (parent.height - height) / 2
            writingOptions: trial.values
            adaptivePaper: trial.adaptive
            Accessible.name: "Test writing area"
            Accessible.description: "Marks here are discarded when Settings closes."
            onPenButton: (number, pressed) => {
                detector.stop()
                const action = trial.values["button" + number + "Action"]
                trial.feedback = "Button " + number + (pressed ? " pressed" : " released") + " · " + action
            }
            onPanRequested: delta => {
                x = Math.max(parent.width - width, Math.min(0, x + delta.x))
                y = Math.max(parent.height - height, Math.min(0, y + delta.y))
            }
            Rectangle {
                visible: sample.hasSelection
                x: sample.selectionRect.x
                y: sample.selectionRect.y
                width: sample.selectionRect.width
                height: sample.selectionRect.height
                color: Qt.alpha(palette.highlight, 0.09)
                border.color: palette.highlight
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: 6
            color: "transparent"
            border.color: palette.mid
        }
    }
}
