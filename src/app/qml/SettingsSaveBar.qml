import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

T.Pane {
    id: bar

    objectName: "settingsSaveBar"

    readonly property string reason: AppSettings.saveProblem
    readonly property string message: qsTr("Settings could not be saved: %1. Changes will be lost when GameScrcpy closes.")
                                      .arg(bar.reason)

    visible: bar.reason !== ""
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)
    padding: Theme.space.lg
    leftPadding: Theme.space.md + Theme.size.toastBar + Theme.space.md

    Accessible.role: Accessible.AlertMessage
    Accessible.name: bar.message

    background: Rectangle {
        id: face

        radius: Theme.radius.xl
        color: Theme.colors.bgOverlay
        border.width: Theme.size.stroke
        border.color: Theme.colors.strokeSubtle

        Rectangle {
            x: Theme.space.md
            y: Theme.space.md
            width: Theme.size.toastBar
            height: face.height - 2 * Theme.space.md
            radius: width / 2
            color: Theme.colors.warning
        }
    }

    contentItem: RowLayout {
        spacing: Theme.space.md

        Text {
            objectName: "message"
            Layout.fillWidth: true
            textFormat: Text.PlainText
            text: bar.message
            color: Theme.colors.textPrimary
            font.pixelSize: Theme.type.body.size
            font.weight: Font.Medium
            wrapMode: Text.Wrap
        }

        Button {
            objectName: "retry"
            tone: "primary"
            text: qsTr("Try again")
            onClicked: AppSettings.retrySave()
        }
    }
}
