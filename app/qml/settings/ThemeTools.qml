pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ColumnLayout {
    id: editor
    required property FolioSettings settings
    required property bool highlightGroups
    readonly property alias toolbarGroups: groups
    readonly property var values: settings.values
    readonly property bool custom: settings.themeNames.includes(values.theme)
    signal exportTheme(string name)
    signal confirmDelete(string name)
    signal success(string text)
    Layout.fillWidth: true

    required property FolioAppearance appearance
    Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        visible: {
            const a = editor.appearance.luminance(editor.appearance.accent)
            for (const surface of [editor.appearance.panel, editor.appearance.toolbar, editor.appearance.sidebar]) {
                const b = editor.appearance.luminance(surface)
                if ((Math.max(a, b) + 0.05) / (Math.min(a, b) + 0.05) < 3) return true
            }
            return false
        }
        text: "Low accent contrast. Choose a lighter or darker accent, or reset it to Auto."
    }
    RowLayout {
        TextField {
            id: themeName
            Layout.fillWidth: true
            implicitHeight: 38
            placeholderText: "New theme name"
            Accessible.name: placeholderText
            maximumLength: 48
        }
        ActionButton {
            text: "Save copy"
            enabled: themeName.text.trim().length > 0
            onClicked: if (editor.settings.saveTheme(themeName.text.trim())) {
                themeName.clear()
                editor.success("Theme saved")
            }
        }
        ActionButton {
            visible: editor.custom
            enabled: themeName.text.trim().length > 0
            text: "Rename"
            onClicked: if (editor.settings.renameTheme(editor.values.theme, themeName.text.trim())) themeName.clear()
        }
    }
    RowLayout {
        visible: editor.custom
        ActionButton { text: "Export theme…"; onClicked: editor.exportTheme(editor.values.theme) }
        ActionButton { text: "Delete…"; onClicked: editor.confirmDelete(editor.values.theme) }
    }
    ColumnLayout {
        id: groups
        objectName: "field-toolbarOrder"
        Layout.fillWidth: true
        Layout.topMargin: 12
        Label {
            text: "Toolbar groups"
            font.weight: Font.Bold
            color: editor.highlightGroups ? palette.highlight : palette.text
        }
        Repeater {
            model: editor.values.toolbarOrder
            delegate: RowLayout {
                id: group
                required property string modelData
                required property int index
                Layout.fillWidth: true
                function move(delta: int) {
                    const order = editor.values.toolbarOrder.slice()
                    order.splice(index, 1)
                    order.splice(index + delta, 0, modelData)
                    editor.settings.preview({ toolbarOrder: order })
                }
                CheckBox {
                    Layout.fillWidth: true
                    text: group.modelData
                    checked: !editor.values.hiddenGroups.includes(group.modelData)
                    onToggled: {
                        const hidden = editor.values.hiddenGroups.filter(name => name !== group.modelData)
                        if (!checked) hidden.push(group.modelData)
                        editor.settings.preview({ hiddenGroups: hidden })
                    }
                }
                ActionButton {
                    text: "Move " + group.modelData + " up"
                    path: "M5 15L12 8 19 15"
                    enabled: group.index > 0
                    onClicked: group.move(-1)
                }
                ActionButton {
                    text: "Move " + group.modelData + " down"
                    path: "M5 9L12 16 19 9"
                    enabled: group.index < editor.values.toolbarOrder.length - 1
                    onClicked: group.move(1)
                }
            }
        }
    }
}
