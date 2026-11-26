import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.Pane {
    id: control

    property string tone: "info"
    property string iconName: {
        switch (tone) {
        case "warn":
            return "alert"
        case "bad":
            return "xc"
        case "ok":
            return "okc"
        case "plain":
            return ""
        default:
            return "info"
        }
    }
    property string title
    property string detail
    property string technicalDetail
    property bool detailsShown: false
    property bool copiedDetails: false
    property string actionText
    property bool actionEnabled: true
    property bool compact: false
    default property alias actions: actionRow.data

    readonly property bool hasTechnicalDetail: technicalDetail !== ""

    readonly property color toneText: {
        switch (tone) {
        case "warn":
            return Theme.colors.warningText
        case "bad":
            return Theme.colors.dangerText
        case "ok":
            return Theme.colors.successText
        case "plain":
            return Theme.colors.textPrimary
        default:
            return Theme.colors.infoText
        }
    }
    readonly property color tint: {
        switch (tone) {
        case "warn":
            return Theme.glass.bannerWarn
        case "bad":
            return Theme.glass.bannerBad
        case "info":
            return Theme.glass.bannerInfo
        default:
            return "transparent"
        }
    }

    signal actionTriggered()

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)
    horizontalPadding: Theme.size.bannerPaddingH
    verticalPadding: Theme.size.bannerPaddingV

    Accessible.role: Accessible.AlertMessage
    Accessible.name: title
    Accessible.description: detail

    background: GlassPanel {
        level: GlassPanel.Card
        radius: Theme.radius.lg
        glinted: false
        tintOverride: control.tint
    }

    contentItem: RowLayout {
        spacing: Theme.space.md - Theme.space.xxs

        Icon {
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: Theme.space.xxs
            visible: control.iconName !== ""
            name: control.iconName
            color: control.toneText
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            spacing: Theme.space.xxs

            Text {
                Layout.fillWidth: true
                topPadding: Theme.type.strong13Line.above
                bottomPadding: Theme.type.strong13Line.below
                textFormat: Text.PlainText
                text: control.title
                color: Theme.colors.textPrimary
                font: Theme.type.strong13Line.font
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.type.strong13Line.lineHeight
                wrapMode: Text.Wrap
            }

            Text {
                Layout.fillWidth: true
                visible: control.detail !== ""
                topPadding: Theme.type.smallLine.above
                bottomPadding: Theme.type.smallLine.below
                textFormat: Text.PlainText
                text: control.detail
                color: Theme.colors.textSecondary
                font: Theme.type.smallLine.font
                lineHeightMode: Text.FixedHeight
                lineHeight: Theme.type.smallLine.lineHeight
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Theme.space.xs
                visible: control.hasTechnicalDetail
                spacing: Theme.space.xs

                Button {
                    objectName: "details"

                    tone: "ghost"
                    tiny: true
                    text: control.detailsShown ? qsTr("Hide details") : qsTr("Details")
                    onClicked: {
                        control.detailsShown = !control.detailsShown
                        control.copiedDetails = false
                    }
                }

                Button {
                    objectName: "copyDetails"

                    tone: "ghost"
                    tiny: true
                    iconName: control.copiedDetails ? "check" : "copy"
                    text: control.copiedDetails ? qsTr("Copied") : qsTr("Copy")
                    onClicked: {
                        detailClipboard.text = control.technicalDetail
                        detailClipboard.selectAll()
                        detailClipboard.copy()
                        detailClipboard.deselect()
                        control.copiedDetails = true
                    }
                }

                Item {
                    Layout.fillWidth: true
                }
            }

            Text {
                Layout.fillWidth: true
                visible: control.hasTechnicalDetail && control.detailsShown
                textFormat: Text.PlainText
                text: control.technicalDetail
                color: Theme.colors.textTertiary
                font: Theme.type.monoSmall.font
                wrapMode: Text.Wrap
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
        }

        Row {
            id: actionRow

            Layout.alignment: Qt.AlignTop
            spacing: Theme.space.xs + Theme.space.xxs

            Button {
                objectName: "action"
                visible: control.actionText !== ""
                enabled: control.actionEnabled
                small: !control.compact
                tiny: control.compact
                text: control.actionText
                onClicked: control.actionTriggered()
            }
        }
    }

    TextEdit {
        id: detailClipboard

        visible: false
        textFormat: TextEdit.PlainText
    }
}
