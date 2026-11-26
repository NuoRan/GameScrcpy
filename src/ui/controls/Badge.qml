import QtQuick
import GameScrcpy.Theme

Rectangle {
    id: badge

    property string text
    property bool neutral: false

    implicitWidth: Math.max(Theme.size.badge, label.implicitWidth + 2 * Theme.size.badgePadding)
    implicitHeight: Theme.size.badge
    radius: height / 2
    color: badge.neutral ? Theme.colors.statePress : Theme.colors.accent
    Accessible.role: Accessible.StaticText
    Accessible.name: badge.text

    Text {
        id: label

        objectName: "text"
        anchors.centerIn: parent
        textFormat: Text.PlainText
        text: badge.text
        font: Theme.type.badge.font
        color: badge.neutral ? Theme.colors.textSecondary : Theme.colors.knob
    }
}
