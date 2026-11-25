pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls

Dialog {
    id: dialog

    property var store: null

    signal quitRequested()

    objectName: "disclaimerDialog"
    iconName: "shield"
    tone: "orange"
    title: qsTr("Before you use GameScrcpy")
    acceptText: qsTr("Agree and continue")
    acceptEnabled: agree.checked
    rejectText: qsTr("Quit")
    closePolicy: T.Popup.NoAutoClose

    function maybeOpen() {
        if (dialog.store !== null && dialog.store.disclaimerShown !== true) {
            agree.checkState = Qt.Unchecked
            dialog.open()
        }
    }

    onAccepted: {
        if (dialog.store !== null)
            dialog.store.markDisclaimerShown()
    }
    onRejected: dialog.quitRequested()

    Column {
        id: body

        width: parent.width
        spacing: Theme.space.md

        Repeater {
            objectName: "terms"
            model: [
                qsTr("GameScrcpy is free, open-source software, provided as is and without warranty of any kind."),
                qsTr("You are responsible for how you use it. Some games and apps forbid mirroring, key mapping, "
                     + "automation or modified input in their terms, and using GameScrcpy with them can get your "
                     + "account restricted or banned. Check the rules of what you play."),
                qsTr("Do not use it to cheat, to break the law, or to control a device you do not own or are not "
                     + "allowed to use. Scripts, blueprints and extensions can control your phone and read data "
                     + "such as its clipboard: only use ones you trust."),
                qsTr("To the extent the law allows, the authors are not liable for any loss or damage that comes "
                     + "from using it."),
                qsTr("GameScrcpy runs on your computer and does not send your data anywhere unless you turn on a "
                     + "feature that does, such as the AI assistant, which sends what you ask to the service you "
                     + "set up.")
            ]

            delegate: Row {
                id: line

                required property string modelData

                width: body.width
                spacing: Theme.space.sm

                Rectangle {
                    anchors.top: parent.top
                    anchors.topMargin: (Theme.type.body.lineHeight - height) / 2
                    width: Theme.size.pillDot
                    height: width
                    radius: width / 2
                    color: Theme.colors.textTertiary
                }

                Text {
                    width: parent.width - Theme.size.pillDot - Theme.space.sm
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    text: line.modelData
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.body.size
                }
            }
        }

        Checkbox {
            id: agree

            objectName: "disclaimerAgree"
            text: qsTr("I have read and agree")
            onToggled: on => checkState = on ? Qt.Checked : Qt.Unchecked
        }
    }
}
