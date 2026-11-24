import QtQuick
import GameScrcpy.Theme

Item {
    id: titleBar

    required property Window window

    readonly property Item minimizeButton: minimizeCaption
    readonly property Item maximizeButton: maximizeCaption
    readonly property Item closeButton: closeCaption

    implicitHeight: 40

    Text {
        anchors.left: parent.left
        anchors.leftMargin: Theme.space.lg
        anchors.verticalCenter: parent.verticalCenter
        textFormat: Text.PlainText
        text: titleBar.window.title
        color: Theme.colors.textTertiary
        font.pixelSize: Theme.type.caption.size
        font.weight: Font.Medium
    }

    Row {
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
