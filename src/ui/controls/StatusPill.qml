import QtQuick
import GameScrcpy.Theme

Item {
    id: pill

    property string text
    property string tone: "idle"
    property bool onPicture: false

    readonly property color foreground: {
        if (pill.onPicture) {
            switch (pill.tone) {
            case "live":
                return Theme.glass.onPictureLive
            case "ok":
                return Theme.glass.onPictureOk
            case "warn":
                return Theme.glass.onPictureWarn
            case "bad":
                return Theme.glass.onPictureBad
            }
            return Theme.glass.onPictureText
        }
        switch (pill.tone) {
        case "live":
            return Theme.colors.accentText
        case "ok":
            return Theme.colors.successText
        case "warn":
            return Theme.colors.warningText
        case "bad":
            return Theme.colors.dangerText
        }
        return Theme.colors.textSecondary
    }
    readonly property color dot: {
        switch (pill.tone) {
        case "live":
            return Theme.colors.accent
        case "ok":
            return Theme.colors.success
        case "warn":
            return Theme.colors.warning
        case "bad":
            return Theme.colors.danger
        case "off":
            return Theme.colors.textDisabled
        }
        return Theme.colors.textTertiary
    }
    readonly property color fill: {
        if (pill.onPicture)
            return Theme.glass.onPicture
        switch (pill.tone) {
        case "live":
            return Theme.colors.accentHalo
        case "ok":
            return Theme.glass.pillOk
        case "warn":
            return Theme.glass.pillWarn
        case "bad":
            return Theme.glass.pillBad
        }
        return Theme.glass.chip
    }

    implicitWidth: row.implicitWidth + 2 * Theme.space.sm + Theme.size.stroke
    implicitHeight: Theme.size.pill
    Accessible.role: Accessible.StaticText
    Accessible.name: pill.text

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: pill.fill
        border.width: pill.onPicture ? Theme.size.stroke : 0
        border.color: Theme.glass.onPictureEdge
    }

    Row {
        id: row

        x: Theme.space.sm
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.size.pillDot

        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: Theme.size.pillDot
            height: width
            radius: width / 2
            color: pill.dot

            Rectangle {
                anchors.centerIn: parent
                visible: pill.tone === "live"
                width: parent.width + 2 * Theme.size.pillHalo
                height: width
                radius: width / 2
                color: "transparent"
                border.width: Theme.size.pillHalo
                border.color: Theme.colors.accentRing
            }
        }

        Text {
            objectName: "text"
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: pill.text
            color: pill.foreground
            font: Theme.type.tinyMedium.font
        }
    }
}
