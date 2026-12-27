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
    Layout.fillWidth: true

    function configure() {
        sample.applyTools(values)
        sample.tool = erase.checked || pen === "Eraser" ? InkCanvas.Eraser :
                      pen === "Highlighter" ? InkCanvas.Highlighter : pen === "Pen" ? InkCanvas.Pen : InkCanvas.Calligraphy
    }
    onValuesChanged: if (sample) configure()
    onPenChanged: if (sample) configure()
    Component.onCompleted: { sample.clearTrial(); configure() }

    RowLayout {
        Label { text: "Try a stroke"; font.weight: Font.Bold; Layout.fillWidth: true }
        ActionButton {
            id: erase
            visible: trial.pen !== "Eraser"
            text: "Eraser"
            checkable: true
            onToggled: trial.configure()
        }
        ActionButton { objectName: "clearTrial"; text: "Clear"; onClicked: sample.clearTrial() }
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
            anchors.fill: parent
            writingOptions: trial.values
            adaptivePaper: trial.adaptive
            Accessible.name: "Test writing area"
            Accessible.description: "Marks here are discarded when Settings closes."
        }
        Rectangle {
            anchors.fill: parent
            radius: 6
            color: "transparent"
            border.color: palette.mid
        }
    }
}
