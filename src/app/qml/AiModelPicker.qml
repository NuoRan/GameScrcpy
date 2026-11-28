pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls
import GameScrcpy.App

T.AbstractButton {
    id: picker

    required property AiConversation conversation
    property real widest: Theme.size.aiModelPicker
    readonly property var chosen: picker.conversation.choice
    readonly property bool following: (picker.chosen.model ?? "") === ""
                                      || ((picker.chosen.service ?? "") !== ""
                                          && (picker.chosen.service !== AiAssistant.service
                                              || (picker.chosen.provider ?? "") !== AiAssistant.providerId))
    readonly property var current: picker.following ? AiAssistant.defaultChoice : picker.chosen
    readonly property string model: picker.current.model ?? ""
    readonly property var traits: AiAssistant.service !== "" ? AiAssistant.traits(picker.model) : ({})
    readonly property bool thinking: picker.traits.alwaysThinks === true
                                     || (picker.traits.think === true && picker.current.think === true)
    readonly property var efforts: {
        const all = picker.traits.efforts ?? []
        if (picker.traits.thinkingEffort === true && picker.current.think !== true)
            return []
        if (picker.traits.topEffortsThink === true && !picker.thinking)
            return all.filter(level => level !== "xhigh" && level !== "max")
        return all
    }
    readonly property string effort: picker.efforts.indexOf(picker.current.effort ?? "") >= 0
                                     ? picker.current.effort : ""
    readonly property bool longContext: picker.traits.millionContext === true
                                        || (picker.traits.longContext === true && picker.current.longContext === true)
    readonly property bool hasOptions: picker.traits.think === true || picker.traits.alwaysThinks === true
                                       || picker.efforts.length > 0 || picker.traits.longContext === true
                                       || picker.traits.millionContext === true
    readonly property bool differs: !picker.following && JSON.stringify(picker.plain(picker.chosen))
                                                         !== JSON.stringify(picker.plain(AiAssistant.defaultChoice))
    readonly property var labels: ({ auto: qsTr("Automatic"), minimal: qsTr("Minimal"), low: qsTr("Low"),
                                     medium: qsTr("Medium"), high: qsTr("High"), xhigh: qsTr("Extra high"),
                                     max: qsTr("Max") })
    readonly property string summary: [picker.thinking ? qsTr("Thinking") : "",
                                       picker.effort !== "" ? picker.labels[picker.effort] : "",
                                       picker.longContext ? qsTr("1M") : ""].filter(part => part !== "").join(" · ")
    readonly property var models: {
        const listed = []
        const add = name => {
            if (name !== "" && listed.indexOf(name) < 0)
                listed.push(name)
        }
        add(AiAssistant.defaultChoice.model ?? "")
        add(picker.model)
        for (const name of AiAssistant.models)
            add(name)
        return listed
    }

    function plain(choice: var): var {
        return { model: choice.model ?? "", think: choice.think === true, effort: choice.effort ?? "",
                 longContext: choice.longContext === true }
    }

    function choose(change: var) {
        const next = picker.plain(picker.current)
        for (const key in change)
            next[key] = change[key]
        next.service = AiAssistant.service
        if (AiAssistant.providerId !== "")
            next.provider = AiAssistant.providerId
        picker.conversation.choice = next
    }

    function showChoices() {
        if (!choices.visible)
            choices.open()
    }

    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: Theme.size.buttonSmall
    horizontalPadding: Theme.space.sm
    verticalPadding: 0
    spacing: Theme.space.sm - Theme.space.xxs
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    visible: picker.model !== ""
    Accessible.name: qsTr("Model: %1").arg(picker.model)
    Accessible.description: picker.summary
    onClicked: choices.visible ? choices.close() : choices.open()

    contentItem: Row {
        spacing: picker.spacing

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            name: picker.thinking ? "brain" : "sparkles"
            color: Theme.colors.accentText
        }

        Text {
            objectName: "aiModelName"
            anchors.verticalCenter: parent.verticalCenter
            width: Math.max(0, Math.min(implicitWidth, Theme.size.aiModelChip,
                                        picker.widest - picker.leftPadding - picker.rightPadding
                                        - 2 * Theme.size.icon - 3 * picker.spacing
                                        - (summaryText.visible ? summaryText.implicitWidth : 0)))
            textFormat: Text.PlainText
            text: AiAssistant.modelNames[picker.model] ?? picker.model
            elide: Text.ElideMiddle
            color: Theme.colors.textPrimary
            font: Theme.type.capStrong.font
        }

        Text {
            id: summaryText

            objectName: "aiModelSummary"
            anchors.verticalCenter: parent.verticalCenter
            visible: picker.summary !== ""
            textFormat: Text.PlainText
            text: qsTr("· %1").arg(picker.summary)
            color: Theme.colors.textTertiary
            font: Theme.type.cap.font
        }

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            name: choices.visible ? "cu" : "cd"
            color: Theme.colors.textTertiary
        }
    }

    background: Rectangle {
        radius: Theme.radius.md
        color: picker.down ? Theme.colors.statePress
             : picker.hovered || choices.visible ? Theme.colors.stateHover : "transparent"

        FocusRing {
            visible: picker.visualFocus
            baseRadius: Theme.radius.md
        }
    }

    T.Popup {
        id: choices

        readonly property PopupFollower follower: PopupFollower {
            target: choices
            dismissible: true
            pressOutside: PopupFollower.Closes
        }

        objectName: "aiModelChoices"
        y: -height - Theme.space.xs
        width: Theme.size.aiModelPicker
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        padding: Theme.space.sm
        margins: Theme.space.sm
        focus: true
        modal: !choices.follower.passesInput
        dim: false
        closePolicy: T.Popup.CloseOnEscape

        background: PopupSurface {}

        contentItem: Column {
            Text {
                leftPadding: Theme.space.sm
                topPadding: Theme.space.xs
                bottomPadding: Theme.space.sm - Theme.space.xxs
                textFormat: Text.PlainText
                text: qsTr("Model for this conversation")
                color: Theme.colors.textTertiary
                font: Theme.type.micro.font
            }

            ListView {
                id: modelList

                objectName: "aiModelList"
                width: parent.width
                height: Math.min(contentHeight, Theme.size.aiModelList)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: picker.models

                T.ScrollBar.vertical: ScrollBar {}

                delegate: MenuItem {
                    id: modelRow

                    required property string modelData

                    width: ListView.view.width
                    choice: true
                    chosen: modelRow.modelData === picker.model
                    text: AiAssistant.modelNames[modelRow.modelData] ?? modelRow.modelData
                    shortcut: modelRow.modelData === (AiAssistant.defaultChoice.model ?? "") ? qsTr("Default") : ""
                    onTriggered: picker.choose({ model: modelRow.modelData })
                }
            }

            MenuItem {
                objectName: "aiModelFetch"
                width: parent.width
                visible: AiAssistant.models.length === 0
                iconName: "refresh"
                enabled: AiAssistant.modelsState !== "running"
                text: AiAssistant.modelsState === "running" ? qsTr("Asking the service…")
                                                            : qsTr("Get the models of this service")
                onTriggered: AiAssistant.fetchModels()
            }

            Text {
                visible: AiAssistant.modelsProblem !== ""
                width: parent.width
                leftPadding: Theme.space.sm
                rightPadding: Theme.space.sm
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: AiAssistant.modelsProblem
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            MenuSeparator {
                width: parent.width
                visible: picker.hasOptions
            }

            OptionRow {
                objectName: "aiPickThinking"
                visible: picker.traits.think === true
                title: qsTr("Deep thinking")

                Switch {
                    anchors.verticalCenter: parent.verticalCenter
                    checked: picker.current.think === true
                    Accessible.name: qsTr("Deep thinking")
                    onToggled: on => picker.choose({ think: on })
                }
            }

            OptionRow {
                objectName: "aiPickAlwaysThinks"
                visible: picker.traits.alwaysThinks === true
                title: qsTr("Thinks before every answer")
            }

            OptionRow {
                objectName: "aiPickEffort"
                visible: picker.efforts.length > 0
                title: qsTr("Effort")

                SegmentedControl {
                    id: effortSegments

                    readonly property var options: [""].concat(picker.efforts)

                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    model: effortSegments.options.map(option => picker.labels[option === "" ? "auto" : option])
                    currentIndex: effortSegments.options.indexOf(picker.effort)
                    Accessible.name: qsTr("Effort")
                    onActivated: index => picker.choose({ effort: effortSegments.options[index] })
                }
            }

            OptionRow {
                objectName: "aiPickLongContext"
                visible: picker.traits.longContext === true
                title: qsTr("Context")

                SegmentedControl {
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    model: [qsTr("Usual"), qsTr("1M")]
                    currentIndex: picker.current.longContext === true ? 1 : 0
                    Accessible.name: qsTr("Context")
                    onActivated: index => picker.choose({ longContext: index === 1 })
                }
            }

            OptionRow {
                objectName: "aiPickMillionContext"
                visible: picker.traits.millionContext === true
                title: qsTr("Context")
                detail: qsTr("1M tokens, always on")
            }

            Text {
                objectName: "aiPickNoOptions"
                visible: !picker.hasOptions
                width: parent.width
                leftPadding: Theme.space.sm
                rightPadding: Theme.space.sm
                topPadding: Theme.space.xs
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: qsTr("This model has no thinking options.")
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            MenuSeparator {
                width: parent.width
            }

            Text {
                leftPadding: Theme.space.sm
                topPadding: Theme.space.xxs
                bottomPadding: Theme.space.xxs
                textFormat: Text.PlainText
                text: qsTr("Only for this conversation")
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            Row {
                leftPadding: Theme.space.xs
                topPadding: Theme.space.sm - Theme.space.xxs
                bottomPadding: Theme.space.xxs
                spacing: Theme.space.xs

                Button {
                    objectName: "aiModelMakeDefault"
                    tiny: true
                    tone: "ghost"
                    iconName: "check"
                    text: qsTr("Set as default")
                    enabled: picker.differs
                    onClicked: {
                        AiAssistant.makeDefault(picker.plain(picker.chosen))
                        picker.conversation.choice = ({})
                    }
                }

                Button {
                    objectName: "aiModelFollow"
                    tiny: true
                    tone: "ghost"
                    iconName: "reset"
                    text: qsTr("Restore default")
                    enabled: !picker.following
                    onClicked: picker.conversation.choice = ({})
                }
            }
        }
    }

    component OptionRow: Item {
        id: option

        property string title
        property string detail
        default property alias control: trailing.data

        width: parent ? parent.width : 0
        implicitHeight: Theme.size.aiOptionRow

        Row {
            anchors.left: parent.left
            anchors.leftMargin: Theme.space.sm
            anchors.right: trailing.left
            anchors.rightMargin: Theme.space.sm
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.xs

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: option.title
                elide: Text.ElideRight
                color: Theme.colors.textPrimary
                font: Theme.type.label.font
            }

            InfoButton {
                anchors.verticalCenter: parent.verticalCenter
                visible: option.detail !== ""
                title: option.title
                info: option.detail
            }
        }

        Row {
            id: trailing

            anchors.right: parent.right
            anchors.rightMargin: Theme.space.sm
            anchors.verticalCenter: parent.verticalCenter
        }
    }
}
