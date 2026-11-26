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
    readonly property real tileWidth: Theme.size.previewLong + 2 * Theme.space.sm
    readonly property real tileGap: Theme.space.sm + Theme.space.xxs
    readonly property real middleWidth: 3 * tileWidth + 2 * tileGap
    readonly property real sideGap: Theme.space.xl + Theme.space.xxs
    readonly property real navWidth: Theme.size.fieldWidth
    readonly property real sideWidth: Theme.size.fieldWidth + Theme.space.x5l
    readonly property real room: parent ? parent.width - 2 * Theme.space.xxl : 0
    readonly property real wideWidth: navWidth + middleWidth + sideWidth + 2 * sideGap + leftPadding + rightPadding
    readonly property bool narrow: room > 0 && room < wideWidth
    readonly property real bodyLimit: (parent ? parent.height : 0) - 2 * Theme.space.x3l - implicitHeaderHeight
                                      - implicitFooterHeight - topPadding - bottomPadding
    readonly property string runningOn: mirrors.filter(mirror => game !== "" && mirror.app === game)
                                               .map(mirror => mirror.name).join(qsTr(", ", "list separator"))
    readonly property string problem: dialog.failure !== "" ? dialog.failure
                                      : dialog.source === "ai" && AiProfileDraft.state === "failed"
                                        ? AiProfileDraft.problem : ""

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
        if (!AiProfileDraft.ready && !AiProfileDraft.configure(dialog.chosenService, addressField.text, keyField.text,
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

    title: qsTr("New profile")
    subtitle: [dialog.game, dialog.runningOn].filter(part => part !== "").join(" · ")
    iconName: "layers"
    tone: "orange"
    implicitWidth: narrow ? Math.max(2 * tileWidth + tileGap, sideWidth, navWidth) + leftPadding + rightPadding
                          : wideWidth
    onClosed: {
        if (dialog.drafting)
            AiProfileDraft.cancel()
    }

    Connections {
        target: AiAssistant

        function onModelsChanged() {
            if (dialog.modelsAsked && AiAssistant.modelsState !== "running") {
                dialog.modelsAsked = false
                if (AiAssistant.models.length > 0)
                    modelsMenu.open()
            }
        }
    }

    footer: Item {
        implicitHeight: buttons.implicitHeight + 2 * Theme.space.xl

        Button {
            objectName: "redraft"
            anchors.left: parent.left
            anchors.leftMargin: Theme.space.xxl
            anchors.verticalCenter: parent.verticalCenter
            visible: dialog.source === "ai" && dialog.drafted
            tone: "ghost"
            iconName: "refresh-cw"
            text: qsTr("Draft again")
            onClicked: AiProfileDraft.discard()
        }

        Row {
            id: buttons

            anchors.right: parent.right
            anchors.rightMargin: Theme.space.xxl
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm

            Button {
                objectName: "reject"
                text: qsTr("Cancel")
                onClicked: dialog.reject()
            }

            Button {
                id: createButton

                objectName: "accept"
                visible: dialog.source === "template"
                tone: "primary"
                text: dialog.target !== null ? qsTr("Create and edit") : qsTr("Create")
                enabled: dialog.current !== null && nameField.text.trim() !== ""
                onClicked: dialog.create()
            }

            Button {
                objectName: "draftProfile"
                visible: dialog.source === "ai" && !dialog.drafted
                tone: dialog.drafting ? "default" : "primary"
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
                tone: "primary"
                text: dialog.target !== null ? qsTr("Use and edit") : qsTr("Use this draft")
                onClicked: dialog.adopt()
            }
        }
    }

    component Field: Column {
        id: field

        required property string label

        width: parent ? parent.width : implicitWidth
        spacing: Theme.space.xs + Theme.space.xxs

        Text {
            textFormat: Text.PlainText
            text: field.label
            color: Theme.colors.textPrimary
            font.pixelSize: Theme.type.label.size
            font.weight: Theme.type.label.weight
        }
    }

    component SourceItem: T.AbstractButton {
        id: sourceItem

        property string iconName
        property bool current: false
        property string badge

        width: parent ? parent.width : implicitWidth
        implicitHeight: Theme.size.listItem
        leftPadding: Theme.space.sm + Theme.space.xxs
        rightPadding: leftPadding
        spacing: Theme.space.sm + Theme.space.xxs
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        opacity: enabled ? 1 : Theme.disabledOpacity
        font.pixelSize: Theme.type.label.size
        font.weight: current ? Font.DemiBold : Font.Normal
        Accessible.role: Accessible.PageTab
        Accessible.name: sourceItem.badge !== "" ? qsTr("%1 (%2)").arg(sourceItem.text).arg(sourceItem.badge)
                                                 : sourceItem.text
        Accessible.selectable: true
        Accessible.selected: current
        Keys.onReturnPressed: sourceItem.clicked()
        Keys.onEnterPressed: sourceItem.clicked()

        contentItem: Item {
            implicitHeight: sourceLabel.implicitHeight

            Icon {
                id: sourceIcon

                anchors.verticalCenter: parent.verticalCenter
                name: sourceItem.iconName
                size: Theme.size.iconSmall
                color: sourceItem.current ? Theme.colors.accentText : Theme.colors.textSecondary
            }

            Text {
                id: sourceLabel

                anchors.left: sourceIcon.right
                anchors.leftMargin: sourceItem.spacing
                anchors.right: sourceBadge.visible ? sourceBadge.left : parent.right
                anchors.rightMargin: sourceBadge.visible ? Theme.space.xs : 0
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: sourceItem.text
                font: sourceItem.font
                elide: Text.ElideRight
                color: sourceItem.current || sourceItem.hovered ? Theme.colors.textPrimary
                                                                : Theme.colors.textSecondary
            }

            StatusPill {
                id: sourceBadge

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: sourceItem.badge !== ""
                text: sourceItem.badge
            }
        }

        background: Rectangle {
            id: sourceFace

            radius: Theme.radius.md
            color: sourceItem.current ? Theme.glass.navPill : "transparent"

            StateLayer {
                anchors.fill: parent
                radius: sourceFace.radius
                hovered: sourceItem.hovered && !sourceItem.current
                pressed: sourceItem.down
            }

            FocusRing {
                visible: sourceItem.visualFocus
                baseRadius: sourceFace.radius
            }
        }
    }

    Flickable {
        id: scroller

        width: dialog.availableWidth
        height: implicitHeight
        implicitHeight: dialog.bodyLimit > 0 ? Math.min(body.implicitHeight, dialog.bodyLimit) : body.implicitHeight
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
                spacing: Theme.space.xxs

                SourceItem {
                    objectName: "sourceTemplate"
                    iconName: "layout-grid"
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
                    enabled: false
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
                columns: dialog.narrow ? 2 : 3
                spacing: dialog.tileGap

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
                        implicitHeight: implicitContentHeight + topPadding + bottomPadding
                        padding: Theme.space.sm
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

                        background: Rectangle {
                            id: face

                            radius: Theme.radius.lg
                            color: Theme.colors.bgRaised
                            border.width: Theme.size.stroke
                            border.color: tile.selected ? Theme.colors.accent
                                                        : tile.hovered ? Theme.colors.strokeStrong : Theme.colors.strokeDefault

                            Rectangle {
                                anchors.fill: parent
                                anchors.margins: -Theme.size.fieldGlow
                                visible: tile.selected
                                radius: face.radius + Theme.size.fieldGlow
                                color: "transparent"
                                border.width: Theme.size.fieldGlow
                                border.color: Theme.colors.accentSubtle
                            }

                            FocusRing {
                                visible: tile.visualFocus
                                baseRadius: face.radius
                            }
                        }

                        contentItem: Column {
                            spacing: Theme.space.sm

                            Item {
                                width: parent.width
                                height: Theme.size.previewShort

                                MappingPreview {
                                    anchors.centerIn: parent
                                    markers: dialog.portrait ? tile.modelData.portraitMarkers : tile.modelData.markers
                                    portrait: dialog.portrait
                                }

                                Icon {
                                    anchors.centerIn: parent
                                    visible: tile.blank
                                    name: tile.modelData.icon
                                    size: Theme.size.iconLarge
                                    color: Theme.colors.textTertiary
                                }
                            }

                            Item {
                                width: parent.width
                                height: Math.max(Theme.size.iconSmall, label.implicitHeight)

                                Icon {
                                    id: glyph

                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: !tile.blank
                                    name: tile.modelData.icon
                                    size: Theme.size.iconSmall
                                    color: tile.selected ? Theme.colors.accentText : Theme.colors.textSecondary
                                }

                                Text {
                                    id: label

                                    anchors.left: tile.blank ? parent.left : glyph.right
                                    anchors.leftMargin: tile.blank ? 0 : Theme.space.xs + Theme.space.xxs
                                    anchors.right: count.left
                                    anchors.rightMargin: Theme.space.xs
                                    anchors.verticalCenter: parent.verticalCenter
                                    textFormat: Text.PlainText
                                    text: tile.modelData.name
                                    color: Theme.colors.textPrimary
                                    font.pixelSize: Theme.type.label.size
                                    font.weight: Theme.type.label.weight
                                    elide: Text.ElideRight
                                }

                                Text {
                                    id: count

                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    textFormat: Text.PlainText
                                    text: qsTr("%n key(s)", "", tile.modelData.controls)
                                    color: Theme.colors.textTertiary
                                    font.pixelSize: Theme.type.caption.size
                                }
                            }
                        }
                    }
                }
            }

            Column {
                objectName: "aiDraftSource"
                visible: dialog.source === "ai"
                width: dialog.narrow ? body.width : dialog.middleWidth
                spacing: Theme.space.lg

                Rectangle {
                    objectName: "aiDraftSetup"
                    visible: !AiProfileDraft.ready && !dialog.drafted
                    width: parent.width
                    height: setupColumn.implicitHeight + 2 * Theme.space.md
                    radius: Theme.radius.lg
                    color: Theme.colors.bgRaised
                    border.width: Theme.size.stroke
                    border.color: Theme.colors.strokeDefault

                    Column {
                        id: setupColumn

                        x: Theme.space.md
                        y: Theme.space.md
                        width: parent.width - 2 * Theme.space.md
                        spacing: Theme.space.md

                        Row {
                            spacing: Theme.space.sm

                            Icon {
                                anchors.verticalCenter: parent.verticalCenter
                                name: "sparkles"
                                size: Theme.size.iconSmall
                                color: Theme.colors.accentText
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                textFormat: Text.PlainText
                                text: qsTr("Set up an AI model")
                                color: Theme.colors.textPrimary
                                font.pixelSize: Theme.type.label.size
                                font.weight: Font.DemiBold
                            }
                        }

                        Grid {
                            columns: 2
                            columnSpacing: Theme.space.md
                            rowSpacing: Theme.space.md
                            width: parent.width

                            Field {
                                width: (setupColumn.width - Theme.space.md) / 2
                                label: qsTr("Service")

                                Select {
                                    id: serviceSelect

                                    objectName: "aiDraftService"
                                    width: parent.width
                                    model: dialog.services.map(name => dialog.serviceLabels[name])
                                    Accessible.name: qsTr("Service")
                                    onActivated: index => currentIndex = index
                                }
                            }

                            Field {
                                width: (setupColumn.width - Theme.space.md) / 2
                                label: qsTr("Address")

                                TextField {
                                    id: addressField

                                    objectName: "aiDraftAddress"
                                    width: parent.width
                                    mono: true
                                    placeholderText: dialog.chosenService === AiAssistant.service
                                                     ? AiAssistant.defaultAddress : ""
                                    Accessible.name: qsTr("Address")
                                }
                            }

                            Field {
                                width: (setupColumn.width - Theme.space.md) / 2
                                label: qsTr("API key")

                                TextField {
                                    id: keyField

                                    objectName: "aiDraftKey"
                                    width: parent.width
                                    echoMode: TextInput.Password
                                    placeholderText: AiAssistant.hasKey && dialog.chosenService === AiAssistant.service
                                                     ? qsTr("Saved") : ""
                                    Accessible.name: qsTr("API key")
                                }
                            }

                            Field {
                                width: (setupColumn.width - Theme.space.md) / 2
                                label: qsTr("Model")

                                Row {
                                    width: parent.width
                                    spacing: Theme.space.sm

                                    TextField {
                                        id: modelField

                                        objectName: "aiDraftModel"
                                        width: parent.width - fetchButton.width - parent.spacing
                                        Accessible.name: qsTr("Model")

                                        Menu {
                                            id: modelsMenu

                                            objectName: "aiDraftModels"
                                            y: modelField.height + Theme.space.xs
                                            width: Math.max(modelField.width, implicitWidth)

                                            Instantiator {
                                                model: AiAssistant.models

                                                delegate: MenuItem {
                                                    required property string modelData

                                                    text: AiAssistant.modelNames[modelData] ?? modelData
                                                    onTriggered: modelField.text = modelData
                                                }

                                                onObjectAdded: (index, object) => modelsMenu.insertItem(index, object as Item)
                                                onObjectRemoved: (index, object) => modelsMenu.removeItem(object as Item)
                                            }
                                        }
                                    }

                                    Button {
                                        id: fetchButton

                                        objectName: "aiDraftFetch"
                                        small: true
                                        iconName: "refresh-cw"
                                        text: qsTr("Get")
                                        enabled: AiAssistant.modelsState !== "running"
                                        onClicked: dialog.fetchModels()
                                    }
                                }
                            }
                        }
                    }
                }

                Field {
                    visible: !dialog.drafted
                    label: qsTr("Describe the keys")

                    FieldFrame {
                        width: parent.width
                        height: Math.max(Theme.size.previewShort, wish.contentHeight + 2 * Theme.space.sm)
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
                            x: Theme.space.md
                            y: Theme.space.sm
                            width: parent.width - 2 * Theme.space.md
                            enabled: !dialog.drafting
                            textFormat: TextEdit.PlainText
                            wrapMode: TextEdit.Wrap
                            selectByMouse: true
                            color: Theme.colors.textPrimary
                            selectionColor: Theme.colors.accentLine
                            selectedTextColor: Theme.colors.textPrimary
                            font.pixelSize: Theme.type.label.size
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
                            font.pixelSize: Theme.type.label.size
                            wrapMode: Text.Wrap
                        }
                    }
                }

                Row {
                    visible: dialog.drafting
                    spacing: Theme.space.sm

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: "sparkles"
                        size: Theme.size.iconSmall
                        color: Theme.colors.accentText
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("Drafting the keys…")
                        color: Theme.colors.textSecondary
                        font.pixelSize: Theme.type.label.size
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
                        font.pixelSize: Theme.type.label.size
                        font.weight: Theme.type.label.weight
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
                spacing: Theme.space.lg

                Field {
                    label: qsTr("Name")

                    TextField {
                        id: nameField

                        objectName: "newProfileName"
                        width: parent.width
                        maximumLength: 64
                        selectByMouse: true
                        Accessible.name: qsTr("Name")
                        onTextEdited: dialog.nameEdited = true
                        onAccepted: {
                            if (dialog.source === "template" && createButton.enabled)
                                dialog.create()
                        }
                    }
                }

                Field {
                    label: qsTr("Linked game")

                    Select {
                        id: gameSelect

                        objectName: "newProfileGame"
                        width: parent.width
                        model: dialog.gameChoices.map(app => app === "" ? qsTr("No game") : app)
                        Accessible.name: qsTr("Linked game")
                        onActivated: index => currentIndex = index
                    }
                }

                Field {
                    label: qsTr("Orientation")

                    SegmentedControl {
                        id: orientation

                        objectName: "newProfileOrientation"
                        model: [qsTr("Landscape"), qsTr("Portrait")]
                        Accessible.name: qsTr("Orientation")
                        onActivated: index => currentIndex = index
                    }
                }

                Field {
                    visible: dialog.source === "template"
                    label: qsTr("Template includes")

                    Text {
                        objectName: "templateIncludes"
                        width: parent.width
                        textFormat: Text.PlainText
                        text: dialog.current === null ? ""
                              : dialog.current.controls === 0 ? qsTr("No keys yet")
                                                              : dialog.current.includes.join(" · ")
                        color: Theme.colors.textSecondary
                        font.pixelSize: Theme.type.caption.size
                        wrapMode: Text.Wrap
                        maximumLineCount: 4
                        elide: Text.ElideRight
                    }
                }

                Checkbox {
                    objectName: "applyAfterCreate"
                    width: parent.width
                    visible: dialog.target !== null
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
                    font.pixelSize: Theme.type.caption.size
                    wrapMode: Text.Wrap
                }
            }
        }
    }
}
