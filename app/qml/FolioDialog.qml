pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic

Dialog {
    id: dialog
    modal: true
    anchors.centerIn: parent
    padding: 20
    onAboutToShow: {
        const primary = (standardButton(Dialog.Ok) || standardButton(Dialog.Save)) as ActionButton
        if (primary) primary.highlighted = true
    }
    header: Label {
        text: dialog.title
        font.family: Qt.platform.os === "linux" ? "serif" : "Georgia"
        font.pixelSize: 21
        wrapMode: Text.Wrap
        leftPadding: dialog.padding
        rightPadding: dialog.padding
        topPadding: dialog.padding
    }
    background: Rectangle {
        color: dialog.palette.window
        radius: 10
    }
    footer: DialogButtonBox {
        visible: count > 0
        alignment: Qt.AlignRight
        padding: 20
        topPadding: 0
        spacing: 6
        background: null
        delegate: ActionButton {
            horizontalPadding: 16
        }
    }
    Overlay.modal: Rectangle { color: Qt.alpha(dialog.palette.shadow, 0.28) }
}
