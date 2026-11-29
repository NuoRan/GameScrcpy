pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls

Dialog {
    id: dialog

    property int launches: 0
    readonly property bool asked: dialog.launches > 0

    function ask(count: int) {
        dialog.launches = count
        AppSettings.markSponsorAsked(count)
        dialog.open()
    }

    function offer() {
        dialog.launches = 0
        dialog.open()
    }

    objectName: "sponsorDialog"
    iconName: "heart"
    tone: "rose"
    implicitWidth: Theme.size.dialogWidth
    title: !dialog.asked ? qsTr("Sponsor GameScrcpy")
           : dialog.launches >= 200 ? qsTr("%1 launches. Thank you for your long support").arg(dialog.launches)
           : dialog.launches >= 100 ? qsTr("A full %1 launches. Thank you for using it").arg(dialog.launches)
           : dialog.launches >= 50 ? qsTr("%1 launches. I hope it has helped you").arg(dialog.launches)
           : qsTr("You have opened GameScrcpy %1 times").arg(dialog.launches)
    acceptText: qsTr("Sponsor")
    acceptIcon: "heart"
    rejectText: dialog.asked ? qsTr("Maybe later") : qsTr("Close")
    onAccepted: Qt.openUrlExternally(AppInfo.sponsorUrl)

    Column {
        width: parent.width
        spacing: Theme.space.sm + Theme.space.xxs

        Text {
            width: parent.width
            textFormat: Text.PlainText
            text: qsTr("Thank you for using GameScrcpy. From the start it has been built to be free and open source, but creating and maintaining it has already cost me more than ten thousand yuan in tokens, and a great deal of my time.")
            color: Theme.colors.textPrimary
            font: Theme.type.sponsor.font
            lineHeight: Theme.type.sponsor.lineHeight
            lineHeightMode: Text.FixedHeight
            wrapMode: Text.Wrap
        }

        Text {
            width: parent.width
            textFormat: Text.PlainText
            text: qsTr("So that it can be maintained for the long run, if it has been useful to you, could you give me a little support?")
            color: Theme.colors.textPrimary
            font: Theme.type.sponsor.font
            lineHeight: Theme.type.sponsor.lineHeight
            lineHeightMode: Text.FixedHeight
            wrapMode: Text.Wrap
        }

        Text {
            width: parent.width
            textFormat: Text.PlainText
            text: qsTr("If now is not a good time, that is perfectly fine.")
            color: Theme.colors.textSecondary
            font: Theme.type.sponsor.font
            lineHeight: Theme.type.sponsor.lineHeight
            lineHeightMode: Text.FixedHeight
            wrapMode: Text.Wrap
        }
    }
}
