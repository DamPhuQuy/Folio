pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs as Files

FolioDialog {
    id: dialog
    required property FolioSettings settings
    required property WritingSheet ink
    required property Workspace workspace
    objectName: "settingsDialog"
    title: "Settings"
    width: Math.min(860, (parent?.width || 750) - 24)
    height: Math.min(690, (parent?.height || 480) - 24)
    padding: 16
    closePolicy: Popup.CloseOnEscape
    readonly property bool narrow: width < 760
    readonly property var values: settings.values
    property string section: values.settingsSection || "General"
    property string pen: "Calligraphy"
    property string cursorTool: "Calligraphy"
    property string device: "Stylus"
    property string highlightKey
    property string notice
    readonly property bool searching: search.text.trim().length > 0 || changed.checked
    readonly property string filter: section === "Writing" ? pen : section === "Cursor" ? device + " " + cursorTool : ""
    readonly property bool storage: section === "Storage & Recovery"
    readonly property Flickable viewport: scroll.contentItem as Flickable
    SettingsCatalog { id: catalog; settings: dialog.settings }
    FolioAppearance { id: appearanceColors; options: dialog.values }

    function selectSection(name: string) {
        search.clear()
        changed.checked = false
        section = name
        settings.setValue("settingsSection", name)
        viewport.contentY = 0
        closeButton.forceActiveFocus()
    }
    function showTrial() { selectSection("Writing") }
    function fieldFor(key: string): Item {
        if (key === "toolbarOrder" && themeTools.item)
            return (themeTools.item as ThemeTools).toolbarGroups
        for (let i = 0; i < rows.count; ++i) {
            const field = rows.itemAt(i)
            if (field && field.key === key) return field
        }
        return null
    }
    function normalized(text: string): string {
        return text.toLowerCase().normalize("NFD").replace(/[\u0300-\u036f]/g, "").replace(/đ/g, "d").trim()
    }
    function reveal(item) {
        const area = viewport
        if (!item || !scroll.visible || !contents.containsFocus(item)) return
        const y = item.mapToItem(contents, 0, 0).y
        if (y < area.contentY) area.contentY = Math.max(0, y - 6)
        else if (y + item.height > area.contentY + area.height)
            area.contentY = y + item.height - area.height + 6
    }
    function locate(field) {
        if (field.section === "Writing" && field.filter) pen = field.filter
        if (field.section === "Cursor") {
            const pair = field.filter.split(" ")
            device = pair[0]
            cursorTool = pair[1]
        }
        selectSection(field.section)
        highlightKey = field.key
        Qt.callLater(() => {
            // A section change creates new rows before the layout has positioned them.
            contentItem.ensurePolished()
            contents.ensurePolished()
            const row = fieldFor(highlightKey)
            if (row) {
                reveal(row)
                const next = row.nextItemInFocusChain()
                if (next) next.forceActiveFocus(Qt.TabFocusReason)
            }
            flash.restart()
        })
    }
    function status(message: string) { notice = message; fade.restart() }
    function confirm(action: string, subject: string) {
        confirmation.actionName = action
        confirmation.subject = subject
        confirmation.open()
    }
    Timer { id: flash; interval: dialog.values.reduceMotion ? 2000 : 1300; onTriggered: dialog.highlightKey = "" }
    Timer { id: fade; interval: 2800; onTriggered: dialog.notice = "" }
    Shortcut {
        sequences: [StandardKey.Find]
        enabled: dialog.visible && !dialog.settings.previewing
        onActivated: { search.forceActiveFocus(); search.selectAll() }
    }
    Connections {
        target: dialog.contentItem.Window.window
        function onActiveFocusItemChanged() {
            if (dialog.visible) dialog.reveal(dialog.contentItem.Window.window.activeFocusItem)
        }
    }
    onOpened: search.forceActiveFocus()
    onClosed: if (settings.previewing) settings.revert()

    contentItem: ColumnLayout {
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            TextField {
                id: search
                objectName: "settingsSearch"
                placeholderText: "Search settings"
                Accessible.name: placeholderText
                Layout.fillWidth: true
                Layout.minimumHeight: 38
                selectByMouse: true
                onAccepted: if (results.count > 0) dialog.locate(results.model[0])
                Keys.onEscapePressed: event => {
                    if (text) { clear(); event.accepted = true }
                    else event.accepted = false
                }
            }
            CheckBox { id: changed; objectName: "settingsChangedOnly"; text: "Changed only"; Accessible.name: text }
            FolioMenu.Choice {
                visible: dialog.narrow
                Layout.preferredWidth: 198
                Accessible.name: "Section"
                model: catalog.sections
                currentIndex: catalog.sections.indexOf(dialog.section)
                onActivated: dialog.selectSection(currentText)
            }
        }
        RowLayout {
            Layout.fillHeight: true
            Layout.fillWidth: true
            spacing: 15
            ColumnLayout {
                visible: !dialog.narrow
                Layout.alignment: Qt.AlignTop
                Layout.fillWidth: false
                Layout.preferredWidth: 174
                spacing: 2
                Repeater {
                    model: catalog.sections
                    delegate: ItemDelegate {
                        required property string modelData
                        Layout.fillWidth: true
                        implicitHeight: 40
                        text: modelData.replace("&", "&&")
                        highlighted: !dialog.searching && dialog.section === modelData
                        palette.highlightedText: dialog.palette.text
                        font.weight: highlighted ? Font.Bold : Font.Normal
                        background: Rectangle {
                            color: parent.highlighted || parent.hovered ? dialog.palette.button : "transparent"
                            radius: 6
                            border.color: dialog.palette.highlight
                            border.width: parent.visualFocus ? 2 : 0
                        }
                        onClicked: dialog.selectSection(modelData)
                    }
                }
            }
            Rectangle {
                visible: !dialog.narrow
                implicitWidth: 1
                Layout.fillHeight: true
                color: dialog.palette.mid
            }
            ListView {
                id: results
                objectName: "settingsResults"
                visible: dialog.searching
                Layout.fillHeight: true
                Layout.fillWidth: true
                clip: true
                model: {
                    if (!visible) return []
                    const query = dialog.normalized(search.text)
                    const source = catalog.fields.concat([
                        {key:"storage", section:"Storage & Recovery", label:"Backups and version history", keywords:"sao luu phuc hoi thu muc lich su folder recovery"},
                        {key:"transfer", section:"General", label:"Import and export settings", keywords:"nhap xuat cau hinh"},
                        {key:"toolbarOrder", section:"Appearance", label:"Toolbar groups", keywords:"nhom cong cu"}
                    ])
                    return source.filter(f => (!changed.checked ||
                        (f.key === "toolbarOrder" && catalog.effective.hiddenGroups.length > 0) ||
                        JSON.stringify(catalog.effective[f.key]) !== JSON.stringify(dialog.settings.defaults[f.key])) &&
                        dialog.normalized([f.label, f.section, f.keywords, f.filter || "", f.labels || ""].join(" ")).includes(query))
                }
                ScrollBar.vertical: ScrollBar {}
                delegate: ItemDelegate {
                    required property var modelData
                    width: results.width
                    text: [modelData.section, modelData.filter, modelData.label].filter(Boolean).join("   ›   ")
                    onClicked: dialog.locate(modelData)
                }
                Label { visible: !results.count; text: "No matching settings"; anchors.centerIn: parent }
            }
            Loader {
                Layout.fillHeight: true
                Layout.fillWidth: true
                visible: active
                active: dialog.storage && !dialog.searching
                sourceComponent: BackupDialog { workspace: dialog.workspace; ink: dialog.ink }
            }
            ScrollView {
                id: scroll
                visible: !dialog.storage && !dialog.searching
                Layout.fillHeight: true
                Layout.fillWidth: true
                contentWidth: availableWidth
                clip: true
                // The software renderer can paint Shape icons outside the scroll clip.
                layer.enabled: GraphicsInfo.api === GraphicsInfo.Software
                background: Rectangle { color: dialog.palette.window }
                ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                ScrollBar.vertical.policy: contents.implicitHeight > height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
                ColumnLayout {
                    id: contents
                    width: Math.max(0, scroll.availableWidth - 16)
                    spacing: 6
                    function containsFocus(item): bool {
                        while (item && item !== contents) item = item.parent
                        return item === contents
                    }
                    Label { text: dialog.section; font.pixelSize: 18; font.weight: Font.Bold }
                    RowLayout {
                        visible: dialog.section === "Writing" || dialog.section === "Cursor"
                        FolioMenu.Choice {
                            visible: dialog.section === "Cursor"
                            Layout.fillWidth: true
                            Accessible.name: "Input device"
                            model: catalog.devices
                            currentIndex: model.indexOf(dialog.device)
                            onActivated: dialog.device = currentText
                        }
                        FolioMenu.Choice {
                            Layout.fillWidth: true
                            Accessible.name: "Tool to customize"
                            model: dialog.section === "Cursor" ? catalog.cursorTools : catalog.pens.concat(["Pen buttons"])
                            currentIndex: model.indexOf(dialog.section === "Cursor" ? dialog.cursorTool : dialog.pen)
                            onActivated: {
                                if (dialog.section === "Cursor") dialog.cursorTool = currentText
                                else dialog.pen = currentText
                            }
                        }
                    }
                    Loader {
                        active: dialog.visible && (dialog.section === "Writing" || dialog.section === "Cursor")
                        visible: active
                        Layout.fillWidth: true
                        sourceComponent: WritingTrial {
                            settings: dialog.settings
                            adaptive: dialog.ink.adaptivePaper
                            shortWindow: dialog.height < 540
                            pen: dialog.section === "Writing" ? dialog.pen : dialog.cursorTool
                        }
                    }

                    Label {
                        visible: dialog.section === "Paper"
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: "For new paper notes. Added pages normally inherit the current paper."
                    }
                    Repeater {
                        id: rows
                        model: {
                            const page = catalog.fields.filter(field => field.section === dialog.section)
                            if (dialog.filter === "Pen buttons")
                                return page.filter(field => field.filter === dialog.filter && (!field.key.endsWith("Mode")
                                    || ["eraser", "lasso", "pan"].includes(dialog.values[field.key.replace("Mode", "Action")])))
                            return page.filter(field => !!field.filter && field.filter === dialog.filter)
                                       .concat(page.filter(field => !field.filter))
                        }
                        delegate: SettingField {
                            required property var modelData
                            settings: dialog.settings
                            effective: catalog.effective
                            spec: modelData
                            appearance: appearanceColors
                            onPickColor: (field, color) => {
                                picker.field = field
                                picker.selectedColor = color.startsWith("#") ? color : dialog.palette.highlight
                                picker.open()
                            }
                            highlighted: dialog.highlightKey === key
                        }
                    }
                    ActionButton {
                        visible: dialog.section === "Writing" && dialog.filter !== "Pen buttons"
                        text: "Apply defaults to open tabs"
                        onClicked: { dialog.ink.applyDefaults(dialog.values); dialog.status("Defaults applied to open tabs") }
                    }
                    Loader {
                        id: themeTools
                        active: dialog.section === "Appearance"
                        visible: active
                        Layout.fillWidth: true
                        sourceComponent: ThemeTools {
                            settings: dialog.settings
                            appearance: appearanceColors
                            highlightGroups: dialog.highlightKey === "toolbarOrder"
                            onSuccess: text => dialog.status(text)
                            onExportTheme: name => { output.theme = name; output.open() }
                            onConfirmDelete: name => dialog.confirm("Delete theme", name)
                        }
                    }
                    RowLayout {
                        visible: dialog.section === "General" || dialog.section === "Appearance"
                        ActionButton { text: "Import…"; onClicked: input.open() }
                        ActionButton { text: "Export settings…"; onClicked: { output.theme = ""; output.open() } }
                        ActionButton {
                            visible: dialog.settings.canUndoImport
                            text: "Undo import"
                            onClicked: dialog.confirm("Undo import", "")
                        }
                    }
                    RowLayout {
                        visible: dialog.section === "General"
                        ActionButton { text: "Restore last good settings"; onClicked: dialog.confirm("Restore", "") }
                        ActionButton { text: "Reset all…"; onClicked: dialog.confirm("Reset", "") }
                    }
                    RowLayout {
                        ActionButton {
                            readonly property string group: dialog.filter === "Pen buttons" ? dialog.filter : dialog.section
                            text: "Reset " + group + "…"
                            onClicked: dialog.confirm("Reset", group)
                        }
                        ActionButton {
                            visible: dialog.section === "Appearance"
                            text: "Reset layout…"
                            onClicked: dialog.confirm("Reset", "Layout")
                        }
                    }
                }
            }
        }
        RowLayout {
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: dialog.settings.error || dialog.notice || (dialog.settings.safeMode ? "Safe mode" : "")
                Accessible.role: Accessible.StaticText
            }
            ActionButton {
                text: "Retry"
                visible: !!dialog.settings.error
                onClicked: dialog.settings.retry()
            }
            ActionButton {
                id: closeButton
                objectName: "settingsDone"
                text: "Done"
                horizontalPadding: 20
                highlighted: true
                onClicked: dialog.close()
            }
        }
    }
    Files.ColorDialog {
        id: picker
        property string field
        onAccepted: dialog.settings.setValue(field, selectedColor.toString())
    }
    Files.FileDialog {
        id: input
        title: "Import settings or theme"
        nameFilters: ["JSON files (*.json)"]
        onAccepted: if (dialog.settings.previewImport(selectedFile)) transfer.open()
    }
    Files.FileDialog {
        id: output
        property string theme
        title: theme ? "Export theme" : "Export settings"
        fileMode: Files.FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: ["JSON files (*.json)"]
        onAccepted: {
            const ok = theme ? dialog.settings.exportTheme(selectedFile, theme) : dialog.settings.exportSettings(selectedFile)
            if (ok) dialog.status("Exported")
        }
    }
    FolioDialog {
        id: transfer
        title: "Import settings"
        width: Math.min(440, dialog.width - 30)
        height: Math.min(480, dialog.height - 10)
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: conflict.currentIndex = 0
        onAccepted: {
            const selected = []
            for (let i = 0; i < groups.count; ++i)
                if (groups.itemAt(i).checked) selected.push(groups.itemAt(i).text)
            if (dialog.settings.applyImport(selected, ["copy", "keep", "replace"][conflict.currentIndex]))
                dialog.status(dialog.settings.previewing ? "Review the new layout" : "Imported")
        }
        contentItem: ScrollView {
            id: groupScroll
            contentWidth: availableWidth
            clip: true
            ColumnLayout {
                width: groupScroll.availableWidth - 12
                Repeater {
                    id: groups
                    model: dialog.settings.importGroups
                    delegate: CheckBox {
                        required property string modelData
                        text: modelData
                        checked: modelData !== "Calibration" && modelData !== "Pen buttons"
                    }
                }
                Label {
                    text: "Conflicts  " + dialog.settings.importConflicts.join(", ")
                    visible: !!dialog.settings.importConflicts.length
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                }
                FolioMenu.Choice {
                    id: conflict
                    Accessible.name: "Conflict resolution"
                    model: ["Copy duplicate themes", "Keep existing", "Replace existing"]
                    Layout.fillWidth: true
                }
            }
        }
    }
    FolioDialog {
        id: confirmation
        property string actionName
        property string subject
        title: actionName + (subject ? " " + subject : "") + "?"
        width: Math.min(420, dialog.width - 24)
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label {
            wrapMode: Text.Wrap
            text: "Your documents, drafts and backup locations will be kept."
        }
        onAccepted: {
            if (actionName === "Reset") dialog.settings.reset(subject)
            else if (actionName === "Restore") dialog.settings.restore()
            else if (actionName === "Undo import") dialog.settings.undoImport()
            else dialog.settings.deleteTheme(subject)
        }
    }
}
