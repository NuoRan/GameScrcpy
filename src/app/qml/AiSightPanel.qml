pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Column {
    id: sight

    property var context: ({})
    property var conversation: AiChats.conversation
    readonly property string phoneName: String(sight.context.phone ?? "")
    readonly property string serial: String(sight.context.serial ?? "")
    readonly property string profileId: String(sight.context.profile ?? "")
    readonly property string profileLabel: String(sight.context.profileName ?? "")
    readonly property string blueprint: String(sight.context.blueprint ?? "")
    readonly property bool hasPhone: sight.serial !== ""
    readonly property bool hasProfile: sight.profileId !== ""
    readonly property bool hasBlueprint: sight.blueprint !== ""
    readonly property var suggestions: [
        sight.hasBlueprint ? qsTr("Explain this blueprint") : "",
        sight.hasProfile ? qsTr("Check %1 for problems").arg(sight.profileLabel !== "" ? sight.profileLabel : sight.profileId) : "",
        sight.hasPhone ? qsTr("Why does a key not work?") : qsTr("Why does my phone not connect?")
    ].filter(text => text !== "")
    readonly property var writeChoices: [qsTr("Off"), qsTr("Ask first"), qsTr("Allowed")]

    signal suggestionChosen(string text)

    component Head: Text {
        width: parent ? parent.width : 0
        textFormat: Text.PlainText
        color: Theme.colors.textTertiary
        font: Theme.type.micro.font
    }

    component SightRow: Item {
        id: row

        property bool listed: true
        property string iconName
        property string title
        property string detail
        property bool watched: true

        signal toggled(bool next)

        visible: row.listed
        width: parent ? parent.width : 0
        height: Theme.size.settingCompact

        Icon {
            id: rowIcon

            anchors.verticalCenter: parent.verticalCenter
            name: row.iconName
            color: Theme.colors.textSecondary
        }

        Column {
            anchors.left: rowIcon.right
            anchors.leftMargin: Theme.space.md - Theme.space.xxs
            anchors.right: toggle.left
            anchors.rightMargin: Theme.space.sm
            anchors.verticalCenter: parent.verticalCenter

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: row.title
                elide: Text.ElideRight
                color: Theme.colors.textPrimary
                font: Theme.type.label.font
            }

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: row.detail
                elide: Text.ElideMiddle
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }
        }

        Switch {
            id: toggle

            objectName: "aiSightSwitch"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            checked: row.watched
            Accessible.name: row.title
            onToggled: on => row.toggled(on)
        }
    }

    component ScopeRow: Item {
        id: scope

        property string title
        property var choices: []
        property int chosen: 0

        signal picked(int index)

        width: parent ? parent.width : 0
        height: Theme.size.listRow

        Text {
            anchors.left: parent.left
            anchors.right: scopeButton.left
            anchors.rightMargin: Theme.space.sm
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: scope.title
            elide: Text.ElideRight
            color: Theme.colors.textPrimary
            font: Theme.type.cap.font
        }

        Button {
            id: scopeButton

            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            tiny: true
            chevron: true
            text: scope.choices[scope.chosen] ?? ""
            Accessible.name: qsTr("%1: %2").arg(scope.title).arg(text)
            onClicked: scopeMenu.openAt(scopeButton, scopeButton.width - scopeMenu.width, scopeButton.height)

            Menu {
                id: scopeMenu

                Instantiator {
                    model: scope.choices

                    delegate: MenuItem {
                        id: scopeItem

                        required property string modelData
                        required property int index

                        choice: true
                        chosen: scopeItem.index === scope.chosen
                        text: scopeItem.modelData
                        onTriggered: scope.picked(scopeItem.index)
                    }

                    onObjectAdded: (index, object) => scopeMenu.insertItem(index, object as Item)
                    onObjectRemoved: (index, object) => scopeMenu.removeItem(object as Item)
                }
            }
        }
    }

    Head {
        text: qsTr("What it can see")
    }

    SightRow {
        objectName: "aiSightDevice"
        listed: sight.hasPhone
        iconName: "phone"
        title: qsTr("Phone")
        detail: sight.phoneName !== "" ? sight.phoneName : sight.serial
        watched: sight.conversation.seesDevice
        onToggled: next => sight.conversation.seesDevice = next
    }

    SightRow {
        objectName: "aiSightProfile"
        listed: sight.hasProfile
        iconName: "layers"
        title: qsTr("Profile")
        detail: sight.profileLabel !== "" ? sight.profileLabel : sight.profileId
        watched: sight.conversation.seesProfile
        onToggled: next => sight.conversation.seesProfile = next
    }

    SightRow {
        objectName: "aiSightBlueprint"
        listed: sight.hasBlueprint
        iconName: "workflow"
        title: qsTr("Open blueprint")
        detail: sight.blueprint
        watched: sight.conversation.seesBlueprint
        onToggled: next => sight.conversation.seesBlueprint = next
    }

    SightRow {
        objectName: "aiSightLogs"
        iconName: "terminal"
        title: qsTr("Latest log")
        detail: qsTr("%n line(s)", "", 200)
        watched: sight.conversation.seesLogs
        onToggled: next => sight.conversation.seesLogs = next
    }

    Head {
        topPadding: Theme.space.lg
        text: qsTr("Suggestions")
    }

    Column {
        width: parent.width
        topPadding: Theme.space.sm
        spacing: Theme.space.sm - Theme.space.xxs

        Repeater {
            model: sight.suggestions

            delegate: Suggestion {
                required property string modelData

                width: parent ? parent.width : implicitWidth
                text: modelData
                onClicked: sight.suggestionChosen(modelData)
            }
        }
    }

    Head {
        topPadding: Theme.space.lg
        text: qsTr("Permissions")
    }

    ScopeRow {
        objectName: "aiScopeRead"
        title: qsTr("Tools that only read")
        choices: [qsTr("Off"), qsTr("Run by themselves")]
        chosen: sight.conversation.scopeRead ? 1 : 0
        onPicked: index => sight.conversation.scopeRead = index === 1
    }

    ScopeRow {
        objectName: "aiScopeWrite"
        title: qsTr("Change profiles, blueprints and settings")
        choices: sight.writeChoices
        chosen: !sight.conversation.scopeWrite ? 0 : sight.conversation.scopeAsk ? 1 : 2
        onPicked: index => {
            sight.conversation.scopeWrite = index > 0
            sight.conversation.scopeAsk = index === 1
        }
    }

    ScopeRow {
        objectName: "aiScopePhone"
        title: qsTr("Work the phone")
        choices: [qsTr("Off"), qsTr("On")]
        chosen: sight.conversation.scopePhone ? 1 : 0
        onPicked: index => sight.conversation.scopePhone = index === 1
    }

    Text {
        objectName: "aiSightNote"
        width: parent.width
        topPadding: Theme.space.md
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        text: qsTr("What is switched off is not sent. A picture of the phone is taken only when the assistant calls "
                   + "its screen tool.")
        color: Theme.colors.textTertiary
        font: Theme.type.cap.font
    }

    component Suggestion: Chip {
        id: suggestion

        signal clicked()

        large: true
        leading: true
        iconName: "sparkles"
        Accessible.role: Accessible.Button
        Accessible.onPressAction: suggestion.clicked()

        HoverHandler {
            cursorShape: Qt.PointingHandCursor
        }

        TapHandler {
            onTapped: suggestion.clicked()
        }
    }
}
