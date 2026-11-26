pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls

T.Popup {
    id: dialog

    property var store: null

    signal quitRequested()
    signal accepted()
    signal rejected()

    function maybeOpen() {
        if (dialog.store !== null && dialog.store.disclaimerShown !== true) {
            agree.checkState = Qt.Unchecked
            dialog.open()
        }
    }

    function accept() {
        if (!agree.checked)
            return
        if (dialog.store !== null)
            dialog.store.markDisclaimerShown()
        dialog.close()
        dialog.accepted()
    }

    function reject() {
        dialog.close()
        dialog.rejected()
        dialog.quitRequested()
    }

    objectName: "disclaimerDialog"
    parent: T.Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(Theme.size.guideWidth, (dialog.parent?.width ?? Theme.size.guideWidth) - 2 * Theme.space.x4)
    height: Math.min(Theme.size.guideHeight, (dialog.parent?.height ?? Theme.size.guideHeight) - 2 * Theme.space.x4)
    modal: true
    focus: true
    padding: 0
    closePolicy: T.Popup.NoAutoClose
    onVisibleChanged: {
        if (dialog.visible)
            ModalStack.hold(dialog)
        else
            ModalStack.release(dialog)
    }

    background: GlassPanel {
        level: GlassPanel.Thick
        radius: Theme.radius.guide
    }

    T.Overlay.modal: Rectangle {
        color: Theme.colors.scrim
    }

    enter: Transition {
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: Theme.motion.snappy
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Theme.motion.standard
        }
    }

    contentItem: Item {
        id: frame

        focus: true
        clip: true
        Keys.onReturnPressed: dialog.accept()
        Keys.onEnterPressed: dialog.accept()

        Rectangle {
            id: art

            width: Theme.size.guideArt
            height: frame.height
            topLeftRadius: Theme.radius.guide
            bottomLeftRadius: Theme.radius.guide
            color: Theme.glass.well

            Tile {
                anchors.centerIn: parent
                huge: true
                tone: "accent"
                iconName: "shield"
            }
        }

        Column {
            id: body

            anchors.left: art.right
            anchors.right: parent.right
            anchors.leftMargin: Theme.size.guidePad
            anchors.rightMargin: Theme.size.guidePad
            y: Theme.size.guidePad
            spacing: Theme.space.md

            Text {
                objectName: "disclaimerTitle"
                width: parent.width
                textFormat: Text.PlainText
                text: qsTr("Before you use GameScrcpy")
                color: Theme.colors.textPrimary
                font: Theme.type.title.font
                wrapMode: Text.Wrap
                Accessible.role: Accessible.Heading
            }

            Column {
                width: parent.width
                topPadding: Theme.space.sm - Theme.space.xxs
                spacing: Theme.space.sm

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

                    delegate: Text {
                        required property string modelData

                        width: body.width
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        text: modelData
                        color: Theme.colors.textSecondary
                        font: Theme.type.terms.font
                        lineHeight: Theme.type.terms.lineHeight
                        lineHeightMode: Text.FixedHeight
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

        Item {
            anchors.left: body.left
            anchors.right: body.right
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.space.xxl
            height: Theme.size.button

            Row {
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm - Theme.space.xxs

                Repeater {
                    model: 4

                    delegate: Rectangle {
                        required property int index

                        anchors.verticalCenter: parent.verticalCenter
                        width: index === 1 ? Theme.size.tourDotActive : Theme.size.tourDot
                        height: Theme.size.tourDot
                        radius: height / 2
                        color: index === 1 ? Theme.colors.accent : Theme.colors.strokeStrong
                    }
                }
            }

            Row {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Button {
                    objectName: "reject"
                    tone: "ghost"
                    text: qsTr("Quit")
                    onClicked: dialog.reject()
                }

                Button {
                    objectName: "accept"
                    tone: "primary"
                    enabled: agree.checked
                    text: qsTr("Agree and continue")
                    onClicked: dialog.accept()
                }
            }
        }
    }
}
