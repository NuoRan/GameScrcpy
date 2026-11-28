pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: bar

    required property string serial
    property string name
    property string detail
    property string iconName: "phone"
    property bool shown: true
    property bool fullScreen: false
    property bool menuShown: true
    readonly property int titleHeight: Theme.size.mirrorTitle
    readonly property alias minimizeButton: minimizeCaption
    readonly property alias maximizeButton: maximizeCaption
    readonly property alias closeButton: closeCaption
    readonly property alias menuButton: moreButton
    readonly property alias captionsWidth: captions.width

    signal closeWanted()

    height: titleHeight
    opacity: shown ? 1 : 0
    visible: opacity > 0

    Behavior on opacity {
        NumberAnimation {
            duration: Theme.motion.fast
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Theme.motion.standard
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.glass.mirrorBar
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.bottom
        height: Theme.size.stroke
        color: Theme.glass.divider
    }

    CommandState {
        id: settingsCommand

        command: "device.settings"
        target: bar.serial
    }

    CommandState {
        id: mainWindowCommand

        command: "app.mainWindow"
    }

    CommandState {
        id: disconnectCommand

        command: "device.disconnect"
        target: bar.serial
    }

    Row {
        id: lead

        x: Theme.size.mirrorTitleLead
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space.sm + Theme.space.xxs

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            name: bar.iconName
            color: Theme.colors.textSecondary
        }

        Text {
            id: nameText

            objectName: "mirrorTitleName"
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, Math.max(0, moreButton.x - lead.x - Theme.space.xxl - detailText.implicitWidth))
            textFormat: Text.PlainText
            text: bar.name
            elide: Text.ElideRight
            color: Theme.colors.textPrimary
            font: Theme.type.smallStrong.font
        }

        Text {
            id: detailText

            objectName: "mirrorTitleDetail"
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, Math.max(0, moreButton.x - lead.x - nameText.width - Theme.space.xxl))
            visible: bar.detail !== ""
            textFormat: Text.PlainText
            text: bar.detail
            elide: Text.ElideRight
            color: Theme.colors.textTertiary
            font: Theme.type.cap.font
        }
    }

    ToolbarButton {
        id: moreButton

        objectName: "mirrorTitleMore"
        anchors.right: captions.left
        anchors.rightMargin: Theme.space.sm + Theme.space.xxs
        anchors.verticalCenter: parent.verticalCenter
        visible: bar.menuShown
        iconName: "dots"
        text: qsTr("This phone")
        selected: moreMenu.visible
        onClicked: moreMenu.open()

        Menu {
            id: moreMenu

            objectName: "mirrorTitleMenu"
            x: moreButton.width - width
            y: moreButton.height + Theme.space.xs

            CommandMenuItem {
                iconName: "gear"
                commandState: settingsCommand
            }
            CommandMenuItem {
                iconName: "home"
                commandState: mainWindowCommand
            }
            MenuSeparator {
            }
            CommandMenuItem {
                iconName: "x"
                danger: true
                commandState: disconnectCommand
            }
        }
    }

    Row {
        id: captions

        anchors.right: parent.right
        anchors.top: parent.top
        height: parent.height
        visible: !bar.fullScreen

        CaptionButton {
            id: minimizeCaption

            height: captions.height
            iconName: "minus"
            description: qsTr("Minimize")
            onClicked: bar.Window.window.showMinimized()
        }

        CaptionButton {
            id: maximizeCaption

            readonly property bool maximized: bar.Window.visibility === Window.Maximized

            height: captions.height
            iconName: "stop"
            description: maximized ? qsTr("Restore") : qsTr("Maximize")
            onClicked: {
                if (maximized)
                    bar.Window.window.showNormal()
                else
                    bar.Window.window.showMaximized()
            }
        }

        CaptionButton {
            id: closeCaption

            height: captions.height
            iconName: "x"
            destructive: true
            description: qsTr("Close")
            onClicked: bar.closeWanted()
        }
    }
}
