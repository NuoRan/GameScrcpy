import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Icons

Item {
    id: chip

    property string text
    property string note
    property string iconName
    property string tone: ""
    property bool large: false
    property bool onPicture: false
    property bool leading: false
    property int count: -1

    readonly property color foreground: {
        if (chip.onPicture)
            return Theme.glass.onPictureText
        switch (chip.tone) {
        case "accent":
            return Theme.colors.accentText
        case "ok":
            return Theme.colors.successText
        case "warn":
            return Theme.colors.warningText
        case "bad":
            return Theme.colors.dangerText
        case "info":
            return Theme.colors.infoText
        }
        return Theme.colors.textSecondary
    }
    readonly property color fill: {
        if (chip.onPicture)
            return Theme.glass.onPicture
        switch (chip.tone) {
        case "accent":
            return Theme.colors.accentSubtle
        case "ok":
            return Theme.colors.successSubtle
        case "warn":
            return Theme.colors.warningSubtle
        case "bad":
            return Theme.colors.dangerSubtle
        case "info":
            return Theme.colors.infoSubtle
        }
        return Theme.glass.chip
    }

    implicitWidth: row.implicitWidth + 2 * (chip.large ? Theme.size.chipPaddingLarge : Theme.size.chipPadding)
    implicitHeight: chip.large ? Theme.size.chipLarge : Theme.size.chip
    Accessible.role: Accessible.StaticText
    Accessible.name: chip.count >= 0 ? qsTr("%1 %2").arg(chip.text).arg(chip.count) : chip.text

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: chip.fill
        border.width: chip.onPicture ? Theme.size.stroke : 0
        border.color: Theme.glass.onPictureEdge
    }

    Row {
        id: row

        x: chip.leading ? (chip.large ? Theme.size.chipPaddingLarge : Theme.size.chipPadding) : (chip.width - width) / 2
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.size.chipGap

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            visible: chip.iconName !== ""
            name: chip.iconName
            size: Theme.size.iconTiny
            color: chip.foreground
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: chip.text
            color: chip.foreground
            font: chip.large ? Theme.type.smallMedium.font : Theme.type.tinyMedium.font
        }

        Text {
            objectName: "note"
            anchors.verticalCenter: parent.verticalCenter
            visible: chip.note !== ""
            leftPadding: Theme.space.xs
            textFormat: Text.PlainText
            text: chip.note
            color: Theme.colors.textTertiary
            font: chip.large ? Theme.type.smallMedium.figures : Theme.type.tinyMedium.figures
        }

        Text {
            objectName: "count"
            anchors.verticalCenter: parent.verticalCenter
            visible: chip.count >= 0
            textFormat: Text.PlainText
            text: chip.count
            color: Theme.colors.textTertiary
            font: chip.large ? Theme.type.smallMedium.font : Theme.type.tinyMedium.font
        }
    }
}
