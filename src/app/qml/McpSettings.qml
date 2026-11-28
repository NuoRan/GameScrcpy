pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Column {
    id: mcp

    property bool copied: false
    property string skillNote: ""

    width: parent ? parent.width : implicitWidth
    spacing: Theme.space.md

    SettingCard {
        objectName: "mcpConnectionCard"
        title: qsTr("Connection")
        iconName: "plug"
        tone: "violet"

        SwitchSetting {
            id: allowed

            objectName: "mcpEnabled"
            path: "mcp.enabled"
            fact: McpServer.problem !== "" ? McpServer.problem
                  : McpServer.connected.length > 0 ? qsTr("Connected now: %1").arg(McpServer.connected.join(qsTr(", ", "list separator")))
                  : ""
        }

        SwitchSetting {
            objectName: "mcpNotice"
            path: "notifications.mcp"
        }

        SegmentsSetting {
            objectName: "mcpApproval"
            path: "mcp.approval"
            labels: ({ run: qsTr("Until GameScrcpy closes"), ask: qsTr("Ask each time") })
        }
    }

    SettingCard {
        objectName: "mcpClientsCard"
        custom: true
        visible: built && !SettingsCatalog.searching && allowed.visible
        title: McpServer.approvalLastsRun ? qsTr("Approved until GameScrcpy closes") : qsTr("Approved clients")
        iconName: "shield"
        tone: "slate"

        SettingsRow {
            objectName: "mcpClients"
            width: parent ? parent.width : implicitWidth
            visible: McpServer.approvedClients.length === 0
            title: qsTr("None yet")
        }

        Repeater {
            model: McpServer.approvedClients

            delegate: SettingsRow {
                id: client

                required property var modelData
                required property int index

                objectName: "mcpClient"
                width: parent ? parent.width : implicitWidth
                divider: client.index > 0
                title: client.modelData.client ?? ""
                note: qsTr("Approved %1").arg(Qt.formatDateTime(new Date(client.modelData.milliseconds ?? 0),
                                                                   "MM-dd hh:mm"))

                Button {
                    objectName: "mcpRevoke"
                    tone: "ghost"
                    tiny: true
                    iconName: "unlink"
                    text: qsTr("Take back")
                    Accessible.description: client.modelData.client ?? ""
                    onClicked: McpServer.revoke(client.modelData.client ?? "")
                }
            }
        }

        Repeater {
            model: McpServer.allowedNow

            delegate: SettingsRow {
                id: grant

                required property var modelData

                objectName: "mcpAllowedNow"
                width: parent ? parent.width : implicitWidth
                divider: true
                title: grant.modelData.kind === "tool"
                       ? qsTr("%1 · uses %2").arg(grant.modelData.client).arg(grant.modelData.what)
                       : qsTr("%1 · runs scripts on %2").arg(grant.modelData.client).arg(grant.modelData.what)
                note: qsTr("Without asking, until GameScrcpy closes")

                Button {
                    objectName: "mcpEndAllowed"
                    tone: "ghost"
                    tiny: true
                    iconName: "unlink"
                    text: qsTr("Take back")
                    Accessible.description: grant.modelData.client
                    onClicked: McpServer.endAllowed(grant.modelData.client, grant.modelData.key)
                }
            }
        }
    }

    SettingCard {
        objectName: "mcpConfigurationCard"
        custom: true
        visible: built && !SettingsCatalog.searching && allowed.visible
        title: qsTr("Client configuration")
        note: mcp.copied ? qsTr("Copied. Paste it into the AI client's MCP settings.") : ""
        iconName: "code"
        tone: "teal"

        Item {
            objectName: "mcpConfiguration"
            width: parent ? parent.width : implicitWidth
            height: configBox.height + Theme.space.lg

            Rectangle {
                id: configBox

                x: Theme.size.settingRowPaddingH
                width: parent.width - 2 * x
                height: Math.max(configText.implicitHeight + 2 * Theme.space.md, copyButton.height + 2 * Theme.space.sm)
                radius: Theme.radius.thumb
                clip: true
                color: Theme.glass.codeBg

                TextEdit {
                    id: configText

                    x: Theme.space.md + Theme.space.xxs
                    anchors.verticalCenter: parent.verticalCenter
                    width: copyButton.x - x - Theme.space.sm
                    readOnly: true
                    selectByMouse: true
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.NoWrap
                    text: McpServer.configuration().replace(/\s*\n\s*/g, " ")
                    color: Theme.colors.textSecondary
                    selectionColor: Theme.colors.accentLine
                    selectedTextColor: Theme.colors.textPrimary
                    font: Theme.type.codeBox.font
                }

                Button {
                    id: copyButton

                    objectName: "mcpCopy"
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.space.sm
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    iconName: "copy"
                    text: qsTr("Copy")
                    onClicked: mcp.copied = McpServer.copyConfiguration()
                }
            }
        }

        SettingsRow {
            objectName: "mcpSkill"
            width: parent ? parent.width : implicitWidth
            divider: true
            title: qsTr("Skill for AI coding apps")
            description: qsTr("A short guide for Cursor and Claude Code.")
            note: mcp.skillNote

            Button {
                objectName: "mcpInstallSkill"
                tiny: true
                iconName: "import"
                text: qsTr("Install")
                onClicked: mcp.skillNote = McpServer.installSkill()
            }

            Button {
                objectName: "mcpCopySkill"
                tiny: true
                tone: "ghost"
                iconName: "copy"
                text: qsTr("Copy")
                onClicked: mcp.skillNote = McpServer.copySkill()
                                           ? qsTr("Copied. Paste it into your AI app's skills.") : ""
            }
        }
    }
}
