import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: titleBar

    required property var window
    property string caption: titleBar.window?.title ?? ""
    property bool searchShown: true
    default property alias center: middle.data

    readonly property Item minimizeButton: minimizeCaption
    readonly property Item maximizeButton: maximizeCaption
    readonly property Item closeButton: closeCaption
    readonly property real span: width - Theme.size.titleLeft
    readonly property real leadWidth: Theme.size.logo + lead.spacing + captionText.implicitWidth
    readonly property real middleWidth: Math.max(Theme.size.searchMin,
                                                 Math.min(Theme.size.searchMax,
                                                          span - leadWidth - captions.width))
    readonly property real leftTrack: {
        const space = span - middleWidth
        const share = space / 2
        if (leadWidth > share)
            return leadWidth
        if (captions.width > share)
            return Math.max(leadWidth, space - captions.width)
        return share
    }

    implicitHeight: Theme.size.titleBar

    Row {
        id: lead

        x: Theme.size.titleLeft
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space.sm + Theme.size.stroke

        Logo {
            anchors.verticalCenter: parent.verticalCenter
        }

        Text {
            id: captionText

            objectName: "windowCaption"
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, Math.max(0, middle.x - lead.x - Theme.size.logo - lead.spacing))
            textFormat: Text.PlainText
            text: titleBar.caption
            elide: Text.ElideRight
            color: Theme.colors.textSecondary
            font: Theme.type.smallStrong.font
        }
    }

    Item {
        id: middle

        visible: titleBar.searchShown
        x: Theme.size.titleLeft + titleBar.leftTrack
        anchors.verticalCenter: parent.verticalCenter
        width: titleBar.middleWidth
        height: Theme.size.searchHeight
    }

    Row {
        id: captions

        anchors.right: parent.right
        anchors.top: parent.top
        height: parent.height

        CaptionButton {
            id: minimizeCaption

            iconName: "minus"
            description: qsTr("Minimize")
            onClicked: titleBar.window.showMinimized()
        }

        CaptionButton {
            id: maximizeCaption

            iconName: "stop"
            description: titleBar.window?.visibility === Window.Maximized ? qsTr("Restore") : qsTr("Maximize")
            onClicked: {
                if (titleBar.window.visibility === Window.Maximized)
                    titleBar.window.showNormal()
                else
                    titleBar.window.showMaximized()
            }
        }

        CaptionButton {
            id: closeCaption

            iconName: "x"
            destructive: true
            description: qsTr("Close")
            onClicked: titleBar.window.close()
        }
    }
}
