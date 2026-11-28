import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls
import GameScrcpy.App

T.Pane {
    id: bar

    readonly property var bisect: ExtensionHost.bisect
    readonly property string outcome: bar.bisect.outcome ?? ""
    readonly property bool answering: bar.outcome === "running" || bar.outcome === "interrupted"
    readonly property string heading: {
        switch (bar.outcome) {
        case "found":
            return qsTr("%1 causes the problem").arg(bar.bisect.found?.name ?? "")
        case "notExtensions":
            return qsTr("The problem happens without extensions too")
        case "interrupted":
            return qsTr("The last run ended before you answered")
        default:
            return qsTr("Finding the extension behind a problem · step %1 / %2")
                .arg(bar.bisect.step ?? 1).arg(bar.bisect.steps ?? 1)
        }
    }
    readonly property string message: {
        const separator = qsTr(", ", "list separator")
        switch (bar.outcome) {
        case "found": {
            const needs = bar.bisect.found?.needs ?? []
            return needs.length > 0
                    ? qsTr("It needs %1, which may be the cause instead. Turn it off, or keep it on and tell its author.")
                      .arg(needs.join(separator))
                    : qsTr("Turn it off, or keep it on and tell its author.")
        }
        case "notExtensions":
            return qsTr("No extension is behind it. Select Done to load your extensions again.")
        case "interrupted": {
            const loaded = bar.bisect.loaded ?? []
            const question = loaded.length === 0
                    ? qsTr("No extension is loaded now. Does the problem still happen?")
                    : qsTr("Loaded now: %1. Does the problem still happen?").arg(loaded.join(separator))
            return qsTr("GameScrcpy stopped before you answered, so nothing was counted. %1").arg(question)
        }
        default: {
            const loaded = bar.bisect.loaded ?? []
            return loaded.length === 0
                    ? qsTr("No extension is loaded now. Does the problem still happen?")
                    : qsTr("Loaded now: %1. Does the problem still happen?").arg(loaded.join(separator))
        }
        }
    }

    visible: bar.bisect.active === true
    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)
    horizontalPadding: Theme.size.bannerPaddingH
    verticalPadding: Theme.size.bannerPaddingV

    Accessible.role: Accessible.AlertMessage
    Accessible.name: bar.heading
    Accessible.description: bar.message

    background: PopupSurface {
        Rectangle {
            anchors.fill: parent
            radius: Theme.radius.lg
            color: bar.outcome === "found" || bar.answering ? Theme.glass.bannerWarn : Theme.glass.bannerInfo
        }
    }

    contentItem: RowLayout {
        spacing: Theme.space.sm + Theme.space.xxs

        Icon {
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: Theme.space.xxs
            name: bar.outcome === "found" ? "alert" : bar.outcome === "notExtensions" ? "info" : "search"
            color: bar.outcome === "notExtensions" ? Theme.colors.infoText : Theme.colors.warningText
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.space.xxs

            Text {
                objectName: "bisectHeading"
                Layout.fillWidth: true
                textFormat: Text.PlainText
                text: bar.heading
                color: Theme.colors.textPrimary
                font: Theme.type.strong13.font
                wrapMode: Text.Wrap
            }

            Text {
                objectName: "bisectMessage"
                Layout.fillWidth: true
                textFormat: Text.PlainText
                text: bar.message
                color: Theme.colors.textSecondary
                font: Theme.type.small.font
                wrapMode: Text.Wrap
            }
        }

        Button {
            objectName: "bisectStill"
            visible: bar.answering
            small: true
            text: qsTr("Still happens")
            onClicked: ExtensionHost.answerBisect(true)
        }

        Button {
            objectName: "bisectGone"
            visible: bar.answering
            small: true
            text: qsTr("Gone")
            onClicked: ExtensionHost.answerBisect(false)
        }

        Button {
            objectName: "bisectStop"
            visible: bar.answering
            small: true
            tone: "ghost"
            text: qsTr("Stop")
            onClicked: ExtensionHost.stopBisect()
        }

        Button {
            visible: bar.outcome === "found"
            small: true
            tone: "primary"
            text: qsTr("Turn it off")
            onClicked: ExtensionHost.concludeBisect(true)
        }

        Button {
            visible: bar.outcome === "found"
            small: true
            tone: "ghost"
            text: qsTr("Keep it on")
            onClicked: ExtensionHost.concludeBisect(false)
        }

        Button {
            visible: bar.outcome === "notExtensions"
            small: true
            tone: "primary"
            text: qsTr("Done")
            onClicked: ExtensionHost.concludeBisect(false)
        }
    }
}
