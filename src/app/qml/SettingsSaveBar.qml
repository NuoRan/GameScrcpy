import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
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
    horizontalPadding: Theme.size.bannerPaddingH
    verticalPadding: Theme.size.bannerPaddingV

    Accessible.role: Accessible.AlertMessage
    Accessible.name: bar.message

    background: PopupSurface {
        Rectangle {
            anchors.fill: parent
            radius: Theme.radius.lg
            color: Theme.glass.bannerWarn
        }
    }

    contentItem: RowLayout {
        spacing: Theme.space.sm + Theme.space.xxs

        Icon {
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: Theme.space.xxs
            name: "alert"
            color: Theme.colors.warningText
        }

        Text {
            objectName: "message"
            Layout.fillWidth: true
            textFormat: Text.PlainText
            text: bar.message
            color: Theme.colors.textPrimary
            font: Theme.type.strong13.font
            wrapMode: Text.Wrap
        }

        Button {
            objectName: "retry"
            small: true
            tone: "primary"
            text: qsTr("Try again")
            onClicked: AppSettings.retrySave()
        }
    }
}
