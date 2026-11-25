import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: titleBar

    required property Window window
    property string caption: titleBar.window.title
    default property alias center: middle.data

    readonly property Item minimizeButton: minimizeCaption
    readonly property Item maximizeButton: maximizeCaption
    readonly property Item closeButton: closeCaption
    readonly property real middleWidth: Math.max(0, width - 2 * Math.max(lead.width, captions.width) - 2 * Theme.space.lg)

    implicitHeight: Theme.size.titleBar

    Row {
        id: lead

        anchors.left: parent.left
        anchors.leftMargin: Theme.space.md + Theme.space.xxs
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space.sm

        Logo {
            anchors.verticalCenter: parent.verticalCenter
        }

        Text {
            objectName: "windowCaption"
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, Math.max(0, captions.x - lead.x - Theme.size.logo - Theme.space.x3l))
            textFormat: Text.PlainText
            text: titleBar.caption
            elide: Text.ElideRight
            color: Theme.colors.textSecondary
            font.pixelSize: Theme.type.caption.size
            font.weight: Font.DemiBold
        }
    }

    Item {
        id: middle

        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        width: titleBar.middleWidth
        height: parent.height
    }

    Row {
        id: captions

        anchors.right: parent.right
        anchors.top: parent.top
        height: parent.height

        CaptionButton {
            id: minimizeCaption
            glyph: "\uE921"
            description: qsTr("Minimize")
            onClicked: titleBar.window.showMinimized()
        }

        CaptionButton {
            id: maximizeCaption
            glyph: titleBar.window.visibility === Window.Maximized ? "\uE923" : "\uE922"
            description: titleBar.window.visibility === Window.Maximized ? qsTr("Restore") : qsTr("Maximize")
            onClicked: {
                if (titleBar.window.visibility === Window.Maximized)
                    titleBar.window.showNormal()
                else
                    titleBar.window.showMaximized()
            }
        }

        CaptionButton {
            id: closeCaption
            glyph: "\uE8BB"
            destructive: true
            description: qsTr("Close")
            onClicked: titleBar.window.close()
        }
    }
}
