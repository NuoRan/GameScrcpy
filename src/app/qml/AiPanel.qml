pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: panel

    property var context: ({})
    property bool shown: false
    property bool editorUnsaved: false
    property bool roomy: false
    property string pending
    readonly property var conversation: AiChats.conversation
    readonly property string profile: panel.context.profile ?? ""
    readonly property string profileName: panel.context.profileName ?? ""
    readonly property var chatType: panel.roomy ? Theme.type.chatLarge : Theme.type.chat
    readonly property real padH: panel.roomy ? Theme.size.aiChatPadWide : Theme.size.aiChatPad
    readonly property real padV: panel.roomy ? Theme.space.lg : Theme.space.md
    readonly property real gap: panel.roomy ? Theme.space.md : Theme.space.sm + Theme.space.xxs
    readonly property real lineWidth: panel.width - 2 * panel.padH
    readonly property real inputMost: 6 * Theme.type.chat.lineHeight
    property var openRuns: ({})
    property int waitedSeconds: 0
    readonly property var codeColors: ({
        "+": Theme.colors.successText,
        "-": Theme.colors.dangerText,
        "@": Theme.colors.infoText
    })

    function submit() {
        const words = prompt.text.trim()
        if (words === "" || panel.conversation.busy || !AiAssistant.ready)
            return
        if (AiAssistant.explanationWanted) {
            panel.pending = words
            disclosure.open()
            return
        }
        panel.deliver(words)
    }

    function suggest(words: string) {
        prompt.text = words
        prompt.cursorPosition = prompt.length
        prompt.forceActiveFocus()
    }

    function toggleRun(start: int) {
        const runs = Object.assign({}, panel.openRuns)
        runs[start] = runs[start] !== true
        panel.openRuns = runs
    }

    function deliver(words: string) {
        if (!AiChats.send(words, panel.context))
            return
        prompt.clear()
        messages.follow = true
        Qt.callLater(() => messages.positionViewAtEnd())
    }

    property bool screenStaged: false
    property bool screenAwaiting: false
    readonly property bool screenWanted: !panel.screenStaged && (panel.shown || panel.roomy) && panel.visible
                                         && AiAssistant.ready
                                         && ["AI1.3", "AI1.6", "DL1.19"].includes(MirrorRequests.screen)
    readonly property bool screenAnswered: panel.screenAwaiting && !panel.conversation.busy
                                           && ((drafts.lastChange ?? {}).applied ?? false) === true

    function stageScreen() {
        if (panel.screenStaged || MirrorRequests.screenAnnounced)
            return
        panel.screenStaged = true
        const screen = MirrorRequests.screen
        if (screen === "AI1.6") {
            panel.screenAwaiting = true
            panel.deliver(MirrorRequests.words)
            return
        }
        if (screen === "AI1.3") {
            modelPicker.showChoices()
        } else if (screen === "DL1.19") {
            prompt.text = MirrorRequests.words
            panel.submit()
        }
        MirrorRequests.announceScreen(panel, screen)
    }

    onScreenWantedChanged: {
        if (panel.screenWanted)
            Qt.callLater(panel.stageScreen)
    }

    onScreenAnsweredChanged: {
        if (panel.screenAnswered)
            MirrorRequests.announceScreen(panel, MirrorRequests.screen)
    }

    Component.onCompleted: {
        if (panel.screenWanted)
            Qt.callLater(panel.stageScreen)
    }

    function titleOf(draft: var): string {
        if (draft.kind === "profile") {
            if (draft.id === panel.profile)
                return panel.profileName
            return (ProfileLibrary.entries.find(entry => entry.id === draft.id) ?? {}).name ?? draft.id
        }
        if (draft.kind === "component")
            return qsTr("Component %1").arg(draft.id)
        if (draft.kind === "task")
            return qsTr("Task %1").arg(draft.id)
        return draft.target
    }

    function showDiff(target: string, path: string) {
        diffDialog.path = path
        diffDialog.lines = drafts.fileDiff(target, path).split("\n")
        diffDialog.open()
    }

    function lineColor(line: string): color {
        if (line.startsWith("+++") || line.startsWith("---"))
            return Theme.colors.textTertiary
        return panel.codeColors[line.charAt(0)] ?? Theme.colors.textSecondary
    }

    function previewKeys(keys: var, after: bool): var {
        return Array.from(keys ?? []).filter(key => after ? key.state !== "removed" : key.state !== "added")
            .map(key => ({
                x: key.x,
                y: key.y,
                name: key.name ?? "",
                type: key.type ?? "",
                key: typeof key.inputs === "string" ? key.inputs : Array.from(key.inputs ?? []).join(" "),
                change: after && (key.state === "changed" || key.state === "added") ? key.state : ""
            }))
    }

    function fileIcon(path: string): string {
        if (path.endsWith(".gsbp"))
            return "workflow"
        if (path.endsWith(".ts") || path.endsWith(".js"))
            return "code"
        if (path.endsWith(".json"))
            return "layers"
        return "file"
    }

    function prose(words: string): string {
        const escaped = words.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/\n/g, "<br>")
        return "<div style=\"line-height:" + panel.chatType.lineHeight + "px\">" + escaped + "</div>"
    }

    onShownChanged: {
        if (panel.shown && AiAssistant.ready)
            Qt.callLater(() => prompt.forceActiveFocus())
    }

    AiDrafts {
        id: drafts
    }

    Timer {
        interval: Theme.motion.tick
        repeat: true // source-rule-allow R9: the waiting indicator steps while an answer is on its way
        running: panel.conversation.waiting
        onRunningChanged: {
            if (running)
                panel.waitedSeconds = 0
        }
        onTriggered: panel.waitedSeconds += 1
    }

    Connections {
        target: panel.conversation

        function onModelReset() {
            panel.openRuns = ({})
        }
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        hoverEnabled: true
        onWheel: wheel => wheel.accepted = true
    }

    component Prose: TextEdit {
        property string words

        readOnly: true
        selectByMouse: true
        textFormat: TextEdit.RichText
        wrapMode: TextEdit.Wrap
        text: panel.prose(words)
        color: Theme.colors.textSecondary
        selectionColor: Theme.colors.accentLine
        selectedTextColor: Theme.colors.textPrimary
        font: panel.chatType.font
    }

    component ToolStrip: Item {
        id: strip

        property string iconName
        property color iconColor: Theme.colors.successText
        property bool spinning: false
        property string title
        property color titleColor: Theme.colors.textSecondary
        property string changes
        property string trail
        property bool lifted: true

        signal tapped()

        width: panel.lineWidth
        height: Theme.size.aiTool

        Shadows {
            anchors.fill: parent
            visible: strip.lifted
            radius: Theme.radius.tool
            specs: Theme.glass.cardShadow
        }

        Rectangle {
            anchors.fill: parent
            radius: Theme.radius.tool
            color: stripHover.hovered && strip.trail !== "" ? Theme.glass.cardHover : Theme.glass.card
        }

        Spinner {
            id: stripSpinner

            x: Theme.space.sm + Theme.space.xxs
            anchors.verticalCenter: parent.verticalCenter
            visible: strip.spinning
        }

        Icon {
            id: stripIcon

            x: Theme.space.sm + Theme.space.xxs
            anchors.verticalCenter: parent.verticalCenter
            visible: !strip.spinning
            name: strip.iconName
            color: strip.iconColor
        }

        Text {
            anchors.left: strip.spinning ? stripSpinner.right : stripIcon.right
            anchors.leftMargin: Theme.space.sm
            anchors.right: strip.changes !== "" ? stripChanges.left : strip.trail !== "" ? stripTrail.left : parent.right
            anchors.rightMargin: Theme.space.sm + (strip.changes !== "" || strip.trail !== "" ? 0 : Theme.space.xxs)
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: strip.title
            elide: Text.ElideRight
            color: strip.titleColor
            font: Theme.type.small.font
        }

        Row {
            id: stripChanges

            objectName: "aiToolChanges"
            anchors.right: strip.trail !== "" ? stripTrail.left : parent.right
            anchors.rightMargin: strip.trail !== "" ? Theme.space.sm : Theme.space.sm + Theme.space.xxs
            anchors.verticalCenter: parent.verticalCenter
            visible: strip.changes !== ""
            spacing: Theme.space.xs

            Repeater {
                model: strip.changes !== "" ? strip.changes.split(" ") : []

                delegate: Text {
                    required property string modelData

                    textFormat: Text.PlainText
                    text: modelData
                    color: modelData.startsWith("+") ? Theme.colors.successText : Theme.colors.dangerText
                    font: Theme.type.monoSmall.font
                }
            }
        }

        Icon {
            id: stripTrail

            anchors.right: parent.right
            anchors.rightMargin: Theme.space.sm + Theme.space.xxs
            anchors.verticalCenter: parent.verticalCenter
            visible: strip.trail !== ""
            name: strip.trail
            color: Theme.colors.textTertiary
        }

        HoverHandler {
            id: stripHover

            enabled: strip.trail !== ""
            cursorShape: Qt.PointingHandCursor
        }

        TapHandler {
            enabled: strip.trail !== ""
            onTapped: strip.tapped()
        }
    }

    component ThinkLine: Item {
        id: think

        property bool live: false
        property string title
        property string trail

        signal tapped()

        width: thinkRow.implicitWidth
        height: panel.chatType.lineHeight

        Accessible.role: Accessible.Button
        Accessible.name: think.title
        Accessible.onPressAction: think.tapped()

        Row {
            id: thinkRow

            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm - Theme.space.xxs

            Icon {
                id: brain

                anchors.verticalCenter: parent.verticalCenter
                name: "brain"
                color: think.live ? Theme.colors.accentText : Theme.colors.textTertiary

                SequentialAnimation on opacity {
                    running: think.live && think.visible && !Theme.motion.reduced
                    loops: Animation.Infinite
                    onRunningChanged: {
                        if (!running)
                            brain.opacity = 1
                    }

                    NumberAnimation {
                        to: Theme.motion.pulseLow
                        duration: Theme.motion.pulse / 2
                    }
                    NumberAnimation {
                        to: 1
                        duration: Theme.motion.pulse / 2
                    }
                }
            }

            Text {
                objectName: "aiThinkingTitle"
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: think.title
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: think.trail !== ""
                name: think.trail
                color: Theme.colors.textTertiary
            }
        }

        HoverHandler {
            enabled: think.trail !== ""
            cursorShape: Qt.PointingHandCursor
        }

        TapHandler {
            enabled: think.trail !== ""
            onTapped: think.tapped()
        }
    }

    Column {
        id: setupForm

        readonly property string service: AiAssistant.service
        readonly property bool external: setupForm.service === "extension"
        readonly property var builtIn: ["openai", "openaiResponses", "anthropic"]
        readonly property var labels: ({ openai: qsTr("Compatible with OpenAI"),
                                         openaiResponses: qsTr("OpenAI Responses"), anthropic: qsTr("Anthropic") })
        readonly property var options: {
            const entries = setupForm.builtIn.map(name => ({ service: name, provider: "",
                                                             title: setupForm.labels[name] }))
            for (const provider of AiAssistant.providers) {
                const label = provider.title === provider.extensionName
                              ? provider.title : qsTr("%1 (%2)").arg(provider.title).arg(provider.extensionName)
                entries.push({ service: "extension", provider: provider.id, title: label })
            }
            return entries
        }
        readonly property int chosen: setupForm.options.findIndex(option => option.service === setupForm.service
                                                                  && option.provider === AiAssistant.providerId)
        readonly property string modelName: String(AppSettings.values["assistant." + setupForm.service + ".model"] ?? "")

        function save() {
            if (keyField.text.trim() !== "" && AiAssistant.saveKey(keyField.text))
                keyField.clear()
            AiAssistant.testConnection()
        }

        objectName: "aiSetup"
        x: panel.padH
        y: panel.padV
        width: panel.lineWidth
        visible: !AiAssistant.ready && panel.conversation.count === 0
        spacing: Theme.space.sm + Theme.space.xxs

        Row {
            spacing: Theme.space.sm + Theme.space.xxs

            Tile {
                large: true
                tone: "accent"
                iconName: "sparkles"
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: qsTr("Set up the AI model")
                color: Theme.colors.textPrimary
                font: Theme.type.label.font
            }
        }

        SetupField {
            label: qsTr("Service")

            Select {
                objectName: "aiSetupService"
                width: parent.width
                model: setupForm.options.map(option => option.title)
                currentIndex: setupForm.chosen
                Accessible.name: qsTr("Service")
                onActivated: index => {
                    const option = setupForm.options[index]
                    if (option.service === "extension")
                        AiAssistant.chooseProvider(option.provider)
                    else
                        AppSettings.setValue("assistant.service", option.service)
                }
            }
        }

        SetupField {
            visible: !setupForm.external
            label: qsTr("Address")

            TextField {
                objectName: "aiSetupAddress"
                width: parent.width
                mono: true
                value: String(AppSettings.values["assistant." + setupForm.service + ".address"] ?? "")
                Accessible.name: qsTr("Address")
                onEdited: entered => AppSettings.setValue("assistant." + setupForm.service + ".address", entered.trim())
            }
        }

        SetupField {
            visible: !setupForm.external
            label: qsTr("API key")
            info: qsTr("Kept in Windows Credential Manager.")

            TextField {
                id: keyField

                objectName: "aiSetupKey"
                width: parent.width
                echoMode: TextInput.Password
                inputMethodHints: Qt.ImhSensitiveData | Qt.ImhNoPredictiveText | Qt.ImhHiddenText
                placeholderText: AiAssistant.hasKey ? qsTr("A key is saved; type a new one to replace it")
                                                    : qsTr("API key")
                Accessible.name: qsTr("API key")
                onAccepted: setupForm.save()
            }
        }

        SetupField {
            label: qsTr("Model")

            Item {
                width: parent.width
                height: Theme.size.field

                Select {
                    objectName: "aiSetupModel"
                    anchors.left: parent.left
                    anchors.right: fetchModels.left
                    anchors.rightMargin: Theme.space.sm - Theme.space.xxs
                    model: AiAssistant.models.map(name => AiAssistant.modelNames[name] ?? name)
                    currentIndex: AiAssistant.models.indexOf(setupForm.modelName)
                    shownText: currentIndex < 0 ? (setupForm.modelName !== "" ? setupForm.modelName
                                                                              : qsTr("Choose a model")) : ""
                    Accessible.name: qsTr("Model")
                    onActivated: index => AppSettings.setValue("assistant." + setupForm.service + ".model",
                                                               AiAssistant.models[index])
                }

                Button {
                    id: fetchModels

                    objectName: "aiSetupFetch"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    iconName: "refresh"
                    text: qsTr("Get")
                    busy: AiAssistant.modelsState === "running"
                    enabled: AiAssistant.modelsState !== "running"
                    toolTip: setupForm.external ? qsTr("Asks the extension which models it offers")
                                                : qsTr("Asks the service which models the key can use")
                    onClicked: AiAssistant.fetchModels()
                }
            }
        }

        Text {
            width: parent.width
            visible: AiAssistant.modelsProblem !== ""
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: AiAssistant.modelsProblem
            color: Theme.colors.dangerText
            font: Theme.type.cap.font
        }

        Item {
            width: parent.width
            height: Theme.space.xs + Theme.size.buttonSmall

            Button {
                objectName: "aiSetupSave"
                anchors.bottom: parent.bottom
                small: true
                tone: "primary"
                busy: AiAssistant.testState === "running"
                text: qsTr("Test and save")
                enabled: AiAssistant.testState !== "running"
                onClicked: setupForm.save()
            }
        }

        Text {
            objectName: "aiSetupResult"
            width: parent.width
            visible: text !== ""
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: AiAssistant.testState === "running" ? qsTr("Waiting for the service…")
                  : AiAssistant.testMessage !== "" ? AiAssistant.testMessage : AiAssistant.missingHere
            color: AiAssistant.testState === "failed" ? Theme.colors.dangerText
                   : AiAssistant.testState === "passed" ? Theme.colors.successText : Theme.colors.textTertiary
            font: Theme.type.cap.font
        }
    }

    component SetupField: Column {
        id: setupField

        property string label
        property string info
        default property alias control: holder.data

        width: setupForm.width
        spacing: Theme.space.xs + Theme.space.xxs / 2

        Row {
            spacing: Theme.space.xs

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: setupField.label
                color: Theme.colors.textSecondary
                font: Theme.type.cap.font
            }

            InfoButton {
                anchors.verticalCenter: parent.verticalCenter
                visible: setupField.info !== ""
                title: setupField.label
                info: setupField.info
            }
        }

        Item {
            id: holder

            width: parent.width
            height: childrenRect.height
        }
    }

    Column {
        id: welcome

        objectName: "aiWelcome"
        x: panel.padH
        y: panel.padV + Theme.size.aiWelcomeTop
        width: panel.lineWidth
        visible: AiAssistant.ready && panel.conversation.count === 0 && drafts.count === 0
                 && !(drafts.lastChange.applied ?? false)
        spacing: Theme.space.sm + Theme.space.xxs

        Tile {
            anchors.horizontalCenter: parent.horizontalCenter
            huge: true
            tone: "accent"
            iconName: "sparkles"
        }

        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: panel.profileName !== "" ? qsTr("Ask about %1").arg(panel.profileName) : qsTr("Ask the assistant")
            color: Theme.colors.textPrimary
            font: Theme.type.sub.font
        }
    }

    ListView {
        id: messages

        property bool follow: true

        objectName: "aiMessages"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: !AiAssistant.ready && panel.conversation.count > 0 ? setupToContinue.top : composer.top
        visible: AiAssistant.ready || panel.conversation.count > 0
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: panel.conversation
        topMargin: panel.padV
        bottomMargin: panel.padV
        spacing: 0

        T.ScrollBar.vertical: ScrollBar {}

        Timer {
            id: followEnd

            interval: 0
            onTriggered: messages.positionViewAtEnd()
        }

        onCountChanged: {
            if (messages.follow)
                followEnd.restart()
        }
        onContentHeightChanged: {
            if (messages.follow)
                followEnd.restart()
        }
        onMovingChanged: {
            if (!messages.moving)
                messages.follow = messages.atYEnd
        }

        delegate: Column {
            id: entry

            required property int index
            required property string kind
            required property string text
            required property var blocks
            required property string title
            required property string input
            required property string output
            required property bool running
            required property bool failed
            required property int seconds
            required property string changes
            required property var run
            required property string decided
            required property bool awaiting
            property bool expanded: false
            property bool thoughtOpen: false
            readonly property bool grouped: entry.kind === "tool" && (entry.run.grouped ?? false)
            readonly property bool groupOpen: entry.grouped && panel.openRuns[entry.run.start] === true
            readonly property bool shown: !entry.grouped || entry.run.first || entry.groupOpen
            readonly property bool toolShown: entry.kind === "tool" && !entry.awaiting
                                              && (!entry.grouped || entry.groupOpen)

            width: ListView.view.width
            topPadding: !entry.shown || entry.index === 0 ? 0
                        : entry.grouped && !entry.run.first ? Theme.space.sm - Theme.space.xxs : panel.gap
            spacing: Theme.space.sm - Theme.space.xxs

            Item {
                objectName: "aiUserMessage"
                visible: entry.kind === "user"
                width: parent.width
                height: bubble.height

                Rectangle {
                    id: bubble

                    anchors.right: parent.right
                    anchors.rightMargin: panel.padH
                    width: Math.min(userText.implicitWidth + 2 * Theme.space.md,
                                    panel.lineWidth * Theme.size.aiBubbleShare)
                    height: userText.height + 2 * Theme.space.sm
                    topLeftRadius: Theme.radius.bubble
                    topRightRadius: Theme.radius.bubble
                    bottomLeftRadius: Theme.radius.bubble
                    bottomRightRadius: Theme.radius.xs
                    color: Theme.colors.accentSubtle

                    TextEdit {
                        id: userText

                        x: Theme.space.md
                        y: Theme.space.sm
                        width: parent.width - 2 * Theme.space.md
                        readOnly: true
                        selectByMouse: true
                        textFormat: TextEdit.RichText
                        wrapMode: TextEdit.Wrap
                        text: entry.kind === "user" ? panel.prose(entry.text) : ""
                        color: Theme.colors.textPrimary
                        selectionColor: Theme.colors.accentLine
                        selectedTextColor: Theme.colors.textPrimary
                        font: panel.chatType.font
                    }
                }
            }

            Column {
                objectName: "aiAssistantMessage"
                visible: entry.kind === "assistant"
                x: panel.padH
                width: panel.lineWidth
                spacing: Theme.space.sm

                Repeater {
                    model: entry.kind === "assistant" ? entry.blocks : []

                    delegate: Item {
                        id: block

                        required property var modelData
                        readonly property bool code: block.modelData.code === true

                        width: parent ? parent.width : implicitWidth
                        height: block.code ? codeBox.height : proseText.height

                        Prose {
                            id: proseText

                            visible: !block.code
                            width: parent.width
                            words: block.code ? "" : block.modelData.text
                        }

                        Rectangle {
                            id: codeBox

                            objectName: "aiCodeBlock"
                            visible: block.code
                            width: parent.width
                            height: codeText.height + copyCode.height + Theme.space.sm + Theme.space.sm + Theme.space.xxs
                            radius: Theme.radius.thumb
                            color: Theme.glass.codeBg

                            Text {
                                anchors.left: parent.left
                                anchors.leftMargin: Theme.space.md
                                anchors.verticalCenter: copyCode.verticalCenter
                                textFormat: Text.PlainText
                                text: block.modelData.language ?? ""
                                color: Theme.colors.textTertiary
                                font: Theme.type.cap.font
                            }

                            Button {
                                id: copyCode

                                objectName: "aiCopyCode"
                                anchors.right: parent.right
                                anchors.rightMargin: Theme.space.xs
                                y: Theme.space.xs
                                tiny: true
                                tone: "ghost"
                                iconName: "copy"
                                text: qsTr("Copy")
                                onClicked: {
                                    codeText.selectAll()
                                    codeText.copy()
                                    codeText.deselect()
                                }
                            }

                            TextEdit {
                                id: codeText

                                x: Theme.space.md
                                y: copyCode.y + copyCode.height + Theme.space.xxs
                                width: parent.width - 2 * Theme.space.md
                                readOnly: true
                                selectByMouse: true
                                textFormat: TextEdit.PlainText
                                wrapMode: TextEdit.WrapAnywhere
                                text: block.code ? block.modelData.text : ""
                                color: Theme.colors.textPrimary
                                selectionColor: Theme.colors.accentLine
                                selectedTextColor: Theme.colors.textPrimary
                                font: Theme.type.codeBox.font
                            }
                        }
                    }
                }
            }

            Column {
                objectName: "aiThinkingBlock"
                visible: entry.kind === "thinking"
                x: panel.padH
                width: panel.lineWidth
                spacing: Theme.space.xs

                ThinkLine {
                    live: entry.running
                    title: entry.running ? (entry.seconds > 0 ? qsTr("Thinking… %n s", "", entry.seconds)
                                                              : qsTr("Thinking…"))
                                         : entry.seconds > 0 ? qsTr("Thought for %n second(s)", "", entry.seconds)
                                                             : qsTr("Thought")
                    trail: entry.running || entry.text === "" ? "" : entry.thoughtOpen ? "cd" : "cr"
                    onTapped: entry.thoughtOpen = !entry.thoughtOpen
                }

                Item {
                    id: thinkingBody

                    objectName: "aiThinkingText"
                    visible: (entry.running || entry.thoughtOpen) && entry.text !== ""
                    width: parent.width
                    height: entry.running ? Math.min(thinkingText.implicitHeight, 5 * Theme.type.thought.lineHeight)
                                          : thinkingText.implicitHeight
                    clip: true

                    Rectangle {
                        width: Theme.size.focusRing
                        height: parent.height
                        color: Theme.colors.strokeDefault
                    }

                    Text {
                        id: thinkingText

                        x: Theme.space.sm + Theme.space.xxs
                        y: entry.running ? Math.min(0, thinkingBody.height - implicitHeight) : 0
                        width: parent.width - x
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        text: entry.text
                        color: Theme.colors.textTertiary
                        font: Theme.type.thought.font
                        lineHeight: Theme.type.thought.lineHeight
                        lineHeightMode: Text.FixedHeight
                    }
                }
            }

            ToolStrip {
                objectName: "aiToolGroup"
                x: panel.padH
                visible: entry.grouped && entry.run.first
                spinning: entry.run.running === true
                iconName: entry.run.failed === true ? "alert" : "okc"
                iconColor: entry.run.failed === true ? Theme.colors.dangerText : Theme.colors.successText
                title: entry.run.running === true ? qsTr("Called %n tool(s) · %1", "", entry.run.count ?? 0)
                                                        .arg(entry.run.current ?? "")
                                                  : qsTr("Called %n tool(s)", "", entry.run.count ?? 0)
                trail: entry.groupOpen ? "cd" : "cr"
                Accessible.role: Accessible.Button
                Accessible.name: title
                onTapped: panel.toggleRun(entry.run.start)
            }

            ToolStrip {
                objectName: "aiToolRow"
                x: panel.padH
                visible: entry.toolShown && !entry.expanded
                spinning: entry.running
                iconName: entry.failed ? "alert" : "okc"
                iconColor: entry.failed ? Theme.colors.dangerText : Theme.colors.successText
                title: entry.decided !== "" ? qsTr("%1 · %2").arg(entry.title).arg(entry.decided) : entry.title
                titleColor: entry.failed ? Theme.colors.dangerText : Theme.colors.textSecondary
                changes: entry.changes
                trail: entry.input !== "" || entry.output !== "" ? "cr" : ""
                Accessible.role: Accessible.Button
                Accessible.name: title
                onTapped: entry.expanded = true
            }

            Item {
                objectName: "aiToolDetails"
                x: panel.padH
                visible: entry.toolShown && entry.expanded
                width: panel.lineWidth
                height: toolCard.implicitHeight + 2 * (Theme.space.sm + Theme.space.xxs)

                GlassPanel {
                    anchors.fill: parent
                    level: GlassPanel.Card
                    radius: Theme.radius.lg
                }

                Column {
                    id: toolCard

                    x: Theme.space.md
                    y: Theme.space.sm + Theme.space.xxs
                    width: parent.width - 2 * Theme.space.md
                    spacing: Theme.space.sm

                    Item {
                        width: parent.width
                        height: Theme.type.label.lineHeight

                        Accessible.role: Accessible.Button
                        Accessible.name: toolCardTitle.text
                        Accessible.onPressAction: entry.expanded = false

                        Spinner {
                            id: toolCardSpinner

                            anchors.verticalCenter: parent.verticalCenter
                            visible: entry.running
                        }

                        Icon {
                            id: toolCardIcon

                            anchors.verticalCenter: parent.verticalCenter
                            visible: !entry.running
                            name: entry.failed ? "alert" : "okc"
                            color: entry.failed ? Theme.colors.dangerText : Theme.colors.successText
                        }

                        Text {
                            id: toolCardTitle

                            objectName: "aiToolTitle"
                            anchors.left: entry.running ? toolCardSpinner.right : toolCardIcon.right
                            anchors.leftMargin: Theme.space.sm
                            anchors.right: toolCardChanges.left
                            anchors.rightMargin: Theme.space.sm
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: entry.decided !== "" ? qsTr("%1 · %2").arg(entry.title).arg(entry.decided) : entry.title
                            elide: Text.ElideRight
                            color: entry.failed ? Theme.colors.dangerText : Theme.colors.textPrimary
                            font: Theme.type.label.font
                        }

                        Text {
                            id: toolCardChanges

                            readonly property bool hasChanges: entry.changes !== ""
                            anchors.right: toolCardChevron.left
                            anchors.rightMargin: hasChanges ? Theme.space.sm : 0
                            anchors.verticalCenter: parent.verticalCenter
                            visible: hasChanges
                            width: hasChanges ? implicitWidth : 0
                            textFormat: Text.PlainText
                            text: entry.changes
                            color: Theme.colors.textTertiary
                            font: Theme.type.monoSmall.font
                        }

                        Icon {
                            id: toolCardChevron

                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            name: "cu"
                            color: Theme.colors.textTertiary
                        }

                        HoverHandler {
                            cursorShape: Qt.PointingHandCursor
                        }

                        TapHandler {
                            onTapped: entry.expanded = false
                        }
                    }

                    Rectangle {
                        width: parent.width
                        height: details.implicitHeight + 2 * Theme.space.sm
                        radius: Theme.radius.md
                        color: Theme.glass.well
                        border.width: Theme.size.stroke
                        border.color: Theme.glass.wellStroke

                        Column {
                            id: details

                            x: Theme.space.sm + Theme.space.xxs
                            y: Theme.space.sm
                            width: parent.width - 2 * x
                            spacing: Theme.space.xs

                            Text {
                                visible: entry.input !== ""
                                textFormat: Text.PlainText
                                text: qsTr("Arguments")
                                color: Theme.colors.textTertiary
                                font: Theme.type.micro.font
                            }

                            TextEdit {
                                visible: entry.input !== ""
                                width: parent.width
                                readOnly: true
                                selectByMouse: true
                                textFormat: TextEdit.PlainText
                                wrapMode: TextEdit.WrapAnywhere
                                text: entry.input
                                color: Theme.colors.textSecondary
                                selectionColor: Theme.colors.accentLine
                                selectedTextColor: Theme.colors.textPrimary
                                font: Theme.type.monoSmall.font
                            }

                            Text {
                                topPadding: entry.input !== "" ? Theme.space.xs : 0
                                textFormat: Text.PlainText
                                text: entry.running ? qsTr("Running…") : qsTr("Result")
                                color: Theme.colors.textTertiary
                                font: Theme.type.micro.font
                            }

                            TextEdit {
                                visible: entry.output !== ""
                                width: parent.width
                                readOnly: true
                                selectByMouse: true
                                textFormat: TextEdit.PlainText
                                wrapMode: TextEdit.WrapAnywhere
                                text: entry.output
                                color: entry.failed ? Theme.colors.dangerText : Theme.colors.textSecondary
                                selectionColor: Theme.colors.accentLine
                                selectedTextColor: Theme.colors.textPrimary
                                font: Theme.type.monoSmall.font
                            }
                        }
                    }
                }
            }

            Text {
                objectName: "aiNotice"
                visible: entry.kind === "notice"
                x: panel.padH
                width: panel.lineWidth
                horizontalAlignment: Text.AlignHCenter
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: entry.text
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            InlineAlert {
                objectName: "aiProblem"
                visible: entry.kind === "problem"
                x: panel.padH
                width: panel.lineWidth
                compact: true
                tone: "bad"
                title: entry.text
            }

            AiPermissionCard {
                objectName: "aiPermission"
                visible: entry.kind === "tool" && entry.awaiting
                x: panel.padH
                width: panel.lineWidth
                conversation: panel.conversation
                row: entry.index
                tool: entry.title
                input: entry.input

                readonly property bool screenAllowed: visible && panel.screenAwaiting

                onScreenAllowedChanged: {
                    if (screenAllowed)
                        Qt.callLater(() => panel.conversation.allow(entry.index, false))
                }
                Component.onCompleted: {
                    if (screenAllowed)
                        Qt.callLater(() => panel.conversation.allow(entry.index, false))
                }
            }
        }

        footer: Column {
            id: footer

            width: messages.width
            topPadding: messages.count > 0 ? panel.gap : 0
            spacing: panel.gap

            ThinkLine {
                objectName: "aiThinking"
                x: panel.padH
                visible: panel.conversation.waiting
                live: true
                title: panel.waitedSeconds > 0 ? qsTr("Thinking… %n s", "", panel.waitedSeconds) : qsTr("Thinking…")
            }

            Item {
                id: changeCard

                readonly property var change: drafts.lastChange ?? ({})
                readonly property var keys: changeCard.change.keys ?? []

                objectName: "aiChangePreview"
                x: panel.padH
                width: panel.lineWidth
                height: changeColumn.implicitHeight + 2 * Theme.space.md
                visible: (changeCard.change.applied ?? false) === true

                GlassPanel {
                    anchors.fill: parent
                    level: GlassPanel.Card
                    radius: Theme.radius.lg
                }

                Column {
                    id: changeColumn

                    x: Theme.space.md
                    y: Theme.space.md
                    width: parent.width - 2 * Theme.space.md

                    Item {
                        width: parent.width
                        height: Theme.size.chip

                        Text {
                            anchors.left: parent.left
                            anchors.right: appliedChip.left
                            anchors.rightMargin: Theme.space.sm
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: qsTr("Change preview")
                            elide: Text.ElideRight
                            color: Theme.colors.textPrimary
                            font: Theme.type.label.font
                        }

                        Chip {
                            id: appliedChip

                            anchors.right: dismissChange.left
                            anchors.rightMargin: Theme.space.xs
                            anchors.verticalCenter: parent.verticalCenter
                            tone: "ok"
                            iconName: "check"
                            text: qsTr("Applied")
                        }

                        Button {
                            id: dismissChange

                            objectName: "aiDismissChange"
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            tiny: true
                            tone: "ghost"
                            iconName: "x"
                            description: qsTr("Dismiss")
                            onClicked: drafts.clearLastChange()
                        }
                    }

                    Row {
                        visible: changeCard.keys.length > 0
                        width: parent.width
                        topPadding: Theme.space.sm + Theme.space.xxs
                        spacing: Theme.space.sm + Theme.space.xxs

                        Repeater {
                            model: [{ label: qsTr("Before"), after: false }, { label: qsTr("After"), after: true }]

                            delegate: Column {
                                id: side

                                required property var modelData

                                width: (changeColumn.width - Theme.space.sm - Theme.space.xxs) / 2
                                spacing: Theme.space.xs

                                Text {
                                    textFormat: Text.PlainText
                                    text: side.modelData.label
                                    color: Theme.colors.textTertiary
                                    font: Theme.type.cap.font
                                }

                                DraftKeysPreview {
                                    width: parent.width
                                    height: Theme.size.aiPreviewThumb
                                    keys: panel.previewKeys(changeCard.keys, side.modelData.after)
                                    target: changeCard.change.target ?? ""
                                }
                            }
                        }
                    }

                    Column {
                        objectName: "aiChangeFiles"
                        width: parent.width
                        topPadding: Theme.space.sm + Theme.space.xxs
                        spacing: Theme.space.xs

                        Row {
                            width: parent.width
                            visible: changeCard.keys.length > 0
                            spacing: Theme.space.sm

                            Icon {
                                anchors.verticalCenter: parent.verticalCenter
                                name: "layers"
                                color: Theme.colors.textTertiary
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width - Theme.size.icon - parent.spacing
                                textFormat: Text.PlainText
                                text: [changeCard.change.name ?? "",
                                       (changeCard.change.keysAdded ?? 0) > 0
                                       ? qsTr("%n key(s) added", "", changeCard.change.keysAdded) : "",
                                       (changeCard.change.keysChanged ?? 0) > 0
                                       ? qsTr("%n key(s) changed", "", changeCard.change.keysChanged) : "",
                                       (changeCard.change.keysRemoved ?? 0) > 0
                                       ? qsTr("%n key(s) removed", "", changeCard.change.keysRemoved) : ""]
                                      .filter(part => part !== "").join(" · ")
                                elide: Text.ElideRight
                                color: Theme.colors.textPrimary
                                font: Theme.type.mono.font
                            }
                        }

                        Repeater {
                            model: changeCard.change.files ?? []

                            delegate: Row {
                                id: changedFile

                                required property var modelData

                                width: parent ? parent.width : 0
                                spacing: Theme.space.sm

                                Icon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: panel.fileIcon(String(changedFile.modelData.path ?? ""))
                                    color: Theme.colors.textTertiary
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: Math.min(implicitWidth, changedFile.width - Theme.size.icon
                                                    - fileCounts.implicitWidth - 2 * changedFile.spacing)
                                    textFormat: Text.PlainText
                                    text: changedFile.modelData.path ?? ""
                                    elide: Text.ElideMiddle
                                    color: Theme.colors.textPrimary
                                    font: Theme.type.mono.font
                                }

                                Row {
                                    id: fileCounts

                                    anchors.verticalCenter: parent.verticalCenter
                                    spacing: Theme.space.xs

                                    Text {
                                        textFormat: Text.PlainText
                                        text: "+" + (changedFile.modelData.added ?? 0)
                                        color: Theme.colors.successText
                                        font: Theme.type.mono.font
                                    }

                                    Text {
                                        textFormat: Text.PlainText
                                        text: "\u2212" + (changedFile.modelData.removed ?? 0)
                                        color: Theme.colors.dangerText
                                        font: Theme.type.mono.font
                                    }
                                }
                            }
                        }
                    }

                    Item {
                        width: parent.width
                        height: Theme.space.sm + Theme.space.xxs + Theme.size.buttonSmall

                        Button {
                            objectName: "aiUndoChange"
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            small: true
                            iconName: "undo"
                            text: qsTr("Undo this change")
                            enabled: (changeCard.change.undo ?? "") !== ""
                            onClicked: {
                                const problem = drafts.undoChange(changeCard.change.undo)
                                if (problem !== "")
                                    panel.conversation.note(problem)
                            }
                        }
                    }
                }
            }

            Repeater {
                model: drafts.drafts

                delegate: Item {
                    id: draftCard

                    required property var modelData
                    property bool open: false
                    property string problem
                    readonly property bool blocked: panel.editorUnsaved
                                                    && draftCard.modelData.target === "profile:" + panel.profile

                    objectName: "aiDraftCard"
                    x: panel.padH
                    width: panel.lineWidth
                    height: cardColumn.implicitHeight + 2 * Theme.space.md

                    GlassPanel {
                        anchors.fill: parent
                        level: GlassPanel.Card
                        radius: Theme.radius.lg
                    }

                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radius.lg
                        color: "transparent"
                        border.width: Theme.size.stroke
                        border.color: Theme.colors.accentLine
                    }

                    Column {
                        id: cardColumn

                        x: Theme.space.md
                        y: Theme.space.md
                        width: parent.width - 2 * Theme.space.md

                        Item {
                            width: parent.width
                            height: Theme.type.label.lineHeight

                            Text {
                                anchors.left: parent.left
                                anchors.right: draftCounts.left
                                anchors.rightMargin: Theme.space.sm
                                anchors.verticalCenter: parent.verticalCenter
                                textFormat: Text.PlainText
                                text: qsTr("Draft for %1").arg(panel.titleOf(draftCard.modelData))
                                elide: Text.ElideRight
                                color: Theme.colors.textPrimary
                                font: Theme.type.label.font
                            }

                            Row {
                                id: draftCounts

                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: Theme.space.xs

                                Text {
                                    textFormat: Text.PlainText
                                    text: "+" + draftCard.modelData.added
                                    color: Theme.colors.successText
                                    font: Theme.type.monoSmall.font
                                }

                                Text {
                                    textFormat: Text.PlainText
                                    text: "\u2212" + draftCard.modelData.removed
                                    color: Theme.colors.dangerText
                                    font: Theme.type.monoSmall.font
                                }
                            }
                        }

                        Text {
                            objectName: "aiDraftSummary"
                            width: parent.width
                            topPadding: Theme.space.xs
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            text: qsTr("%n file(s) changed", "", draftCard.modelData.files.length)
                            color: Theme.colors.textTertiary
                            font: Theme.type.cap.font
                        }

                        Text {
                            objectName: "aiDraftConflicts"
                            visible: draftCard.modelData.conflicts > 0
                            width: parent.width
                            topPadding: Theme.space.xs
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            text: qsTr("%n file(s) changed on disk after the draft began; applying writes the draft's "
                                       + "version over them.", "", draftCard.modelData.conflicts)
                            color: Theme.colors.warningText
                            font: Theme.type.cap.font
                        }

                        Text {
                            objectName: "aiDraftBlocked"
                            visible: draftCard.blocked
                            width: parent.width
                            topPadding: Theme.space.xs
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            text: qsTr("Save or discard your own changes in the editor first.")
                            color: Theme.colors.warningText
                            font: Theme.type.cap.font
                        }

                        Text {
                            objectName: "aiDraftProblem"
                            visible: draftCard.problem !== ""
                            width: parent.width
                            topPadding: Theme.space.xs
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            text: draftCard.problem
                            color: Theme.colors.dangerText
                            font: Theme.type.cap.font
                        }

                        Column {
                            objectName: "aiDraftFiles"
                            visible: draftCard.open
                            width: parent.width
                            topPadding: Theme.space.sm

                            Repeater {
                                model: draftCard.open ? draftCard.modelData.files : []

                                delegate: Rectangle {
                                    id: fileRow

                                    required property var modelData

                                    objectName: "aiDraftFile"
                                    width: parent ? parent.width : implicitWidth
                                    height: Theme.size.mcpFileRow
                                    radius: Theme.radius.sm
                                    color: fileHover.hovered ? Theme.colors.stateHover : "transparent"

                                    Icon {
                                        id: fileIcon

                                        x: Theme.space.xs
                                        anchors.verticalCenter: parent.verticalCenter
                                        name: panel.fileIcon(String(fileRow.modelData.path ?? ""))
                                        color: fileRow.modelData.conflict ? Theme.colors.warningText
                                                                          : Theme.colors.textTertiary
                                    }

                                    Text {
                                        anchors.left: fileIcon.right
                                        anchors.leftMargin: Theme.space.sm
                                        anchors.right: counts.left
                                        anchors.rightMargin: Theme.space.sm
                                        anchors.verticalCenter: parent.verticalCenter
                                        textFormat: Text.PlainText
                                        text: fileRow.modelData.path
                                        elide: Text.ElideMiddle
                                        color: fileRow.modelData.conflict ? Theme.colors.warningText
                                                                          : Theme.colors.textPrimary
                                        font: Theme.type.mono.font
                                    }

                                    Text {
                                        id: counts

                                        anchors.right: parent.right
                                        anchors.rightMargin: Theme.space.xs
                                        anchors.verticalCenter: parent.verticalCenter
                                        textFormat: Text.PlainText
                                        text: "+" + fileRow.modelData.added + " \u2212" + fileRow.modelData.removed
                                        color: Theme.colors.textTertiary
                                        font: Theme.type.monoSmall.font
                                    }

                                    HoverHandler {
                                        id: fileHover

                                        cursorShape: Qt.PointingHandCursor
                                    }

                                    TapHandler {
                                        onTapped: panel.showDiff(draftCard.modelData.target, fileRow.modelData.path)
                                    }
                                }
                            }
                        }

                        Item {
                            width: parent.width
                            height: Theme.space.sm + Theme.space.xxs + Theme.size.buttonTiny

                            Button {
                                objectName: "aiDraftView"
                                anchors.bottom: parent.bottom
                                tiny: true
                                tone: "ghost"
                                iconName: "diff"
                                text: draftCard.open ? qsTr("Hide changes") : qsTr("View changes")
                                onClicked: draftCard.open = !draftCard.open
                            }

                            Row {
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                spacing: Theme.space.sm - Theme.space.xxs

                                Button {
                                    objectName: "aiDraftDiscard"
                                    tiny: true
                                    text: qsTr("Discard")
                                    onClicked: {
                                        const title = panel.titleOf(draftCard.modelData)
                                        drafts.discard(draftCard.modelData.target)
                                        panel.conversation.note(qsTr("Discarded the draft for %1.").arg(title))
                                    }
                                }

                                Button {
                                    id: draftApply

                                    objectName: "aiDraftApply"
                                    tiny: true
                                    tone: "primary"
                                    text: qsTr("Apply")
                                    enabled: !draftCard.blocked

                                    readonly property bool screenApplied: panel.screenAwaiting
                                                                          && !panel.conversation.busy && enabled

                                    onScreenAppliedChanged: {
                                        if (screenApplied)
                                            Qt.callLater(() => draftApply.clicked())
                                    }
                                    Component.onCompleted: {
                                        if (screenApplied)
                                            Qt.callLater(() => draftApply.clicked())
                                    }
                                    onClicked: {
                                        const title = panel.titleOf(draftCard.modelData)
                                        const problem = drafts.apply(draftCard.modelData.target)
                                        if (problem === "")
                                            panel.conversation.note(qsTr("Applied the draft to %1.").arg(title))
                                        else
                                            draftCard.problem = problem
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    InlineAlert {
        id: setupToContinue

        objectName: "aiSetupToContinue"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: panel.padH
        visible: !AiAssistant.ready && panel.conversation.count > 0
        compact: true
        tone: AiAssistant.providerMissing ? "warn" : "info"
        title: qsTr("Set up the AI assistant to go on with this conversation")
        detail: AiAssistant.providerMissing ? AiAssistant.missing : ""
        actionText: qsTr("Open settings")
        onActionTriggered: AiAssistant.openSettings()
    }

    Item {
        id: composer

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        visible: AiAssistant.ready
        height: composerColumn.implicitHeight + Theme.space.sm + Theme.space.xxs + Theme.space.md

        Rectangle {
            width: parent.width
            height: Theme.size.stroke
            color: Theme.glass.divider
        }

        Column {
            id: composerColumn

            x: Theme.space.md
            y: Theme.space.sm + Theme.space.xxs
            width: parent.width - 2 * Theme.space.md
            spacing: Theme.space.sm

            Text {
                objectName: "aiChatProblem"
                width: parent.width
                visible: AiChats.problem !== ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: AiChats.problem
                color: Theme.colors.warningText
                font: Theme.type.cap.font
            }

            Text {
                objectName: "aiAsking"
                visible: panel.conversation.asking
                width: parent.width
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: qsTr("Allow or refuse the change above, or press Stop.")
                color: Theme.colors.warningText
                font: Theme.type.cap.font
            }

            FieldFrame {
                objectName: "aiComposer"
                width: parent.width
                height: Math.max(Theme.size.aiInputMin, inputScroll.height + 2 * Theme.space.sm + Theme.space.xxs * 2)
                radius: Theme.radius.lg
                focused: prompt.activeFocus
                hovered: composerHover.hovered

                HoverHandler {
                    id: composerHover

                    cursorShape: Qt.IBeamCursor
                }

                TapHandler {
                    onTapped: prompt.forceActiveFocus()
                }

                Flickable {
                    id: inputScroll

                    x: Theme.space.md
                    y: Theme.space.sm + Theme.space.xxs
                    width: parent.width - 2 * Theme.space.md
                    height: Math.min(prompt.contentHeight, panel.inputMost)
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    contentWidth: width
                    contentHeight: prompt.contentHeight

                    T.ScrollBar.vertical: ScrollBar {}

                    function follow(cursor: rect) {
                        if (cursor.y < inputScroll.contentY)
                            inputScroll.contentY = cursor.y
                        else if (cursor.y + cursor.height > inputScroll.contentY + inputScroll.height)
                            inputScroll.contentY = cursor.y + cursor.height - inputScroll.height
                    }

                    TextEdit {
                        id: prompt

                        objectName: "aiInput"
                        width: inputScroll.width
                        textFormat: TextEdit.PlainText
                        wrapMode: TextEdit.Wrap
                        selectByMouse: true
                        color: Theme.colors.textPrimary
                        selectionColor: Theme.colors.accentLine
                        selectedTextColor: Theme.colors.textPrimary
                        font: Theme.type.text13.font
                        Accessible.name: qsTr("Message to the AI assistant")
                        Accessible.description: qsTr("Enter sends, Shift+Enter starts a new line")
                        Keys.onPressed: event => {
                            const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                            if (!enter || (event.modifiers & Qt.ShiftModifier) || prompt.preeditText !== "")
                                return
                            event.accepted = true
                            panel.submit()
                        }
                        onCursorRectangleChanged: inputScroll.follow(prompt.cursorRectangle)
                    }

                    Text {
                        width: parent.width
                        visible: prompt.length === 0 && prompt.preeditText === ""
                        textFormat: Text.PlainText
                        text: qsTr("Ask a question or describe a change…")
                        elide: Text.ElideRight
                        color: Theme.colors.textTertiary
                        font: Theme.type.text13.font
                    }
                }
            }

            Item {
                width: parent.width
                height: Math.max(modelPicker.implicitHeight, sendButton.implicitHeight)

                AiModelPicker {
                    id: modelPicker

                    objectName: "aiModelPicker"
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    conversation: panel.conversation
                    widest: parent.width - sendButton.width - Theme.space.sm
                }

                Button {
                    id: sendButton

                    objectName: "aiSend"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !panel.conversation.busy
                    small: true
                    tone: "primary"
                    iconName: "send"
                    description: qsTr("Send")
                    toolTip: qsTr("Enter sends, Shift+Enter starts a new line")
                    enabled: prompt.text.trim() !== ""
                    onClicked: panel.submit()
                }

                Button {
                    objectName: "aiStop"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: panel.conversation.busy
                    small: true
                    iconName: "stop"
                    description: qsTr("Stop")
                    toolTip: qsTr("Stop")
                    onClicked: panel.conversation.stop()
                }
            }
        }
    }

    AiDisclosureDialog {
        id: disclosure

        onAccepted: {
            AiAssistant.acknowledgeExplanation(disclosure.remember)
            const words = panel.pending
            panel.pending = ""
            if (words !== "")
                panel.deliver(words)
        }
        onRejected: panel.pending = ""
    }

    Dialog {
        id: diffDialog

        property string path
        property var lines: []

        objectName: "aiDiffDialog"
        iconName: "diff"
        width: Math.min(Theme.size.mcpDraftDialog,
                        (diffDialog.parent !== null ? diffDialog.parent.width : Theme.size.mcpDraftDialog)
                            - 2 * Theme.space.xxl)
        title: diffDialog.path
        acceptText: qsTr("Close")
        rejectText: ""

        Rectangle {
            width: parent.width
            height: diffList.height + 2 * Theme.space.sm
            radius: Theme.radius.thumb
            color: Theme.glass.codeBg

            ListView {
                id: diffList

                objectName: "aiDiffLines"
                x: Theme.space.md
                y: Theme.space.sm
                width: parent.width - 2 * Theme.space.md
                height: Math.min(contentHeight, Math.max(Theme.size.dialogListHeight, panel.Window.height / 2))
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: diffDialog.lines

                T.ScrollBar.vertical: ScrollBar {}

                delegate: Text {
                    id: diffLine

                    required property string modelData

                    width: ListView.view.width
                    textFormat: Text.PlainText
                    wrapMode: Text.WrapAnywhere
                    text: diffLine.modelData
                    color: panel.lineColor(diffLine.modelData)
                    font: Theme.type.codeBox.font
                    lineHeight: Theme.type.codeBox.lineHeight
                    lineHeightMode: Text.FixedHeight
                }
            }
        }
    }
}
