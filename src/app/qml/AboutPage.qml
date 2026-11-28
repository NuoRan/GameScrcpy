pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Column {
    id: about

    readonly property var licenses: AppInfo.licenses
    property bool licensesShown: false

    signal diagnosticsRequested()

    width: parent ? parent.width : implicitWidth
    spacing: Theme.space.md

    Card {
        objectName: "aboutCard"
        width: parent.width
        padding: Theme.size.dialogPadding

        Row {
            width: parent.width
            spacing: Theme.space.lg + Theme.space.xxs

            Logo {
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.size.aboutLogo
                height: Theme.size.aboutLogo
            }

            Column {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - Theme.size.aboutLogo - parent.spacing

                Text {
                    objectName: "aboutTitle"
                    textFormat: Text.PlainText
                    text: "GameScrcpy"
                    color: Theme.colors.textPrimary
                    font: Theme.type.title.font
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }

                Text {
                    objectName: "version"
                    width: parent.width
                    topPadding: Theme.space.xxs + Theme.space.xxs / 2
                    textFormat: Text.PlainText
                    text: AppInfo.date !== ""
                          ? qsTr("%1 (%2) · %3").arg(AppInfo.version).arg(AppInfo.revision.slice(0, 7)).arg(AppInfo.date)
                          : qsTr("%1 (%2)").arg(AppInfo.version).arg(AppInfo.revision.slice(0, 7))
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.figures
                    elide: Text.ElideRight
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                    Accessible.description: AppInfo.build

                    HoverHandler {
                        id: versionHover
                    }

                    Tooltip {
                        objectName: "buildTip"
                        text: AppInfo.build
                        wanted: versionHover.hovered
                    }
                }

                Row {
                    topPadding: Theme.space.sm + Theme.space.xxs
                    spacing: Theme.space.sm

                    Button {
                        objectName: "authorOnBilibili"
                        small: true
                        iconName: "tv"
                        text: qsTr("Author on Bilibili")
                        onClicked: Qt.openUrlExternally(AppInfo.authorUrl)
                    }

                    Button {
                        objectName: "sourceOnGitHub"
                        small: true
                        tone: "ghost"
                        iconName: "github"
                        text: qsTr("GitHub")
                        onClicked: Qt.openUrlExternally(AppInfo.sourceUrl)
                    }

                    Button {
                        objectName: "sponsor"
                        small: true
                        tone: "primary"
                        iconName: "heart"
                        text: qsTr("Sponsor")
                        onClicked: Commands.trigger("app.sponsor")
                    }
                }
            }
        }
    }

    SettingCard {
        objectName: "diagnosticsCard"
        custom: true

        SettingsRow {
            width: parent ? parent.width : implicitWidth
            title: qsTr("Author")

            Text {
                objectName: "authorName"
                textFormat: Text.PlainText
                text: "NuoRan"
                color: Theme.colors.textSecondary
                font: Theme.type.text13.font
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
        }

        SettingsRow {
            objectName: "licensesRow"
            width: parent ? parent.width : implicitWidth
            title: qsTr("Open-source licenses")

            Button {
                objectName: "licensesToggle"
                tiny: true
                tone: "ghost"
                text: about.licensesShown ? qsTr("Hide") : qsTr("View")
                Accessible.description: qsTr("Open-source licenses")
                onClicked: about.licensesShown = !about.licensesShown
            }
        }

        SettingsRow {
            width: parent ? parent.width : implicitWidth
            title: qsTr("Terms of use")

            Button {
                objectName: "termsOfUse"
                tiny: true
                tone: "ghost"
                text: qsTr("View")
                Accessible.description: qsTr("Terms of use")
                onClicked: Commands.trigger("app.help", "disclaimer")
            }
        }

        SettingsRow {
            width: parent ? parent.width : implicitWidth
            title: qsTr("Diagnostics")
            description: qsTr("Logs, settings and the newest crash report in one zip file, with personal details taken out.")

            Button {
                objectName: "exportDiagnostics"
                tiny: true
                iconName: "down"
                text: qsTr("Export…")
                enabled: !DiagnosticsBundle.exporting
                onClicked: about.diagnosticsRequested()
            }
        }
    }

    SettingCard {
        objectName: "licensesCard"
        custom: true
        visible: about.licensesShown
        title: qsTr("Open-source licenses")
        note: qsTr("%n component(s)", "", about.licenses.length)
        iconName: "code"
        tone: "teal"

        Repeater {
            model: about.licensesShown ? about.licenses : []

            delegate: LicenseRow {}
        }
    }

    component LicenseRow: Column {
        id: licenseRow

        required property var modelData
        required property int index
        property bool expanded: false

        width: parent ? parent.width : implicitWidth
        bottomPadding: expanded ? Theme.space.lg : 0

        SettingsRow {
            width: parent.width
            divider: licenseRow.index > 0
            title: licenseRow.modelData.name
            note: qsTr("%1 · %2").arg(licenseRow.modelData.version).arg(licenseRow.modelData.license)

            Button {
                objectName: "toggle"
                tone: "ghost"
                tiny: true
                text: licenseRow.expanded ? qsTr("Hide") : qsTr("Show")
                Accessible.description: licenseRow.modelData.name
                onClicked: licenseRow.expanded = !licenseRow.expanded
            }
        }

        Rectangle {
            objectName: "licenseText"
            x: Theme.size.settingRowPaddingH
            width: parent.width - 2 * x
            height: licenseText.implicitHeight + 2 * (Theme.space.sm + Theme.space.xxs)
            visible: licenseRow.expanded
            radius: Theme.radius.thumb
            color: Theme.glass.codeBg

            TextEdit {
                id: licenseText

                x: Theme.space.md + Theme.space.xxs
                y: Theme.space.sm + Theme.space.xxs
                width: parent.width - 2 * x
                readOnly: true
                selectByMouse: true
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.Wrap
                text: licenseRow.expanded ? licenseRow.modelData.text : ""
                color: Theme.colors.textSecondary
                selectionColor: Theme.colors.accentLine
                selectedTextColor: Theme.colors.textPrimary
                font: Theme.type.codeBox.font
            }
        }
    }
}
