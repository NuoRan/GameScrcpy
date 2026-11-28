pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls
import GameScrcpy.App

Column {
    id: ai

    readonly property string service: AiAssistant.service
    readonly property bool external: ai.service === "extension"
    readonly property string modelName: String(AppSettings.values["assistant." + service + ".model"] ?? "").trim()
    readonly property var traits: AiAssistant.service !== "" ? AiAssistant.traits(ai.modelName) : ({})
    readonly property bool thinking: ai.traits.alwaysThinks === true
                                     || (ai.traits.think === true
                                         && AppSettings.values["assistant." + service + ".thinking"] === true)
    readonly property var efforts: {
        const all = ai.traits.efforts ?? []
        if (ai.traits.thinkingEffort === true && AppSettings.values["assistant." + service + ".thinking"] !== true)
            return []
        if (ai.traits.topEffortsThink === true && !ai.thinking)
            return all.filter(level => level !== "xhigh" && level !== "max")
        return all
    }
    readonly property bool hasCapabilities: ai.traits.think === true || ai.traits.alwaysThinks === true
                                            || ai.efforts.length > 0 || ai.traits.longContext === true
                                            || ai.traits.millionContext === true

    function saveKey() {
        if (keyField.text.trim() !== "" && AiAssistant.saveKey(keyField.text))
            keyField.clear()
    }

    width: parent ? parent.width : implicitWidth
    spacing: Theme.space.md

    SettingCard {
        id: card

        objectName: "aiModelCard"
        title: qsTr("Model")
        iconName: "sparkles"
        tone: "accent"

        SettingRow {
            id: serviceRow

            readonly property var builtIn: ["openai", "openaiResponses", "anthropic"]
            readonly property var labels: ({ openai: qsTr("Compatible with OpenAI"),
                                             openaiResponses: qsTr("OpenAI Responses"), anthropic: qsTr("Anthropic") })
            readonly property var options: {
                const entries = serviceRow.builtIn.map(name => ({ service: name, provider: "",
                                                                  title: serviceRow.labels[name] }))
                for (const provider of AiAssistant.providers) {
                    const label = provider.title === provider.extensionName
                                  ? provider.title : qsTr("%1 (%2)").arg(provider.title).arg(provider.extensionName)
                    entries.push({ service: "extension", provider: provider.id, title: label })
                }
                if (ai.external && AiAssistant.providerMissing)
                    entries.push({ service: "extension", provider: AiAssistant.providerId,
                                   title: qsTr("%1 (not available)").arg(AiAssistant.providerTitle) })
                return entries
            }
            readonly property int chosen: serviceRow.options.findIndex(option => option.service === ai.service
                                                                       && option.provider === AiAssistant.providerId)

            objectName: "aiService"
            path: "assistant.service"
            relatedPaths: ["assistant.extension.provider"]
            globalText: serviceRow.chosen >= 0 ? serviceRow.options[serviceRow.chosen].title
                                               : String(serviceRow.globalValue ?? "")
            fact: ai.external && AiAssistant.providerMissing
                  ? qsTr("The extension that adds it is not installed, is turned off or may not provide AI. The assistant "
                         + "and logic that ask AI get an error until it is back or you choose another service.")
                  : ""

            Select {
                objectName: "aiServiceSelect"
                width: Theme.size.aiServiceSelect
                model: serviceRow.options.map(option => option.title)
                currentIndex: serviceRow.chosen
                Accessible.name: serviceRow.title
                onActivated: index => {
                    const option = serviceRow.options[index]
                    if (option.service === "extension")
                        AiAssistant.chooseProvider(option.provider)
                    else
                        serviceRow.commit(option.service)
                }
            }
        }

        SettingRow {
            id: addressRow

            objectName: "aiAddress"
            path: "assistant." + ai.service + ".address"
            shown: !ai.external
            wide: true

            TextField {
                id: addressField

                objectName: "aiAddressField"
                width: Theme.size.settingControl
                mono: true
                maximumLength: addressRow.entry && addressRow.entry.maxLength > 0 ? addressRow.entry.maxLength : 2048
                placeholderText: AiAssistant.defaultAddress
                value: addressRow.value === undefined ? "" : String(addressRow.value)
                Accessible.name: addressRow.title
                onEdited: entered => {
                    if (!addressRow.commit(entered.trim()))
                        addressField.errorText = qsTr("Could not save this text")
                }
                Keys.onEscapePressed: addressField.revert()
            }
        }

        SettingsRow {
            id: keyRow

            objectName: "aiKey"
            width: parent ? parent.width : implicitWidth
            visible: serviceRow.matched && !ai.external
            title: qsTr("API key")
            description: qsTr("Kept in Windows Credential Manager.")
            note: AiAssistant.keyProblem !== "" ? AiAssistant.keyProblem
                  : AiAssistant.hasKey ? qsTr("A key is saved.") : ""

            TextField {
                id: keyField

                property bool revealed: false

                objectName: "aiKeyField"
                width: Theme.size.aiKeyField
                mono: true
                echoMode: keyField.revealed ? TextInput.Normal : TextInput.Password
                inputMethodHints: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhHiddenText
                placeholderText: AiAssistant.hasKey ? qsTr("Type a new key to replace it") : qsTr("Paste the key")
                Accessible.name: keyRow.title
                onAccepted: ai.saveKey()
                onEdited: ai.saveKey()
            }

            Button {
                objectName: "aiKeyReveal"
                tiny: true
                tone: "ghost"
                iconName: keyField.revealed ? "eye-off" : "eye"
                description: keyField.revealed ? qsTr("Hide the key") : qsTr("Show the key")
                onClicked: keyField.revealed = !keyField.revealed
            }

            Button {
                objectName: "aiKeyRemove"
                visible: AiAssistant.hasKey && keyField.text === ""
                tiny: true
                tone: "ghost"
                text: qsTr("Remove")
                Accessible.description: keyRow.title
                onClicked: AiAssistant.forgetKey()
            }
        }

        SettingRow {
            id: modelRow

            property bool asked: false

            function fetch() {
                modelRow.asked = true
                AiAssistant.fetchModels()
            }

            objectName: "aiModel"
            path: "assistant." + ai.service + ".model"
            note: AiAssistant.modelsState === "running" ? qsTr("Asking the service…")
                  : AiAssistant.modelsProblem !== "" ? AiAssistant.modelsProblem
                  : AiAssistant.models.length > 0 ? qsTr("%n model(s) available", "", AiAssistant.models.length) : ""

            TextField {
                id: modelField

                objectName: "aiModelField"
                width: Theme.size.aiKeyField
                rightPadding: modelField.edge + modelChoices.width
                value: ai.modelName
                placeholderText: qsTr("Type or choose a model")
                Accessible.name: modelRow.title
                onEdited: text => modelRow.commit(text.trim())

                Button {
                    id: modelChoices

                    objectName: "aiModelChoices"
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.space.xxs
                    anchors.verticalCenter: parent.verticalCenter
                    tiny: true
                    tone: "ghost"
                    iconName: "cd"
                    description: qsTr("Choose from the models the service offers")
                    toolTip: description
                    enabled: AiAssistant.models.length > 0
                    onClicked: modelsMenu.popup(modelField, 0, modelField.height + Theme.space.xs)

                    Menu {
                        id: modelsMenu

                        objectName: "aiModelMenu"

                        Instantiator {
                            model: AiAssistant.models

                            delegate: MenuItem {
                                id: modelItem

                                required property string modelData

                                text: AiAssistant.modelNames[modelItem.modelData] ?? modelItem.modelData
                                checkable: true
                                checked: modelItem.modelData === ai.modelName
                                onTriggered: modelRow.commit(modelItem.modelData)
                            }

                            onObjectAdded: (index, object) => modelsMenu.insertItem(index, object as Item)
                            onObjectRemoved: (index, object) => modelsMenu.removeItem(object as Item)
                        }
                    }
                }
            }

            Button {
                objectName: "aiModelsFetch"
                small: true
                iconName: "refresh"
                text: qsTr("Get")
                busy: AiAssistant.modelsState === "running"
                toolTip: ai.external ? qsTr("Asks the extension which models it offers")
                                     : qsTr("Asks the service which models the key can use")
                enabled: AiAssistant.modelsState !== "running"
                onClicked: modelRow.fetch()
            }
        }

        Item {
            objectName: "aiCapabilities"
            readonly property bool shown: modelRow.matched && ai.modelName !== "" && ai.hasCapabilities
            visible: shown
            width: parent ? parent.width : implicitWidth
            height: shown ? capabilities.implicitHeight + 2 * Theme.space.xs + Theme.space.md + Theme.space.xxs : 0

            Rectangle {
                x: Theme.size.settingNest
                y: Theme.space.xs
                width: Theme.size.focusRing
                height: capabilities.implicitHeight
                color: Theme.colors.strokeDefault
            }

            Column {
                id: capabilities

                x: Theme.size.settingNest + Theme.space.md + Theme.space.xxs
                y: Theme.space.xs
                width: parent.width - x - Theme.size.settingRowPaddingH

                SwitchSetting {
                    objectName: "aiThinking"
                    path: "assistant." + ai.service + ".thinking"
                    blocked: true
                    shown: ai.traits.think === true
                }

                SettingsRow {
                    objectName: "aiAlwaysThinks"
                    width: parent ? parent.width : implicitWidth
                    visible: ai.traits.alwaysThinks === true
                    blocked: true
                    title: qsTr("Thinks before every answer")
                }

                SettingRow {
                    id: effortRow

                    readonly property var options: ["auto"].concat(ai.efforts)
                    readonly property var labels: ({ auto: qsTr("Automatic"), minimal: qsTr("Minimal"), low: qsTr("Low"),
                                                     medium: qsTr("Medium"), high: qsTr("High"), xhigh: qsTr("Extra high"),
                                                     max: qsTr("Max") })

                    objectName: "aiEffort"
                    path: "assistant." + ai.service + ".effort"
                    blocked: true
                    shown: ai.efforts.length > 0
                    globalText: effortRow.labels[globalValue] ?? String(globalValue)

                    SegmentedControl {
                        small: true
                        model: effortRow.options.map(option => effortRow.labels[option] ?? String(option))
                        currentIndex: effortRow.options.indexOf(effortRow.value)
                        Accessible.name: effortRow.title
                        onActivated: index => effortRow.commit(effortRow.options[index])
                    }
                }

                SettingRow {
                    id: contextRow

                    objectName: "aiLongContext"
                    path: "assistant." + ai.service + ".longContext"
                    blocked: true
                    shown: ai.traits.longContext === true || ai.traits.millionContext === true
                    title: qsTr("Context length")

                    SegmentedControl {
                        small: true
                        model: [{ text: qsTr("Usual"), enabled: ai.traits.millionContext !== true },
                                { text: qsTr("1M") }]
                        currentIndex: ai.traits.millionContext === true || contextRow.value === true ? 1 : 0
                        Accessible.name: contextRow.title
                        onActivated: index => contextRow.commit(index === 1)
                    }
                }
            }
        }

        SettingsRow {
            objectName: "aiTest"
            width: parent ? parent.width : implicitWidth
            visible: serviceRow.matched
            divider: !capabilitiesShown
            title: qsTr("Test connection")
            note: AiAssistant.testState === "running" ? qsTr("Waiting for the service…") : AiAssistant.testMessage

            readonly property bool capabilitiesShown: modelRow.matched && ai.modelName !== "" && ai.hasCapabilities

            Chip {
                objectName: "aiTestResult"
                visible: AiAssistant.testState === "passed" || AiAssistant.testState === "failed"
                tone: AiAssistant.testState === "passed" ? "ok" : "bad"
                iconName: AiAssistant.testState === "passed" ? "check" : "alert"
                text: AiAssistant.testState === "passed" ? qsTr("Connected") : qsTr("Failed")
            }

            Button {
                objectName: "aiTestButton"
                tiny: true
                busy: AiAssistant.testState === "running"
                text: qsTr("Test")
                enabled: AiAssistant.testState !== "running"
                onClicked: AiAssistant.testConnection()
            }
        }
    }

    SettingCard {
        objectName: "aiAssistantCard"
        title: qsTr("Assistant")
        iconName: "chat"
        tone: "violet"

        SwitchSetting {
            objectName: "aiBubble"
            path: "assistant.bubble"
        }

        SwitchSetting {
            objectName: "aiMirrorBubble"
            path: "assistant.mirrorBubble"
        }

        SwitchSetting {
            id: separateWindowRow

            objectName: "aiSeparateWindow"
            path: "assistant.separateWindow"
        }

        SwitchSetting {
            objectName: "aiWindowOnTop"
            path: "assistant.windowOnTop"
            shown: separateWindowRow.value === true
            nested: true
        }

        SwitchSetting {
            objectName: "aiReadTools"
            path: "assistant.readTools"
        }

        SwitchSetting {
            objectName: "aiAskBeforeChanges"
            path: "assistant.askBeforeChanges"
        }

        SwitchSetting {
            objectName: "aiPhoneTools"
            path: "assistant.phoneTools"
        }

        SwitchSetting {
            objectName: "aiExplain"
            path: "assistant.explain"
        }

        SwitchSetting {
            id: scriptsRow

            objectName: "aiScripts"
            path: "assistant.scripts"
            fact: scriptsRow.value === true && !AiAssistant.ready
                  ? qsTr("Logic that asks gets an error until the service above is set up.") : ""
        }

        SettingsRow {
            objectName: "aiHistory"
            width: parent ? parent.width : implicitWidth
            visible: serviceRow.matched
            divider: true
            title: qsTr("Saved conversations")

            Text {
                textFormat: Text.PlainText
                text: AiChats.recent.length === 0 ? qsTr("None yet") : qsTr("%n saved", "", AiChats.recent.length)
                color: Theme.colors.textTertiary
                font: Theme.type.cap.figures
            }

            Button {
                objectName: "aiHistoryOpen"
                tiny: true
                tone: "ghost"
                text: qsTr("Show all")
                enabled: AiChats.recent.length > 0
                onClicked: AiChats.openWindow()
            }

            Button {
                objectName: "aiHistoryClear"
                tiny: true
                tone: "ghost"
                danger: true
                text: qsTr("Delete all")
                enabled: AiChats.recent.length > 0
                onClicked: {
                    const cleared = AiChats.clearAllWithUndo()
                    if ((cleared.undo ?? "") === "") {
                        if (AiChats.problem !== "")
                            notice.show(AiChats.problem, "bad")
                        return
                    }
                    undoNotice.undoId = cleared.undo
                    undoNotice.text = qsTr("Deleted %n conversation(s)", "", cleared.count)
                    undoNotice.open()
                }
            }
        }
    }

    Toast {
        id: undoNotice

        property string undoId

        objectName: "aiClearedNotice"
        iconName: "trash"
        actionText: qsTr("Undo")
        onActionTriggered: {
            const problem = AiChats.undoClearAll(undoNotice.undoId)
            if (problem !== "")
                notice.show(problem, "bad")
        }
    }

    Toast {
        id: notice

        objectName: "aiHistoryNotice"
    }
}
