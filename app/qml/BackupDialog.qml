pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Dialogs as Files

FolioDialog {
    id: dialog
    required property Workspace workspace
    property var info: ({})
    property string destination: ""
    signal openRequested(string path)
    objectName: "backupDialog"
    title: "Storage and recovery"
    width: Math.min(640, parent.width - 48)
    height: Math.min(670, parent.height - 24)
    standardButtons: Dialog.Close

    function save() {
        workspace.configure({
            destination: destination, enabled: automatic.checked,
            hours: interval.value, historyMiB: limit.value,
            daily: daily.value, weekly: weekly.value, monthly: monthly.value
        })
        info = workspace.details()
    }

    onAboutToShow: {
        const prefs = workspace.preferences
        destination = prefs.destination || ""
        automatic.checked = !!prefs.enabled
        interval.value = prefs.hours ?? 24
        limit.value = prefs.historyMiB ?? 2048
        daily.value = prefs.daily ?? 7
        weekly.value = prefs.weekly ?? 4
        monthly.value = prefs.monthly ?? 3
        info = workspace.details()
    }
    Connections {
        target: dialog.workspace
        function onStatusChanged() {
            if (dialog.visible && !dialog.workspace.backingUp) dialog.info = dialog.workspace.details()
        }
        function onRestored(path) {
            dialog.close()
            if (path.toLowerCase().endsWith(".folio")) dialog.openRequested(path)
            else Qt.openUrlExternally(dialog.workspace.location(path))
        }
    }

    component Heading: Label {
        font.weight: Font.Bold
        font.pixelSize: 16
        Layout.topMargin: 8
    }
    component Note: Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        color: palette.dark
    }
    component Count: SpinBox {
        editable: true
        from: 1
        to: 100
        onValueModified: dialog.save()
    }
    contentItem: ScrollView {
        id: scroll
        clip: true
        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ColumnLayout {
            width: scroll.availableWidth - 16
            spacing: 8
            Heading { text: "Default save folder" }
            RowLayout {
                Note { text: dialog.workspace.localPath(dialog.workspace.defaultFolder) || "Choose a folder" }
                ActionButton { text: "Choose…"; onClicked: defaultFolder.open() }
            }

            Heading { text: "Local version history" }
            Note {
                text: (dialog.info.history || "") + " · " + (dialog.info.used || "0 B") +
                      "\nEvery 15 minutes after changes. All versions for 7 days, then one per day for 30 days in total."
            }
            RowLayout {
                Label { text: "Space limit (MiB)" }
                Count { id: limit; to: 1000000; Accessible.name: "Local history limit in MiB" }
            }
            RowLayout {
                ComboBox {
                    id: version
                    model: dialog.info.versions || []
                    textRole: "label"
                    valueRole: "path"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 100
                    Layout.preferredWidth: 220
                    displayText: count ? currentText : "No versions for this document"
                    enabled: count > 0
                    Accessible.name: "Local version"
                }
                ActionButton {
                    text: "View"
                    enabled: version.count > 0
                    onClicked: preview.open()
                }
                ActionButton {
                    text: "Restore a copy…"
                    enabled: version.count > 0
                    onClicked: restore.choose(version.currentValue, "")
                }
            }

            Heading { text: "Backups" }
            Note {
                text: "Includes pinned folders, recent documents, favorites, drafts and local history." +
                      " Backups can contain deleted material and replays. Keep them private."
            }
            RowLayout {
                Note { text: dialog.destination || "Choose a backup folder" }
                ActionButton { text: "Choose…"; onClicked: backupFolder.open() }
            }
            RowLayout {
                CheckBox {
                    id: automatic
                    text: "Back up every"
                    enabled: !!dialog.destination
                    onToggled: dialog.save()
                }
                Count { id: interval; to: 8760; Accessible.name: "Backup interval in hours" }
                Label { text: "hours" }
                Item { Layout.fillWidth: true }
                ActionButton {
                    text: "Back up now"
                    enabled: !!dialog.destination && !dialog.workspace.backingUp
                    highlighted: true
                    onClicked: dialog.workspace.backup()
                }
            }
            GridLayout {
                columns: 3
                Label { text: "Daily copies" }
                Label { text: "Weekly copies" }
                Label { text: "Monthly copies" }
                Count { id: daily; Accessible.name: "Daily copies" }
                Count { id: weekly; from: 0; Accessible.name: "Weekly copies" }
                Count { id: monthly; from: 0; Accessible.name: "Monthly copies" }
            }
            Note {
                text: "Last verified " + (dialog.info.last || "Never") + " · " + (dialog.info.size || "0 B") +
                      (dialog.workspace.status ? "\n" + dialog.workspace.status : "")
            }
            Heading { text: "Restore from backup" }
            ComboBox {
                id: point
                Layout.fillWidth: true
                model: dialog.info.points || []
                textRole: "label"
                valueRole: "path"
                displayText: count ? currentText : "No backups in this location"
                enabled: count > 0
                Accessible.name: "Backup date"
            }
            RowLayout {
                ComboBox {
                    id: entry
                    Layout.fillWidth: true
                    Layout.minimumWidth: 100
                    Layout.preferredWidth: 250
                    model: point.currentValue ? ["Entire backup"].concat(dialog.workspace.contents(point.currentValue)) : []
                    enabled: count > 0
                    Accessible.name: "Restore all or select a document"
                    ToolTip.visible: hovered && currentIndex > 0
                    ToolTip.text: currentText
                }
                ActionButton {
                    text: "Restore a copy…"
                    enabled: point.count > 0 && !dialog.workspace.backingUp
                    onClicked: restore.choose(point.currentValue, entry.currentIndex > 0 ? entry.currentText : "")
                }
            }
        }
    }
    FolioDialog {
        id: preview
        parent: Overlay.overlay
        width: Math.min(600, parent.width - 64)
        height: parent.height - 48
        title: "Version · " + version.currentText
        standardButtons: Dialog.Close
        contentItem: Loader {
            active: preview.visible
            sourceComponent: ColumnLayout {
                WritingSheet {
                    id: reader
                    visible: false
                    enabled: false
                    Component.onCompleted: openDocument(version.currentValue)
                }
                Item {
                    Layout.fillHeight: true
                    Layout.fillWidth: true
                    visible: !reader.error
                    PagePreview {
                        anchors.centerIn: parent
                        source: reader
                        index: pageNumber.value - 1
                        readonly property size paper: reader.filePath ? reader.pageSize(index) : Qt.size(1, 1)
                        readonly property real ratio: paper.height ? paper.width / paper.height : 1
                        width: Math.min(parent.width, parent.height * ratio)
                        height: width / ratio
                    }
                }
                Note { visible: !!reader.error; text: reader.error }
                RowLayout {
                    Label { text: "Page" }
                    SpinBox {
                        id: pageNumber
                        from: 1
                        to: reader.pageCount
                        editable: true
                        Accessible.name: "Version page"
                    }
                    Label { text: "of " + reader.pageCount }
                    Item { Layout.fillWidth: true }
                    ActionButton {
                        text: "Restore a copy…"
                        onClicked: { preview.close(); restore.choose(version.currentValue, "") }
                    }
                }
            }
        }
    }
    Files.FolderDialog {
        id: defaultFolder
        title: "Choose default save folder"
        onAccepted: dialog.workspace.defaultFolder = selectedFolder
    }
    Files.FolderDialog {
        id: backupFolder
        title: "Choose backup location"
        onAccepted: {
            dialog.destination = dialog.workspace.localPath(selectedFolder)
            dialog.save()
        }
    }
    Files.FolderDialog {
        id: restore
        property string snapshot
        property string selectedEntry
        function choose(point, document) {
            snapshot = point
            selectedEntry = document
            open()
        }
        title: "Restore to a new copy in this folder"
        onAccepted: dialog.workspace.restore(snapshot, selectedEntry, selectedFolder)
    }
}
