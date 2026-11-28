pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Dialog {
    id: dialog

    property var list: []

    readonly property bool hasUpdates: dialog.list.some(entry => entry.updates === true)
    readonly property bool needsNewerHost: dialog.list.some(entry => entry.reason === "host-api-missing"
                                                                   || entry.reason === "host-api-version")
    readonly property real bodyLimit: (dialog.parent ? dialog.parent.height : 0) - 2 * Theme.space.x4
                                      - dialog.implicitHeaderHeight - dialog.implicitFooterHeight
                                      - dialog.topPadding - dialog.bottomPadding

    signal checkRequested()
    signal extensionsRequested()
    signal downloadRequested()

    function reasonText(code: string, writtenFor: string): string {
        if (code === "host-api-outdated")
            return writtenFor !== ""
                   ? qsTr("Made for GameScrcpy %1; does not work with %2").arg(writtenFor)
                         .arg(ExtensionHost.hostVersion)
                   : qsTr("Made for an older GameScrcpy")
        return writtenFor !== ""
               ? qsTr("Made for GameScrcpy %1; needs a newer GameScrcpy").arg(writtenFor)
               : qsTr("Needs a newer GameScrcpy")
    }

    objectName: "extensionCompatibility"
    iconName: "alert"
    tone: "amber"
    implicitWidth: Theme.size.noticeDialog
    title: dialog.list.length === 1
           ? qsTr("“%1” does not work with GameScrcpy %2").arg(dialog.list[0].name ?? "").arg(ExtensionHost.hostVersion)
           : qsTr("Some extensions do not work with GameScrcpy %1").arg(ExtensionHost.hostVersion)
    subtitle: qsTr("Current version %1").arg(ExtensionHost.hostVersion)
    acceptText: dialog.needsNewerHost ? qsTr("Download")
               : dialog.hasUpdates ? qsTr("Check for updates")
                                   : qsTr("Open Extensions")
    rejectText: qsTr("Close")
    alternativeText: dialog.needsNewerHost
                     ? (dialog.hasUpdates ? qsTr("Check for updates") : qsTr("Open Extensions"))
                     : (dialog.hasUpdates ? qsTr("Open Extensions") : "")
    onAccepted: {
        if (dialog.needsNewerHost)
            dialog.downloadRequested()
        else if (dialog.hasUpdates)
            dialog.checkRequested()
        else
            dialog.extensionsRequested()
    }
    onAlternativeChosen: {
        if (dialog.needsNewerHost && dialog.hasUpdates)
            dialog.checkRequested()
        else
            dialog.extensionsRequested()
    }

    Flickable {
        id: scroller

        width: dialog.availableWidth
        height: implicitHeight
        implicitHeight: Math.max(0, Math.min(body.implicitHeight, dialog.bodyLimit))
        contentWidth: width
        contentHeight: body.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: body

            width: parent.width
            spacing: Theme.space.sm + Theme.space.xxs

            Repeater {
                model: dialog.list

                delegate: Column {
                    id: entry

                    required property var modelData

                    objectName: "extensionCompatibilityRow"
                    width: parent ? parent.width : implicitWidth

                    RowLayout {
                        width: parent.width
                        spacing: Theme.space.sm

                        Text {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            text: entry.modelData.name ?? ""
                            color: Theme.colors.textPrimary
                            font: Theme.type.label.font
                            elide: Text.ElideRight
                            Accessible.role: Accessible.StaticText
                            Accessible.name: text
                        }

                        Text {
                            textFormat: Text.PlainText
                            text: entry.modelData.version ?? ""
                            color: Theme.colors.textTertiary
                            font: Theme.type.monoSmall.font
                            Accessible.role: Accessible.StaticText
                            Accessible.name: text
                        }
                    }

                    Text {
                        width: parent.width
                        textFormat: Text.PlainText
                        text: dialog.reasonText(entry.modelData.reason ?? "", entry.modelData.writtenFor ?? "")
                        color: Theme.colors.warningText
                        font: Theme.type.cap.font
                        wrapMode: Text.Wrap
                        Accessible.role: Accessible.AlertMessage
                        Accessible.name: text
                    }
                }
            }
        }
    }
}
