pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

RowLayout {
    id: row
    required property FolioSettings settings
    required property var effective
    required property var spec
    required property FolioAppearance appearance
    readonly property color swatch: String(current).startsWith("#") ? current
        : key === "desk" ? appearance.desk : key === "toolbar" ? appearance.toolbar
        : key === "sidebar" ? appearance.sidebar : key === "accent" ? appearance.accent
        : appearance.text
    property bool highlighted: false
    readonly property string key: spec.key
    readonly property var current: effective[key]
    readonly property var options: spec.options
    readonly property var initial: settings.defaults[key]
    signal pickColor(string field, string color)
    objectName: "field-" + key
    Layout.fillWidth: true
    Layout.minimumHeight: 40

    function save(value) {
        if (value === current) return
        const patch = {}
        patch[key] = value
        if (["scale", "density", "layout", "tabBar", "iconSize", "pageSide"].includes(key)) {
            settings.preview(patch)
            return
        }
        if (/(Smoothing|Trail|Settle)$/.test(key)) {
            const pen = spec.filter.toLowerCase()
            for (const part of ["Smoothing", "Trail", "Settle"])
                if (pen + part !== key) patch[pen + part] = effective[pen + part]
            patch[pen + "Preset"] = "custom"
        }
        if (key.endsWith("Midpoint"))
            patch[spec.filter.toLowerCase() + "Curve"] = "custom"
        if (/^(mouse|stylus).*(Size|Zoom)$/.test(key)) {
            const style = key.replace(/(Size|Zoom)$/, "Style")
            if (["default", "outline"].includes(settings.values[style])) patch[style] = "ring"
        }
        settings.setValues(patch)
    }

    Label {
        text: row.spec.label
        color: row.highlighted ? palette.highlight : palette.text
        leftPadding: row.highlighted ? 8 : 0
        background: Rectangle {
            visible: row.highlighted
            color: Qt.alpha(palette.highlight, 0.12)
            radius: 4
        }
        Layout.fillWidth: true
        Layout.minimumWidth: 66
        wrapMode: Text.Wrap
        font.weight: row.current !== row.initial ? Font.Bold : Font.Normal
    }
    Loader {
        Layout.preferredWidth: 240
        Layout.minimumWidth: 182
        Layout.maximumWidth: 250
        sourceComponent: row.options === "color" ? colors : !row.options ? toggle
                         : row.options.min !== undefined ? number : choice
    }
    Component {
        id: toggle
        Item {
            implicitHeight: 38
            Switch {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                checked: !!row.current
                Accessible.name: row.spec.label
                onToggled: row.save(checked)
            }
        }
    }
    Component {
        id: choice
        FolioMenu.Choice {
            implicitHeight: 36
            Accessible.name: row.spec.label
            model: row.spec.labels || row.options
            currentIndex: row.options.indexOf(row.current)
            onActivated: index => row.save(row.options[index])
        }
    }
    Component {
        id: number
        RowLayout {
            Slider {
                Layout.fillWidth: true
                Layout.minimumWidth: 44
                Layout.minimumHeight: 36
                Accessible.name: row.spec.label
                from: row.options.min
                to: row.options.max
                stepSize: row.options.step
                snapMode: Slider.SnapAlways
                value: Number(row.current)
                onMoved: row.save(Math.round(value * 10) / 10)
            }
            TextField {
                id: numeric
                Layout.preferredWidth: 62
                Layout.minimumHeight: 36
                Accessible.name: row.spec.label + row.options.suffix
                horizontalAlignment: TextInput.AlignRight
                selectByMouse: true
                inputMethodHints: Qt.ImhFormattedNumbersOnly
                text: String(row.current)
                onEditingFinished: {
                    const n = Number(text.trim().replace(",", "."))
                    if (text.trim() && Number.isFinite(n) && n >= row.options.min && n <= row.options.max
                        && Math.abs(n / row.options.step - Math.round(n / row.options.step)) < 1e-6)
                        row.save(n)
                    text = Qt.binding(() => String(row.current))
                }
            }
            Label { text: row.options.suffix }
        }
    }
    Component {
        id: colors
        RowLayout {
            spacing: 4
            TextField {
                Layout.minimumWidth: 70
                Layout.fillWidth: true
                Layout.minimumHeight: 36
                Accessible.name: row.spec.label + " HEX"
                text: row.current || ""
                placeholderText: "Auto"
                selectByMouse: true
                onEditingFinished: {
                    if (/^#[0-9a-fA-F]{6}$/.test(text)) row.save(text)
                    text = Qt.binding(() => row.current || "")
                }
            }
            ActionButton {
                text: "Pick " + row.spec.label
                showName: false
                implicitWidth: 36
                implicitHeight: 36
                contentItem: Rectangle {
                    radius: 12
                    color: row.swatch
                    border.color: palette.text
                }
                onClicked: row.pickColor(row.key, row.swatch.toString())
            }
            ActionButton {
                text: "Ink"
                visible: row.spec.section === "Cursor"
                onClicked: row.save("ink")
            }
            ActionButton {
                text: "Reset " + row.spec.label
                path: "M4 4V10H10 M4 10A8 8 0 1 1 5 16"
                implicitWidth: 36
                implicitHeight: 36
                onClicked: row.save(row.initial)
            }
        }
    }
}
