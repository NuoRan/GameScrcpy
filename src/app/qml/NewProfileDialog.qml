pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls
import GameScrcpy.App

Dialog {
    id: dialog

    property string serial
    property bool importable: false
    property var templates: []
    property int chosen: 0
    property string source: "template"
    property bool nameEdited: false
    property bool applyAfter: true
    property bool modelsAsked: false
    property string failure
    readonly property var mirrors: DeviceManager.mirrors
    readonly property var games: {
        const apps = []
        for (const mirror of mirrors) {
            if (mirror.app !== "" && !apps.includes(mirror.app))
                apps.push(mirror.app)
        }
        return apps
    }
    readonly property var gameChoices: [""].concat(games)
    readonly property string game: gameChoices[gameSelect.currentIndex] ?? ""
    readonly property var target: {
        if (serial !== "")
            return mirrors.find(mirror => mirror.serial === serial) ?? null
        const free = mirrors.filter(mirror => (mirror.editingId ?? "") === "" && (mirror.previewId ?? "") === "")
        return free.find(mirror => game !== "" && mirror.app === game) ?? free[0] ?? null
    }
    readonly property var current: templates[chosen] ?? null
    readonly property bool blankChosen: current !== null && current.controls === 0
    readonly property bool portrait: orientation.currentIndex === 1
    readonly property bool drafting: AiProfileDraft.state === "running"
    readonly property bool drafted: AiProfileDraft.state === "ready" && (AiProfileDraft.preview.afterKeys ?? null) !== null
    readonly property var services: ["openai", "openaiResponses", "anthropic"]
    readonly property var serviceLabels: ({ openai: qsTr("Compatible with OpenAI"),
                                            openaiResponses: qsTr("OpenAI Responses"),
                                            anthropic: qsTr("Anthropic") })
    readonly property string chosenService: services[serviceSelect.currentIndex] ?? "openai"
    readonly property real sideGap: Theme.space.lg + Theme.space.xxs
    readonly property real navWidth: Theme.size.newProfileNav
    readonly property real sideWidth: Theme.size.newProfileSide
    readonly property real room: parent ? parent.width - 2 * Theme.space.xxl : 0
    readonly property bool narrow: room > 0 && room < Theme.size.newProfileDialog
    readonly property real middleWidth: dialog.narrow ? scroller.width
                                                      : scroller.width - navWidth - sideWidth - 2 * sideGap
    readonly property real tileWidth: (dialog.middleWidth - 2 * Theme.space.sm) / 3
    readonly property string runningOn: mirrors.filter(mirror => game !== "" && mirror.app === game)
                                               .map(mirror => mirror.name).join(qsTr(", ", "list separator"))
    readonly property bool draftFailed: dialog.source === "ai" && AiProfileDraft.state === "failed"
    readonly property bool setupShown: (!AiProfileDraft.ready || dialog.draftFailed) && !dialog.drafted
    readonly property string problem: dialog.failure

    signal created(string id, bool editing)
    signal usedOn(string id, string serial, string name, string previous)
    signal importRequested()

    function start(app: string) {
        dialog.templates = ProfileLibrary.templates()
        dialog.failure = ""
        dialog.source = "template"
        dialog.chosen = Math.max(0, dialog.templates.findIndex(each => each.controls > 0))
        dialog.nameEdited = false
        dialog.applyAfter = true
        const at = dialog.gameChoices.indexOf(app)
        gameSelect.currentIndex = at >= 0 ? at : 0
        orientation.currentIndex = 0
        serviceSelect.currentIndex = Math.max(0, dialog.services.indexOf(AiAssistant.service))
        nameField.text = dialog.suggestedName()
        AiProfileDraft.discard()
        dialog.open()
    }

    function startDraft(app: string) {
        dialog.start(app)
        dialog.source = "ai"
        if (!dialog.nameEdited)
            nameField.text = dialog.suggestedName()
    }

    function choose(index: int) {
        dialog.chosen = index
        dialog.source = "template"
        if (!dialog.nameEdited)
            nameField.text = dialog.suggestedName()
    }

    function chooseKind(blank: bool) {
        const at = dialog.templates.findIndex(each => (each.controls === 0) === blank)
        if (at >= 0)
            dialog.choose(at)
    }

    function suggestedName(): string {
        const base = dialog.current === null || dialog.current.controls === 0 || dialog.source === "ai"
                     ? qsTr("New profile", "name of a new blank profile") : dialog.current.name
        const taken = ProfileLibrary.entries.map(entry => entry.name)
        if (!taken.includes(base))
            return base
        for (let number = 2; ; ++number) {
            const candidate = base + " " + number
            if (!taken.includes(candidate))
                return candidate
        }
    }

    function finish(id: string, applied: bool, previous: string) {
        const device = dialog.target
        dialog.close()
        if (applied && device !== null)
            dialog.usedOn(id, device.serial, device.name, previous)
        const editing = device !== null && DeviceManager.editProfile(device.serial, id)
        dialog.created(id, editing)
    }

    function create() {
        dialog.failure = ""
        if (dialog.current === null || nameField.text.trim() === "")
            return
        const device = dialog.applyAfter ? dialog.target : null
        if (device === null) {
            const id = ProfileLibrary.createFromTemplate(dialog.current.id, nameField.text, dialog.game,
                                                         dialog.portrait)
            if (id === "") {
                dialog.failure = qsTr("The profile could not be created.")
                return
            }
            dialog.finish(id, false, "")
            return
        }
        const made = ProfileLibrary.createAndApply(dialog.current.id, nameField.text, dialog.game, dialog.portrait,
                                                   device.serial)
        if ((made.id ?? "") === "") {
            dialog.failure = qsTr("The profile could not be created.")
            return
        }
        dialog.finish(made.id, made.applied === true, made.previous ?? "")
    }

    function draft() {
        dialog.failure = ""
        if (dialog.setupShown && !AiProfileDraft.configure(dialog.chosenService, addressField.text, keyField.text,
                                                           modelField.text)) {
            dialog.failure = qsTr("Fill in the service, the API key and the model.")
            return
        }
        keyField.clear()
        AiProfileDraft.draft(wish.text, nameField.text, dialog.game, dialog.portrait)
    }

    function adopt() {
        dialog.failure = ""
        const device = dialog.applyAfter ? dialog.target : null
        const before = device !== null ? (device.profileId ?? "") : ""
        const id = AiProfileDraft.adopt()
        if (id === "")
            return
        if (device === null) {
            dialog.finish(id, false, "")
            return
        }
        const previous = ProfileLibrary.applyAfterCreate(device.serial, id)
        dialog.finish(id, previous === before, previous)
    }

    function fetchModels() {
        const values = { "assistant.service": dialog.chosenService }
        if (addressField.text.trim() !== "")
            values["assistant." + dialog.chosenService + ".address"] = addressField.text.trim()
        AppSettings.setValues(values)
        if (keyField.text.trim() !== "" && AiAssistant.saveKey(keyField.text))
            keyField.clear()
        dialog.modelsAsked = true
        AiAssistant.fetchModels()
    }

    function primaryAction() {
        if (dialog.source === "template") {
            if (createButton.enabled)
                dialog.create()
        } else if (dialog.source === "ai") {
            if (dialog.drafted)
                dialog.adopt()
            else if (!dialog.drafting && draftProfileButton.enabled)
                dialog.draft()
        }
    }

    title: qsTr("New profile")
    subtitle: [dialog.game, dialog.runningOn].filter(part => part !== "").join(" · ")
    iconName: "layers"
    tone: "orange"
    implicitWidth: Math.min(Theme.size.newProfileDialog, dialog.room > 0 ? dialog.room : Theme.size.newProfileDialog)
    onClosed: {
        dialog.modelsAsked = false
        modelsMenu.close()
        if (dialog.drafting)
            AiProfileDraft.cancel()
    }

    Connections {
        target: AiAssistant

        function onModelsChanged() {
            if (dialog.visible && dialog.modelsAsked && AiAssistant.modelsState !== "running") {
                dialog.modelsAsked = false
                if (AiAssistant.models.length > 0)
                    modelsMenu.open()
            }
        }
    }

    footer: Item {
        implicitHeight: buttons.implicitHeight + Theme.size.dialogFootTop + Theme.size.dialogFootBottom

        Button {
            objectName: "redraft"
            anchors.left: parent.left
            anchors.leftMargin: Theme.size.dialogPadding
            y: Theme.size.dialogFootTop
            visible: dialog.source === "ai" && dialog.drafted
            small: true
            tone: "ghost"
            iconName: "refresh"
            text: qsTr("Draft again")
            onClicked: AiProfileDraft.discard()
        }

        Row {
            id: buttons

            anchors.right: parent.right
            anchors.rightMargin: Theme.size.dialogPadding
            y: Theme.size.dialogFootTop
            spacing: Theme.space.sm

            Button {
                objectName: "reject"
                small: true
                text: qsTr("Cancel")
                onClicked: dialog.reject()
            }

            Button {
                id: createButton

                objectName: "accept"
                visible: dialog.source === "template"
                small: true
                tone: "primary"
                text: dialog.target !== null && dialog.applyAfter ? qsTr("Create and edit") : qsTr("Create")
                enabled: dialog.current !== null && nameField.text.trim() !== ""
                onClicked: dialog.create()
            }

            Button {
                id: draftProfileButton

                objectName: "draftProfile"
                visible: dialog.source === "ai" && !dialog.drafted
                small: true
                tone: dialog.drafting ? "secondary" : "primary"
                iconName: dialog.drafting ? "" : "sparkles"
                text: dialog.drafting ? qsTr("Stop") : qsTr("Draft")
                enabled: dialog.drafting || (wish.text.trim() !== "" && nameField.text.trim() !== "")
                onClicked: {
                    if (dialog.drafting)
                        AiProfileDraft.cancel()
                    else
                        dialog.draft()
                }
            }

            Button {
                objectName: "adoptDraft"
                visible: dialog.source === "ai" && dialog.drafted
                small: true
                tone: "primary"
                text: dialog.target !== null && dialog.applyAfter ? qsTr("Use and edit") : qsTr("Use this draft")
                onClicked: dialog.adopt()
            }

            Button {
                objectName: "installCommunity"
                visible: dialog.source === "community"
                small: true
                tone: "primary"
                text: qsTr("Install")
                enabled: false
            }
        }
    }

    component FieldLabel: Text {
        width: parent ? parent.width : 0
        textFormat: Text.PlainText
        color: Theme.colors.textSecondary
        font: Theme.type.cap.font
    }

    component SourceItem: ListRow {
        id: sourceItem

        property string badge

        width: parent ? parent.width : implicitWidth
        height: Theme.size.settingCompact
        focusPolicy: Qt.StrongFocus
        opacity: enabled ? 1 : Theme.disabledOpacity
        Accessible.role: Accessible.PageTab
        Accessible.name: sourceItem.badge !== "" ? qsTr("%1 (%2)").arg(sourceItem.text).arg(sourceItem.badge)
                                                 : sourceItem.text
        Keys.onReturnPressed: sourceItem.clicked()
        Keys.onEnterPressed: sourceItem.clicked()

        Chip {
            visible: sourceItem.badge !== ""
            text: sourceItem.badge
        }
    }

    Flickable {
        id: scroller

        width: dialog.availableWidth
        implicitHeight: dialog.narrow ? Math.min(body.implicitHeight, Theme.size.newProfileBody) : Theme.size.newProfileBody
        height: implicitHeight
        contentWidth: width
        contentHeight: body.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: ScrollBar {}

        Flow {
            id: body

            width: scroller.width
            spacing: dialog.sideGap

            Column {
                objectName: "profileSources"
                width: dialog.narrow ? body.width : dialog.navWidth
                spacing: Theme.space.sm - Theme.space.xxs

                SourceItem {
                    objectName: "sourceTemplate"
                    iconName: "layout"
                    text: qsTr("From a template")
                    current: dialog.source === "template" && !dialog.blankChosen
                    onClicked: dialog.chooseKind(false)
                }

                SourceItem {
                    objectName: "sourceAi"
                    iconName: "sparkles"
                    text: qsTr("Draft with AI")
                    current: dialog.source === "ai"
                    onClicked: {
                        dialog.source = "ai"
                        if (!dialog.nameEdited)
                            nameField.text = dialog.suggestedName()
                    }
                }

                SourceItem {
                    objectName: "sourceCommunity"
                    iconName: "github"
                    text: qsTr("Community profiles")
                    badge: qsTr("Coming soon")
                    current: dialog.source === "community"
                    onClicked: dialog.source = "community"
                }

                SourceItem {
                    objectName: "sourceBlank"
                    iconName: "plus"
                    text: qsTr("Blank")
                    current: dialog.source === "template" && dialog.blankChosen
                    onClicked: dialog.chooseKind(true)
                }

                SourceItem {
                    objectName: "importProfile"
                    visible: dialog.importable
                    iconName: "import"
                    text: qsTr("Import from file…")
                    onClicked: {
                        dialog.close()
                        dialog.importRequested()
                    }
                }
            }

            Grid {
                objectName: "templates"
                visible: dialog.source === "template"
                columns: 3
                spacing: Theme.space.sm

                Repeater {
                    model: dialog.templates

                    delegate: T.AbstractButton {
                        id: tile

                        required property var modelData
                        required property int index
                        readonly property bool selected: index === dialog.chosen
                        readonly property bool blank: modelData.controls === 0

                        objectName: "templateTile"
                        width: dialog.tileWidth
                        implicitHeight: Theme.size.templateThumb + tileLabel.implicitHeight
                        padding: 0
                        hoverEnabled: true
                        focusPolicy: Qt.StrongFocus
                        Accessible.role: Accessible.RadioButton
                        Accessible.name: modelData.name
                        Accessible.description: modelData.controls === 0
                                                ? qsTr("No keys yet")
                                                : modelData.includes.join(" · ")
                        Accessible.checkable: true
                        Accessible.checked: selected
                        checked: selected
                        Keys.onReturnPressed: tile.clicked()
                        Keys.onEnterPressed: tile.clicked()
                        onClicked: dialog.choose(index)
                        onDoubleClicked: {
                            dialog.choose(index)
                            dialog.create()
                        }

                        background: Item {
                            GlassPanel {
                                anchors.fill: parent
                                level: GlassPanel.Card
                                radius: Theme.radius.lg
                                hovered: tile.hovered
                            }

                            Rectangle {
                                anchors.fill: parent
                                anchors.margins: -Theme.size.strokeBold
                                visible: tile.selected
                                radius: Theme.radius.lg + Theme.size.strokeBold
                                color: "transparent"
                                border.width: Theme.size.strokeBold
                                border.color: Theme.colors.accent
                            }

                            FocusRing {
                                visible: tile.visualFocus
                                baseRadius: Theme.radius.lg
                            }
                        }

                        contentItem: Column {
                            Item {
                                width: tile.width
                                height: Theme.size.templateThumb

                                MappingPreview {
                                    anchors.fill: parent
                                    visible: !tile.blank
                                    topOnly: true
                                    radius: Theme.radius.lg
                                    markers: dialog.portrait ? tile.modelData.portraitMarkers : tile.modelData.markers
                                    portrait: dialog.portrait
                                }

                                Rectangle {
                                    anchors.fill: parent
                                    visible: tile.blank
                                    topLeftRadius: Theme.radius.lg
                                    topRightRadius: Theme.radius.lg
                                    color: Theme.glass.well

                                    Icon {
                                        anchors.centerIn: parent
                                        name: "plus"
                                        color: Theme.colors.textTertiary
                                    }
                                }
                            }

                            Text {
                                id: tileLabel

                                width: tile.width
                                leftPadding: Theme.space.md - Theme.space.xxs
                                rightPadding: Theme.space.md - Theme.space.xxs
                                topPadding: Theme.space.sm
                                bottomPadding: Theme.space.sm
                                textFormat: Text.PlainText
                                text: tile.modelData.name
                                color: Theme.colors.textPrimary
                                font: Theme.type.label.font
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }

            Column {
                objectName: "communitySource"
                visible: dialog.source === "community"
                width: dialog.middleWidth
                spacing: Theme.space.md

                Row {
                    width: parent.width
                    spacing: Theme.space.sm

                    SearchField {
                        width: parent.width - soonChip.width - parent.spacing
                        enabled: false
                        placeholderText: qsTr("Search profile packs on GitHub")
                    }

                    Chip {
                        id: soonChip

                        anchors.verticalCenter: parent.verticalCenter
                        tone: "info"
                        text: qsTr("Coming soon")
                    }
                }

                Text {
                    width: parent.width
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    text: qsTr("Profile packs shared on GitHub will be listed here with their repository, author, game "
                               + "and stars. Before installing one you will see its keys and the permissions it needs.")
                    color: Theme.colors.textSecondary
                    font: Theme.type.small.font
                }
            }

            Column {
                objectName: "aiDraftSource"
                visible: dialog.source === "ai"
                width: dialog.middleWidth
                spacing: Theme.space.md

                InlineAlert {
                    objectName: "aiDraftSetupNote"
                    width: parent.width
                    visible: !AiProfileDraft.ready && !dialog.drafted && !dialog.draftFailed
                    tone: "info"
                    compact: true
                    iconName: "sparkles"
                    title: qsTr("Set up an AI model")
                }

                InlineAlert {
                    objectName: "aiDraftFailure"
                    width: parent.width
                    visible: dialog.draftFailed
                    tone: "bad"
                    compact: true
                    title: qsTr("The draft could not be made")
                    detail: AiProfileDraft.problem
                }

                Card {
                    objectName: "aiDraftSetup"
                    width: parent.width
                    visible: dialog.setupShown
                    padding: Theme.space.md + Theme.space.xxs

                    Grid {
                        id: setupGrid

                        width: parent.width
                        columns: 2
                        columnSpacing: Theme.space.md
                        rowSpacing: Theme.space.md - Theme.space.xxs

                        Column {
                            width: (setupGrid.width - setupGrid.columnSpacing) / 2
                            spacing: Theme.space.xs + Theme.size.stroke

                            FieldLabel {
                                text: qsTr("Service")
                            }

                            Select {
                                id: serviceSelect

                                objectName: "aiDraftService"
                                width: parent.width
                                model: dialog.services.map(name => dialog.serviceLabels[name])
                                Accessible.name: qsTr("Service")
                                onActivated: index => currentIndex = index
                            }
                        }

                        Column {
                            width: (setupGrid.width - setupGrid.columnSpacing) / 2
                            spacing: Theme.space.xs + Theme.size.stroke

                            FieldLabel {
                                text: qsTr("Address")
                            }

                            TextField {
                                id: addressField

                                objectName: "aiDraftAddress"
                                width: parent.width
                                mono: true
                                placeholderText: dialog.chosenService === AiAssistant.service
                                                 ? AiAssistant.defaultAddress : ""
                                Accessible.name: qsTr("Address")
                                onAccepted: dialog.primaryAction()
                            }
                        }

                        Column {
                            width: (setupGrid.width - setupGrid.columnSpacing) / 2
                            spacing: Theme.space.xs + Theme.size.stroke

                            FieldLabel {
                                text: qsTr("API key")
                            }

                            TextField {
                                id: keyField

                                objectName: "aiDraftKey"
                                width: parent.width
                                mono: true
                                echoMode: TextInput.Password
                                placeholderText: AiAssistant.hasKey && dialog.chosenService === AiAssistant.service
                                                 ? qsTr("Saved") : ""
                                Accessible.name: qsTr("API key")
                                onAccepted: dialog.primaryAction()
                            }
                        }

                        Column {
                            width: (setupGrid.width - setupGrid.columnSpacing) / 2
                            spacing: Theme.space.xs + Theme.size.stroke

                            FieldLabel {
                                text: qsTr("Model")
                            }

                            Row {
                                width: parent.width
                                spacing: Theme.space.sm - Theme.space.xxs

                                TextField {
                                    id: modelField

                                    objectName: "aiDraftModel"
                                    width: parent.width - fetchButton.width - parent.spacing
                                    Accessible.name: qsTr("Model")
                                    onAccepted: dialog.primaryAction()

                                    Menu {
                                        id: modelsMenu

                                        objectName: "aiDraftModels"
                                        y: modelField.height + Theme.space.xs
                                        width: Math.max(modelField.width, implicitWidth)

                                        Instantiator {
                                            model: AiAssistant.models

                                            delegate: MenuItem {
                                                id: modelItem

                                                required property string modelData

                                                text: AiAssistant.modelNames[modelItem.modelData] ?? modelItem.modelData
                                                onTriggered: modelField.text = modelItem.modelData
                                            }

                                            onObjectAdded: (index, object) => modelsMenu.insertItem(index, object as Item)
                                            onObjectRemoved: (index, object) => modelsMenu.removeItem(object as Item)
                                        }
                                    }
                                }

                                Button {
                                    id: fetchButton

                                    objectName: "aiDraftFetch"
                                    anchors.verticalCenter: parent.verticalCenter
                                    small: true
                                    iconName: "refresh"
                                    text: qsTr("Get")
                                    enabled: AiAssistant.modelsState !== "running"
                                    onClicked: dialog.fetchModels()
                                }
                            }
                        }
                    }
                }

                Column {
                    width: parent.width
                    visible: !dialog.drafted
                    spacing: Theme.space.sm - Theme.space.xxs

                    FieldLabel {
                        text: qsTr("Describe the keys")
                    }

                    FieldFrame {
                        width: parent.width
                        height: Math.max(Theme.size.wishField, wish.contentHeight + 2 * Theme.space.sm)
                        radius: Theme.radius.md
                        focused: wish.activeFocus
                        hovered: wishHover.hovered

                        HoverHandler {
                            id: wishHover
                        }

                        TapHandler {
                            onTapped: wish.forceActiveFocus()
                        }

                        TextEdit {
                            id: wish

                            objectName: "aiDraftWish"
                            x: Theme.size.fieldPadding
                            y: Theme.space.sm
                            width: parent.width - 2 * x
                            enabled: !dialog.drafting
                            textFormat: TextEdit.PlainText
                            wrapMode: TextEdit.Wrap
                            selectByMouse: true
                            color: Theme.colors.textPrimary
                            selectionColor: Theme.colors.accentLine
                            selectedTextColor: Theme.colors.textPrimary
                            font: Theme.type.text13.font
                            Accessible.name: qsTr("Describe the keys")
                        }

                        Text {
                            x: wish.x
                            y: wish.y
                            width: wish.width
                            visible: wish.text === "" && !wish.activeFocus
                            textFormat: Text.PlainText
                            text: qsTr("For example: WASD to walk, left click to fire, right click to aim, R to reload, F to pick up")
                            color: Theme.colors.textTertiary
                            font: Theme.type.text13.font
                            wrapMode: Text.Wrap
                        }
                    }
                }

                Row {
                    visible: dialog.drafting
                    spacing: Theme.space.sm

                    Spinner {
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("Drafting the keys…")
                        color: Theme.colors.textSecondary
                        font: Theme.type.small.font
                    }
                }

                Column {
                    objectName: "aiDraftPreview"
                    visible: dialog.drafted
                    width: parent.width
                    spacing: Theme.space.sm

                    Text {
                        width: parent.width
                        textFormat: Text.PlainText
                        text: qsTr("%1 · %n key(s)", "", AiProfileDraft.preview.afterCount ?? 0)
                              .arg(AiProfileDraft.preview.name ?? "")
                        color: Theme.colors.textPrimary
                        font: Theme.type.label.font
                        elide: Text.ElideRight
                    }

                    DraftKeysPreview {
                        width: parent.width
                        keys: AiProfileDraft.preview.afterKeys ?? []
                        portrait: dialog.portrait
                    }
                }
            }

            Column {
                width: dialog.narrow ? body.width : dialog.sideWidth
                spacing: Theme.space.md - Theme.space.xxs

                FieldLabel {
                    text: qsTr("Name")
                }

                TextField {
                    id: nameField

                    objectName: "newProfileName"
                    width: parent.width
                    maximumLength: 64
                    selectByMouse: true
                    Accessible.name: qsTr("Name")
                    onTextEdited: dialog.nameEdited = true
                    onAccepted: dialog.primaryAction()
                }

                FieldLabel {
                    topPadding: Theme.space.xs
                    text: qsTr("Linked game")
                }

                Select {
                    id: gameSelect

                    objectName: "newProfileGame"
                    width: parent.width
                    model: dialog.gameChoices.map(app => app === "" ? qsTr("No game") : app)
                    Accessible.name: qsTr("Linked game")
                    onActivated: index => currentIndex = index
                }

                FieldLabel {
                    topPadding: Theme.space.xs
                    text: qsTr("Orientation")
                }

                SegmentedControl {
                    id: orientation

                    objectName: "newProfileOrientation"
                    small: true
                    model: [qsTr("Landscape"), qsTr("Portrait")]
                    Accessible.name: qsTr("Orientation")
                    onActivated: index => currentIndex = index
                }

                Text {
                    objectName: "templateIncludes"
                    width: parent.width
                    visible: dialog.source === "template" && text !== ""
                    topPadding: Theme.space.xs
                    textFormat: Text.PlainText
                    text: dialog.current === null ? ""
                          : dialog.current.controls === 0 ? qsTr("No keys yet")
                                                          : dialog.current.includes.join(" · ")
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                    wrapMode: Text.Wrap
                    maximumLineCount: 4
                    elide: Text.ElideRight
                }

                Checkbox {
                    objectName: "applyAfterCreate"
                    width: parent.width
                    visible: dialog.target !== null
                    topPadding: Theme.space.sm
                    text: dialog.target !== null ? qsTr("Use on %1 once created").arg(dialog.target.name) : ""
                    checkState: dialog.applyAfter ? Qt.Checked : Qt.Unchecked
                    onToggled: checked => dialog.applyAfter = checked
                }

                Text {
                    objectName: "newProfileFailure"
                    width: parent.width
                    visible: dialog.problem !== ""
                    textFormat: Text.PlainText
                    text: dialog.problem
                    color: Theme.colors.dangerText
                    font: Theme.type.cap.font
                    wrapMode: Text.Wrap
                }
            }
        }
    }
}
