pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: page

    property string failure
    property string removalFailed: ""
    property string filter: "all"
    property string fresh
    property int tourBaseProfiles: 0
    property var converting: []
    readonly property var profiles: ProfileLibrary.entries
    readonly property var mirrors: DeviceManager.mirrors
    readonly property var running: runningApps("")
    readonly property string query: search.text.trim().toLowerCase()
    readonly property int gap: Theme.space.md
    property string chosen
    readonly property var chosenEntry: page.profiles.find(entry => entry.id === page.chosen) ?? null
    readonly property bool detailShown: page.chosenEntry !== null && page.width >= Theme.size.detailPageMin
    readonly property real listWidth: page.detailShown ? page.width - Theme.size.profileDetail : page.width
    readonly property var inUse: page.profiles.filter(entry => page.mirrors.some(mirror => mirror.profileId === entry.id))
    readonly property int columns: Math.max(1, Math.min(4, Math.floor((content.width + gap) / (Theme.size.profileCardMin + gap))))
    readonly property real cardWidth: (content.width - (columns - 1) * gap) / columns
    readonly property var gameProfiles: profiles.filter(entry => running.includes(entry.app))
    readonly property var contributed: profiles.filter(entry => entry.readOnly)
    readonly property var troubled: profiles.filter(entry => entry.error !== "" || entry.warnings > 0)
    readonly property var shown: page.filter === "deleted" ? [] : profiles.filter(entry => page.matches(entry) && page.passes(entry))
    signal notify(string message, string tone)

    ScrollReveal {
        id: reveal

        view: content
        margin: Theme.space.lg
        onFinished: reached => {
            if (reached)
                page.fresh = ""
        }
    }

    function failed(message: string) {
        if (ProfileLibrary.lastWriteBusy())
            page.notify(qsTr("Not saved: another program is using the file"), "bad")
        else
            page.failure = message
    }

    function importUrls(urls: var) {
        page.importChecked(urls, false)
    }

    function importChecked(urls: var, allowLogic: bool) {
        page.importRouted(urls, allowLogic, "")
    }

    function openImport() {
        importDialog.nameFilters = Converters.importFilters("profile", qsTr("Key mapping profiles (*.json *.gsprofile)"))
        DialogFolders.open(importDialog, "profiles")
    }

    function importRouted(urls: var, allowLogic: bool, chosen: string) {
        page.failure = ""
        const own = []
        const converted = []
        for (let i = 0; i < urls.length; ++i) {
            if (Converters.importerFor("profile", urls[i], chosen) === "")
                own.push(urls[i])
            else
                converted.push(urls[i])
        }
        if (converted.length > 0) {
            page.converting = page.converting.concat([Converters.importProfiles(converted, chosen)])
            page.notify(qsTr("Converting %n file(s)…", "", converted.length), "info")
        }
        if (own.length > 0)
            page.showImport(ProfileLibrary.importFiles(own, allowLogic))
    }

    function showImport(result: var) {
        if (result.failed.length > 0) {
            const first = result.failed[0]
            page.failure = qsTr("Could not import %1: %2").arg(first.file).arg(first.reason)
        }
        if (result.imported.length === 1)
            page.notify(qsTr("Imported %1").arg(result.imported[0]), "ok")
        else if (result.imported.length > 1)
            page.notify(qsTr("Imported %n profile(s)", "", result.imported.length), "ok")
        if ((result.logic ?? []).length > 0)
            logicImport.ask(result.logic)
    }

    function usersOf(profileId: string): var {
        return page.mirrors.filter(mirror => mirror.profileId === profileId)
    }

    function runningApps(except: string): var {
        const apps = []
        for (const mirror of page.mirrors) {
            if (mirror.app !== "" && mirror.app !== except && !apps.includes(mirror.app))
                apps.push(mirror.app)
        }
        return apps
    }

    function matches(entry: var): bool {
        return query === "" || entry.name.toLowerCase().includes(query) || entry.app.toLowerCase().includes(query)
    }

    function passes(entry: var): bool {
        if (filter === "game")
            return running.includes(entry.app)
        if (filter === "mine")
            return !entry.readOnly
        if (filter === "extension")
            return entry.readOnly
        if (filter === "problems")
            return entry.error !== "" || entry.warnings > 0
        return true
    }

    function conflictText(conflicts: var): string {
        if (conflicts.length !== 1)
            return qsTr("%n item(s) changed by more than one extension", "", conflicts.length)
        const by = conflicts[0].by
        if (by.length === 2)
            return qsTr("%1 and %2 both change %3").arg(by[0]).arg(by[1]).arg(conflicts[0].id)
        return qsTr("%1 all change %2").arg(by.join(qsTr(", ", "list separator"))).arg(conflicts[0].id)
    }

    function link(entry: var, app: string) {
        page.failure = ""
        if (!ProfileLibrary.setApp(entry.id, app))
            page.failed(qsTr("Could not change %1.").arg(entry.name))
        else if (app !== "")
            page.notify(qsTr("%1 will be used whenever %2 is open").arg(entry.name).arg(app), "ok")
    }

    function startRename(entry: var) {
        page.failure = ""
        renameDialog.start(entry.id, entry.name)
    }

    function changedText(when: var): string {
        if (!(when instanceof Date) || isNaN(when.getTime()))
            return ""
        const now = new Date()
        const today = new Date(now.getFullYear(), now.getMonth(), now.getDate())
        const day = new Date(when.getFullYear(), when.getMonth(), when.getDate())
        const days = Math.round((today.getTime() - day.getTime()) / 86400000)
        const time = Qt.formatTime(when, "HH:mm")
        if (days === 0)
            return qsTr("Changed today %1").arg(time)
        if (days === 1)
            return qsTr("Changed yesterday %1").arg(time)
        return qsTr("Changed %1").arg(Qt.formatDate(when, "MM-dd"))
    }

    function gameOf(entry: var): string {
        return entry.app !== "" ? entry.app : qsTr("No game linked")
    }

    function describe(entry: var): string {
        const parts = [page.gameOf(entry), entry.portrait ? qsTr("Portrait") : qsTr("Landscape")]
        const changed = changedText(entry.modified)
        if (changed !== "")
            parts.push(changed)
        return parts.join(" · ")
    }

    function detailText(entry: var): string {
        const parts = [page.gameOf(entry), entry.portrait ? qsTr("Portrait") : qsTr("Landscape"),
                       qsTr("%n key(s)", "", entry.controls ?? 0)]
        const changed = changedText(entry.modified)
        if (changed !== "")
            parts.push(changed)
        return parts.join(" · ")
    }

    function suffixOf(entry: var): string {
        const shownName = String(entry.displayName ?? entry.name)
        return shownName.startsWith(entry.name) ? shownName.substring(entry.name.length).trim() : ""
    }

    function duplicate(entry: var) {
        page.failure = ""
        if (entry.readOnly)
            copyToMine.ask("profile", entry.id, entry.name)
        else
            page.copyProfile(entry.id, entry.name, false)
    }

    function copyProfile(id: string, name: string, contributed: bool) {
        page.failure = ""
        if (ProfileLibrary.duplicate(id) === "")
            page.failed(qsTr("Could not duplicate %1.").arg(name))
        else if (contributed)
            page.notify(qsTr("Copied %1 to your profiles").arg(name), "ok")
    }

    function startExport(entry: var) {
        page.failure = ""
        exportChoice.start(entry)
    }

    function confirmRemoval(entry: var) {
        page.failure = ""
        page.removalFailed = ""
        if (ProfileLibrary.remove(entry.id))
            return
        if (ProfileLibrary.lastWriteBusy())
            page.notify(qsTr("Not saved: another program is using the file"), "bad")
        else
            page.removalFailed = entry.id
    }

    function confirmRestore(entry: var) {
        page.failure = ""
        restoreDialog.profileId = entry.id
        restoreDialog.profileName = entry.name
        restoreDialog.extensionName = entry.extensionName ?? ""
        restoreDialog.open()
    }

    function edit(entry: var, phone: var) {
        if (phone !== null) {
            DeviceManager.editProfile(phone.serial, entry.id)
            return
        }
        if (!DeviceManager.openProfileEditor(entry.id))
            page.failed(qsTr("%1 cannot be opened.").arg(entry.name))
    }

    function openLogic(entry: var) {
        const problem = DeviceManager.openLogic(entry.id)
        if (problem !== "")
            page.notify(problem, "warn")
    }

    function openVision(entry: var) {
        const problem = DeviceManager.openVisionWorkbench("", entry.id)
        if (problem !== "")
            page.notify(problem, "warn")
    }

    function openMenu(entry: var, source: Item, at: point) {
        cardMenu.entry = entry
        const spot = source.mapToItem(page, at.x, at.y)
        cardMenu.popup(page, spot.x, spot.y)
    }

    function startNewProfile() {
        page.failure = ""
        newProfileDialog.start(page.running.length > 0 ? page.running[0] : "")
    }

    function startNewProfileFrom(source: string) {
        page.startNewProfile()
        newProfileDialog.source = source
    }

    function showProfile(id: string) {
        page.filter = "all"
        search.clear()
        page.fresh = id
        page.chosen = id
    }

    function showCreated(id: string, editing: bool) {
        if (editing)
            return
        page.filter = "all"
        search.clear()
        page.fresh = id
        const entry = page.profiles.find(each => each.id === id)
        if (entry !== undefined)
            page.notify(qsTr("Created %1").arg(entry.name), "ok")
    }

    function revealFresh(card: Item) {
        reveal.request(card)
    }

    function forgetUnshownFresh() {
        if (page.fresh === "" || page.shown.some(entry => entry.id === page.fresh))
            return
        page.fresh = ""
    }

    onShownChanged: page.forgetUnshownFresh()

    function keepChoice() {
        if (page.chosenEntry !== null || page.profiles.length === 0)
            return
        page.chosen = (page.inUse[0] ?? page.profiles[0]).id
    }

    onProfilesChanged: page.keepChoice()
    Component.onCompleted: page.keepChoice()

    onVisibleChanged: {
        if (!visible)
            fresh = ""
    }

    onRunningChanged: {
        if (filter === "game" && running.length === 0)
            filter = "all"
    }

    onContributedChanged: {
        if ((filter === "mine" || filter === "extension") && contributed.length === 0)
            filter = "all"
    }

    onTroubledChanged: {
        if (filter === "problems" && troubled.length === 0)
            filter = "all"
    }

    Connections {
        target: Trash

        function onChanged() {
            if (page.filter === "deleted" && Trash.count === 0)
                page.filter = "all"
        }
    }

    component Thumb: MappingPreview {
        property var entry: null

        markers: entry !== null ? entry.markers ?? [] : []
        portrait: false
    }

    component DetailRow: T.AbstractButton {
        id: row

        property string iconName
        property string title
        property string note
        property bool warn: false

        width: parent ? parent.width : 0
        implicitHeight: Theme.size.visionRow
        hoverEnabled: true
        opacity: enabled ? 1 : Theme.disabledOpacity
        Accessible.name: row.title
        Accessible.description: row.note

        background: Rectangle {
            radius: Theme.radius.md
            color: row.down ? Theme.colors.statePress : row.hovered ? Theme.colors.stateHover : "transparent"
        }

        contentItem: Item {
            Tile {
                id: rowTile

                x: Theme.space.md - Theme.space.xxs
                anchors.verticalCenter: parent.verticalCenter
                small: true
                iconName: row.iconName
                tone: "slate"
            }

            Column {
                anchors.left: rowTile.right
                anchors.leftMargin: Theme.space.md - Theme.space.xxs
                anchors.right: rowChevron.left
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
                    visible: text !== ""
                    textFormat: Text.PlainText
                    text: row.note
                    elide: Text.ElideRight
                    color: row.warn ? Theme.colors.warningText : Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }
            }

            Icon {
                id: rowChevron

                anchors.right: parent.right
                anchors.rightMargin: Theme.space.md - Theme.space.xxs
                anchors.verticalCenter: parent.verticalCenter
                name: "cr"
                color: Theme.colors.textTertiary
            }
        }
    }

    component LabelRow: Item {
        id: labelRow

        property string label
        default property alias content: holder.data
        readonly property real lineHeight: holder.height

        width: parent ? parent.width : 0
        implicitHeight: Math.max(Theme.size.buttonSmall + Theme.space.sm - Theme.space.xxs, holder.childrenRect.height)

        Text {
            id: rowLabel

            anchors.verticalCenter: parent.verticalCenter
            width: Theme.size.profileDetailLabel
            textFormat: Text.PlainText
            text: labelRow.label
            elide: Text.ElideRight
            color: Theme.colors.textTertiary
            font: Theme.type.small.font
        }

        Row {
            id: holder

            anchors.left: rowLabel.right
            anchors.leftMargin: Theme.space.md - Theme.space.xxs
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm
        }
    }

    Dialog {
        id: emptyDialog

        objectName: "emptyTrashDialog"
        iconName: "trash"
        tone: "rose"
        title: qsTr("Empty recently deleted?")
        subtitle: qsTr("%n item(s)", "", Trash.count)
        acceptText: qsTr("Empty")
        danger: true
        onAccepted: {
            const problem = Trash.empty()
            if (problem !== "")
                page.failed(problem)
        }
    }

    PageHeader {
        id: header

        x: Theme.size.pagePaddingH
        y: Theme.size.pagePaddingV
        width: page.listWidth - 2 * Theme.size.pagePaddingH
        title: qsTr("Profiles")
        summary: page.profiles.length === 0 ? qsTr("No profiles yet")
                 : page.filter === "deleted"
                   ? qsTr("%n profile(s)", "", page.profiles.length) + " · " + qsTr("%n recently deleted", "", Trash.count)
                 : page.mirrors.length > 0
                   ? qsTr("%n profile(s)", "", page.profiles.length) + " · " + qsTr("%n in use", "", page.inUse.length)
                   : qsTr("%n profile(s)", "", page.profiles.length)

        Button {
            objectName: "importProfile"
            small: true
            tone: "ghost"
            iconName: "import"
            text: qsTr("Import…")
            onClicked: page.openImport()
        }

        Button {
            objectName: "newProfile"
            small: true
            tone: "primary"
            iconName: "plus"
            text: qsTr("New profile")
            onClicked: page.startNewProfile()
        }
    }

    Column {
        id: alerts

        x: Theme.size.pagePaddingH
        width: page.listWidth - 2 * Theme.size.pagePaddingH
        anchors.top: header.bottom
        visible: page.profiles.length > 0

        InlineAlert {
            width: parent.width
            visible: page.failure !== ""
            tone: "bad"
            title: page.failure
            actionText: qsTr("Dismiss")
            onActionTriggered: page.failure = ""
        }

        Item {
            width: parent.width
            height: visible ? inUseBar.height + Theme.space.lg : 0
            visible: page.mirrors.length > 0

            Card {
                id: inUseBar

                objectName: "profilesInUse"
                y: Theme.space.lg
                width: parent.width
                topPadding: Theme.space.xxs
                bottomPadding: Theme.space.xxs
                leftPadding: Theme.space.md + Theme.space.xxs
                rightPadding: Theme.space.md

                Column {
                    id: inUseColumn

                    width: inUseBar.availableWidth

                    Text {
                        topPadding: Theme.space.sm
                        bottomPadding: Theme.space.xxs
                        textFormat: Text.PlainText
                        text: qsTr("In use")
                        color: Theme.colors.textTertiary
                        font: Theme.type.micro.font
                    }

                    Repeater {
                        model: page.mirrors

                        delegate: Item {
                            id: inUse

                            required property var modelData
                            required property int index

                            objectName: "inUseRow"
                            width: inUseColumn.width
                            height: Theme.size.settingCompact

                            CommandState {
                                id: previousCommand

                                command: "device.profile.previous"
                                target: inUse.modelData.serial
                            }

                            CommandState {
                                id: nextCommand

                                command: "device.profile.next"
                                target: inUse.modelData.serial
                            }

                            CommandState {
                                id: keysCommand

                                command: "device.keymap"
                                target: inUse.modelData.serial
                            }

                            CommandState {
                                id: editKeysCommand

                                command: "device.editKeymap"
                                target: inUse.modelData.serial
                            }

                            Rectangle {
                                anchors.bottom: parent.bottom
                                width: parent.width
                                height: Theme.size.stroke
                                visible: inUse.index < page.mirrors.length - 1
                                color: Theme.glass.divider
                            }

                            Row {
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: Theme.space.sm

                                Icon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    name: "phone"
                                    color: Theme.colors.textSecondary
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: Theme.size.inUseName
                                    textFormat: Text.PlainText
                                    text: inUse.modelData.name
                                    elide: Text.ElideRight
                                    color: Theme.colors.textPrimary
                                    font: Theme.type.label.font
                                }

                                Button {
                                    id: inUsePick

                                    objectName: "inUseProfile"
                                    anchors.verticalCenter: parent.verticalCenter
                                    small: true
                                    iconName: "layers"
                                    chevron: true
                                    text: inUse.modelData.profileName !== "" ? inUse.modelData.profileName : qsTr("No profile")
                                    onClicked: inUseMenu.open()

                                    Menu {
                                        id: inUseMenu

                                        y: inUsePick.height + Theme.space.xs

                                        Instantiator {
                                            model: page.profiles.filter(entry => entry.error === "")

                                            delegate: MenuItem {
                                                id: pickItem

                                                required property var modelData

                                                choice: true
                                                chosen: pickItem.modelData.id === inUse.modelData.profileId
                                                text: pickItem.modelData.name
                                                onTriggered: DeviceManager.useProfile(inUse.modelData.serial, pickItem.modelData.id)
                                            }

                                            onObjectAdded: (index, object) => inUseMenu.insertItem(index, object as Item)
                                            onObjectRemoved: (index, object) => inUseMenu.removeItem(object as Item)
                                        }
                                    }
                                }

                                ToolbarButton {
                                    anchors.verticalCenter: parent.verticalCenter
                                    compact: true
                                    iconName: "cl"
                                    text: previousCommand.title
                                    enabled: previousCommand.enabled
                                    onClicked: previousCommand.trigger()
                                }

                                ToolbarButton {
                                    anchors.verticalCenter: parent.verticalCenter
                                    compact: true
                                    iconName: "cr"
                                    text: nextCommand.title
                                    enabled: nextCommand.enabled
                                    onClicked: nextCommand.trigger()
                                }
                            }

                            Row {
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: Theme.space.md

                                Row {
                                    anchors.verticalCenter: parent.verticalCenter
                                    spacing: Theme.space.sm

                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        textFormat: Text.PlainText
                                        text: qsTr("Keys")
                                        color: Theme.colors.textSecondary
                                        font: Theme.type.cap.font
                                    }

                                    Switch {
                                        objectName: "inUseKeys"
                                        anchors.verticalCenter: parent.verticalCenter
                                        checked: keysCommand.checked
                                        enabled: keysCommand.enabled
                                        Accessible.name: keysCommand.title
                                        onToggled: keysCommand.trigger()
                                    }
                                }

                                Button {
                                    anchors.verticalCenter: parent.verticalCenter
                                    small: true
                                    tone: "ghost"
                                    iconName: "pencil"
                                    text: editKeysCommand.title
                                    enabled: editKeysCommand.enabled
                                    onClicked: editKeysCommand.trigger()
                                }
                            }
                        }
                    }
                }
            }
        }

        Flow {
            width: parent.width
            topPadding: Theme.space.md + Theme.space.xxs
            spacing: Theme.space.sm - Theme.space.xxs

            SearchField {
                id: search

                objectName: "profilesSearch"
                width: Theme.size.profileSearch
                dense: true
                placeholderText: qsTr("Search profiles or games")
            }

            FilterChip {
                objectName: "allChip"
                text: qsTr("All")
                count: page.profiles.length
                selected: page.filter === "all"
                onClicked: page.filter = "all"
            }

            FilterChip {
                objectName: "gameChip"
                visible: page.running.length > 0
                iconName: "gamepad"
                text: qsTr("This game")
                count: page.gameProfiles.length
                selected: page.filter === "game"
                onClicked: page.filter = "game"
            }

            FilterChip {
                objectName: "mineChip"
                text: qsTr("Mine")
                count: page.profiles.length - page.contributed.length
                selected: page.filter === "mine"
                onClicked: page.filter = "mine"
            }

            FilterChip {
                objectName: "extensionChip"
                visible: page.contributed.length > 0
                iconName: "puzzle"
                text: qsTr("From extensions")
                count: page.contributed.length
                selected: page.filter === "extension"
                onClicked: page.filter = "extension"
            }

            FilterChip {
                objectName: "problemChip"
                visible: page.troubled.length > 0
                text: qsTr("Problems")
                count: page.troubled.length
                selected: page.filter === "problems"
                onClicked: page.filter = "problems"
            }

            FilterChip {
                objectName: "deletedChip"
                visible: Trash.count > 0
                iconName: "trash"
                text: qsTr("Recently deleted")
                count: Trash.count
                selected: page.filter === "deleted"
                onClicked: page.filter = "deleted"
            }
        }
    }

    Item {
        x: Theme.size.pagePaddingH
        y: header.y + header.height
        width: page.listWidth - 2 * Theme.size.pagePaddingH
        height: page.height - y - Theme.size.pagePaddingV
        visible: page.profiles.length === 0

        Column {
            id: empty

            objectName: "profilesEmpty"
            anchors.centerIn: parent
            spacing: Theme.space.md

            Tile {
                anchors.horizontalCenter: parent.horizontalCenter
                huge: true
                iconName: "layers"
                tone: "orange"
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                textFormat: Text.PlainText
                text: qsTr("No profiles yet")
                color: Theme.colors.textPrimary
                font: Theme.type.sub.font
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Theme.space.sm

                Button {
                    objectName: "firstProfile"
                    tone: "primary"
                    iconName: "plus"
                    text: qsTr("New profile")
                    onClicked: page.startNewProfile()
                }

                Button {
                    tone: "ghost"
                    iconName: "import"
                    text: qsTr("Import…")
                    onClicked: page.openImport()
                }
            }
        }
    }

    Flickable {
        id: content

        objectName: "profilesList"

        anchors.left: parent.left
        anchors.top: alerts.bottom
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.size.pagePaddingH
        width: page.listWidth - 2 * Theme.size.pagePaddingH
        anchors.topMargin: Theme.space.md + Theme.space.xxs
        visible: page.profiles.length > 0
        contentWidth: width
        contentHeight: listColumn.implicitHeight + Theme.size.pagePaddingV
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: listColumn

            width: content.width
            spacing: Theme.space.md

            Column {
                objectName: "recentlyDeleted"
                width: Math.min(parent.width, Theme.size.deletedList)
                visible: page.filter === "deleted"
                spacing: Theme.space.md - Theme.space.xxs

                Item {
                    width: parent.width
                    height: emptyTrash.height

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("Kept for %n day(s)", "", Trash.keepDays)
                        color: Theme.colors.textTertiary
                        font: Theme.type.cap.font
                    }

                    Button {
                        id: emptyTrash

                        objectName: "emptyTrash"
                        anchors.right: parent.right
                        tiny: true
                        tone: "ghost"
                        iconName: "trash"
                        text: qsTr("Empty")
                        enabled: Trash.count > 0
                        onClicked: emptyDialog.open()
                    }
                }

                Repeater {
                    model: page.filter === "deleted" ? Trash.items : null

                    delegate: Card {
                        id: gone

                        required property string id
                        required property string kind
                        required property string name
                        required property string owner
                        required property var deletedAt

                        objectName: "deletedItem"
                        width: parent ? parent.width : 0
                        topPadding: Theme.space.md - Theme.space.xxs
                        bottomPadding: Theme.space.md - Theme.space.xxs
                        leftPadding: Theme.space.md - Theme.space.xxs
                        rightPadding: Theme.space.md + Theme.space.xxs

                        Item {
                            width: gone.availableWidth
                            implicitHeight: Theme.size.deletedThumbHeight

                            Rectangle {
                                id: goneThumb

                                width: Theme.size.deletedThumbWidth
                                height: parent.height
                                radius: Theme.radius.md
                                color: Theme.glass.well

                                Tile {
                                    anchors.centerIn: parent
                                    small: true
                                    iconName: gone.kind === "profile" ? "layers" : gone.kind === "task" ? "list"
                                            : gone.kind === "recording" ? "record" : gone.kind === "component" ? "box" : "file"
                                    tone: "slate"
                                }
                            }

                            Column {
                                anchors.left: goneThumb.right
                                anchors.leftMargin: Theme.space.md + Theme.space.xxs
                                anchors.right: restoreButton.left
                                anchors.rightMargin: Theme.space.md
                                anchors.verticalCenter: parent.verticalCenter

                                Text {
                                    width: parent.width
                                    textFormat: Text.PlainText
                                    text: gone.name
                                    elide: Text.ElideRight
                                    color: Theme.colors.textPrimary
                                    font: Theme.type.rowTitle.font
                                }

                                Text {
                                    width: parent.width
                                    textFormat: Text.PlainText
                                    text: [gone.owner, qsTr("Deleted %1").arg(Qt.formatDateTime(gone.deletedAt, "MM-dd HH:mm"))]
                                          .filter(part => part !== "").join(" · ")
                                    elide: Text.ElideRight
                                    color: Theme.colors.textTertiary
                                    font: Theme.type.cap.font
                                }
                            }

                            Button {
                                id: restoreButton

                                objectName: "restoreDeleted"
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                small: true
                                iconName: "undo"
                                text: qsTr("Restore")
                                onClicked: {
                                    const problem = Trash.restore(gone.id)
                                    if (problem !== "")
                                        page.failed(problem)
                                }
                            }
                        }
                    }
                }
            }

            Flow {
                id: cards

                width: parent.width
                spacing: page.gap
                visible: page.filter !== "deleted"

                Repeater {
                    model: page.filter === "deleted" ? [] : page.shown

                    delegate: Card {
                        id: card

                        required property var modelData

                        readonly property bool usable: card.modelData.error === ""
                        readonly property bool readOnly: card.modelData.readOnly === true
                        readonly property var users: page.usersOf(card.modelData.id)
                        readonly property bool fresh: page.fresh !== "" && card.modelData.id === page.fresh
                        readonly property string draftBy: McpServer.draftProfiles[card.modelData.id] ?? ""

                        objectName: "profileCard"
                        width: page.cardWidth
                        active: card.modelData.id === page.chosen || card.fresh
                        lifts: true
                        padding: 0
                        horizontalPadding: 0
                        activeFocusOnTab: true
                        Accessible.role: Accessible.Button
                        Accessible.name: card.modelData.displayName ?? card.modelData.name
                        Accessible.description: card.usable ? page.describe(card.modelData) : card.modelData.error
                        Accessible.onPressAction: page.chosen = card.modelData.id
                        Keys.onSpacePressed: event => {
                            page.chosen = card.modelData.id
                            event.accepted = true
                        }
                        Keys.onReturnPressed: event => {
                            page.chosen = card.modelData.id
                            event.accepted = true
                        }
                        Keys.onEnterPressed: event => {
                            page.chosen = card.modelData.id
                            event.accepted = true
                        }
                        Keys.onPressed: event => {
                            if (card.usable && (event.key === Qt.Key_Menu
                                                || (event.key === Qt.Key_F10 && (event.modifiers & Qt.ShiftModifier) !== 0))) {
                                page.openMenu(card.modelData, card,
                                              Qt.point(Theme.space.sm, Theme.space.sm))
                                event.accepted = true
                            }
                        }
                        onFreshChanged: {
                            if (card.fresh)
                                page.revealFresh(card)
                        }
                        Component.onCompleted: {
                            if (card.fresh)
                                page.revealFresh(card)
                        }

                        FocusRing {
                            visible: card.activeFocus
                            baseRadius: Theme.radius.lg
                        }

                        TapHandler {
                            objectName: "profileCardPick"
                            gesturePolicy: TapHandler.ReleaseWithinBounds
                            onTapped: page.chosen = card.modelData.id
                            onDoubleTapped: {
                                if (card.usable)
                                    page.edit(card.modelData, card.users.length > 0 ? card.users[0] : null)
                            }
                        }

                        TapHandler {
                            objectName: "profileCardMenu"
                            acceptedButtons: Qt.RightButton
                            enabled: card.usable
                            gesturePolicy: TapHandler.ReleaseWithinBounds
                            onTapped: eventPoint => page.openMenu(card.modelData, card, eventPoint.position)
                        }

                        Column {
                            width: card.availableWidth

                            Item {
                                width: parent.width
                                height: Theme.size.profileThumb

                                Thumb {
                                    anchors.fill: parent
                                    visible: card.usable
                                    entry: card.modelData
                                    topOnly: true
                                    radius: Theme.radius.lg
                                }

                                Rectangle {
                                    anchors.fill: parent
                                    visible: !card.usable
                                    topLeftRadius: Theme.radius.lg
                                    topRightRadius: Theme.radius.lg
                                    color: Theme.glass.well

                                    Icon {
                                        anchors.centerIn: parent
                                        name: "alert"
                                        size: Theme.size.iconLarge
                                        color: Theme.colors.dangerText
                                    }
                                }

                                Flow {
                                    x: Theme.space.md - Theme.space.xxs
                                    y: Theme.space.md - Theme.space.xxs
                                    width: parent.width - 2 * x
                                    spacing: Theme.space.sm - Theme.space.xxs

                                    StatusPill {
                                        visible: card.users.length > 0
                                        onPicture: true
                                        tone: "live"
                                        text: qsTr("In use · %1").arg(card.users.map(user => user.name).join(qsTr(", ", "list separator")))
                                    }

                                    Chip {
                                        objectName: "readOnly"
                                        visible: card.readOnly
                                        onPicture: true
                                        iconName: "puzzle"
                                        text: qsTr("From extensions")
                                    }

                                    StatusPill {
                                        objectName: "conflicts"
                                        visible: card.usable && (card.modelData.warnings > 0
                                                                 || (card.modelData.conflicts ?? []).length > 0
                                                                 || (card.modelData.userPatchProblem ?? "") !== "")
                                        onPicture: true
                                        tone: "warn"
                                        text: qsTr("%n warning(s)", "", Math.max(1, card.modelData.warnings
                                                                                  + (card.modelData.conflicts ?? []).length))
                                    }

                                    Chip {
                                        objectName: "profileDraft"
                                        visible: card.draftBy !== ""
                                        onPicture: true
                                        iconName: "sparkles"
                                        text: qsTr("%1's draft").arg(card.draftBy)

                                        TapHandler {
                                            onTapped: DeviceManager.openDraftPreview("profile:" + card.modelData.id)
                                        }

                                        HoverHandler {
                                            cursorShape: Qt.PointingHandCursor
                                        }
                                    }
                                }
                            }

                            Column {
                                x: Theme.space.md + Theme.space.xxs
                                width: parent.width - 2 * x
                                topPadding: Theme.space.md - Theme.space.xxs + Theme.size.stroke
                                bottomPadding: Theme.space.md

                                Item {
                                    width: parent.width
                                    height: cardName.implicitHeight

                                    Row {
                                        width: parent.width - cardKeys.width - Theme.space.sm
                                        spacing: Theme.space.xs

                                        Text {
                                            id: cardName

                                            width: Math.min(implicitWidth, parent.width - (cardSuffix.visible
                                                                                           ? cardSuffix.implicitWidth + parent.spacing : 0))
                                            textFormat: Text.PlainText
                                            text: card.modelData.name
                                            elide: Text.ElideRight
                                            color: Theme.colors.textPrimary
                                            font: Theme.type.cardTitle.font

                                            TapHandler {
                                                enabled: card.usable && !card.readOnly
                                                onDoubleTapped: page.startRename(card.modelData)
                                            }
                                        }

                                        Text {
                                            id: cardSuffix

                                            visible: text !== ""
                                            textFormat: Text.PlainText
                                            text: page.suffixOf(card.modelData)
                                            color: Theme.colors.textTertiary
                                            font: Theme.type.rowTitle.font
                                        }
                                    }

                                    Text {
                                        id: cardKeys

                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        visible: card.usable
                                        textFormat: Text.PlainText
                                        text: qsTr("%n key(s)", "", card.modelData.controls)
                                        color: Theme.colors.textTertiary
                                        font: Theme.type.cap.figures
                                    }
                                }

                                Text {
                                    width: parent.width
                                    topPadding: Theme.space.xxs + Theme.size.stroke
                                    textFormat: Text.PlainText
                                    text: card.usable ? page.describe(card.modelData)
                                                      : qsTr("Can't read it: %1").arg(card.modelData.error)
                                    color: card.usable ? Theme.colors.textTertiary : Theme.colors.dangerText
                                    font: Theme.type.cap.font
                                    elide: Text.ElideRight
                                }

                                Row {
                                    visible: !card.usable && !card.readOnly
                                    topPadding: Theme.space.sm
                                    spacing: Theme.space.xs

                                    Button {
                                        tiny: true
                                        tone: "ghost"
                                        iconName: "folder"
                                        text: qsTr("Show in folder")
                                        onClicked: ProfileLibrary.reveal(card.modelData.id)
                                    }

                                    Button {
                                        tiny: true
                                        tone: "ghost"
                                        danger: true
                                        iconName: "trash"
                                        text: qsTr("Delete")
                                        onClicked: page.confirmRemoval(card.modelData)
                                    }
                                }

                                Item {
                                    width: parent.width
                                    height: removalProblem.height + Theme.space.sm
                                    visible: page.removalFailed !== "" && page.removalFailed === card.modelData.id

                                    InlineAlert {
                                        id: removalProblem

                                        objectName: "profileRemovalProblem"
                                        y: Theme.space.sm
                                        width: parent.width
                                        tone: "bad"
                                        compact: true
                                        title: Trash.lastProblem !== "" ? Trash.lastProblem
                                                                        : qsTr("Could not delete %1.").arg(card.modelData.name)
                                        technicalDetail: Trash.lastProblemDetail
                                        actionText: qsTr("Dismiss")
                                        onActionTriggered: page.removalFailed = ""
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Column {
        objectName: "noMatches"
        visible: page.profiles.length > 0 && page.shown.length === 0 && page.filter !== "deleted"
        width: content.width
        anchors.horizontalCenter: content.horizontalCenter
        anchors.top: content.top
        anchors.topMargin: Theme.space.x3
        spacing: Theme.space.sm

        Text {
            objectName: "noMatchesText"
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            textFormat: Text.PlainText
            text: page.query !== "" ? qsTr("No profile matches “%1”.").arg(search.text.trim())
                                    : qsTr("No profile here.")
            color: Theme.colors.textSecondary
            font: Theme.type.body.font
        }

        Button {
            objectName: "clearSearch"
            anchors.horizontalCenter: parent.horizontalCenter
            visible: page.query !== ""
            tiny: true
            tone: "ghost"
            iconName: "x"
            text: qsTr("Clear search")
            onClicked: search.wipe()
        }
    }

    Item {
        id: detailPane

        readonly property var entry: page.chosenEntry
        readonly property var users: detailPane.entry !== null ? page.usersOf(detailPane.entry.id) : []
        readonly property var others: detailPane.entry !== null ? page.mirrors.filter(mirror => mirror.profileId !== detailPane.entry.id) : []
        readonly property var stats: detailPane.entry !== null ? ProfileLibrary.stats[detailPane.entry.id] ?? ({}) : ({})
        readonly property var editOn: detailPane.users.length > 0 ? detailPane.users[0] : null
        readonly property bool usable: detailPane.entry !== null && detailPane.entry.error === ""
        readonly property string draftBy: detailPane.entry !== null ? McpServer.draftProfiles[detailPane.entry.id] ?? "" : ""

        objectName: "profileDetail"
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: Theme.size.profileDetail
        visible: page.detailShown

        Rectangle {
            width: Theme.size.stroke
            height: parent.height
            color: Theme.glass.divider
        }

        Flickable {
            anchors.fill: parent
            anchors.leftMargin: Theme.size.profileDetailPad
            anchors.rightMargin: Theme.size.profileDetailPad
            anchors.topMargin: Theme.size.profileDetailPad
            anchors.bottomMargin: detailActions.height + Theme.size.profileDetailPad + Theme.space.md
            contentHeight: detailColumn.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true

            T.ScrollBar.vertical: ScrollBar {}

            Column {
                id: detailColumn

                width: parent.width
                spacing: Theme.space.md + Theme.space.xxs

                Thumb {
                    width: parent.width
                    height: Theme.size.profileDetailThumb
                    radius: Theme.radius.lg
                    visible: detailPane.usable
                    entry: detailPane.entry
                }

                Column {
                    width: parent.width

                    Item {
                        width: parent.width
                        height: detailMore.height

                        Text {
                            objectName: "profileDetailName"
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - detailMore.width - Theme.space.sm
                            textFormat: Text.PlainText
                            text: detailPane.entry !== null ? detailPane.entry.displayName ?? detailPane.entry.name : ""
                            elide: Text.ElideRight
                            color: Theme.colors.textPrimary
                            font: Theme.type.title.font
                        }

                        Button {
                            id: detailMore

                            objectName: "profileMore"
                            anchors.right: parent.right
                            small: true
                            tone: "ghost"
                            iconName: "dots"
                            description: qsTr("More")
                            toolTip: description
                            enabled: detailPane.entry !== null
                            onClicked: page.openMenu(detailPane.entry, detailMore, Qt.point(detailMore.width, detailMore.height))
                        }
                    }

                    Text {
                        width: parent.width
                        topPadding: Theme.space.xxs + Theme.size.stroke
                        textFormat: Text.PlainText
                        text: detailPane.entry !== null ? (detailPane.usable ? page.detailText(detailPane.entry)
                                                                     : detailPane.entry.error) : ""
                        wrapMode: Text.Wrap
                        color: detailPane.usable ? Theme.colors.textTertiary : Theme.colors.dangerText
                        font: Theme.type.cap.font
                    }
                }

                LabelRow {
                    id: applyRow

                    visible: page.mirrors.length > 0 && detailPane.usable
                    label: qsTr("Apply to")

                    Repeater {
                        model: detailPane.users

                        delegate: Chip {
                            required property var modelData

                            objectName: "detailUsedOn"
                            y: (applyRow.lineHeight - height) / 2
                            tone: "accent"
                            iconName: "phone"
                            text: modelData.name
                        }
                    }

                    Repeater {
                        model: detailPane.others

                        delegate: Button {
                            required property var modelData

                            objectName: "detailUseOn"
                            y: (applyRow.lineHeight - height) / 2
                            tiny: true
                            text: qsTr("Apply to %1").arg(modelData.name)
                            onClicked: DeviceManager.useProfile(modelData.serial, detailPane.entry.id)
                        }
                    }
                }

                LabelRow {
                    visible: detailPane.usable
                    label: qsTr("Linked game")

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - linkButton.width - Theme.space.sm
                        textFormat: Text.PlainText
                        text: detailPane.entry !== null && detailPane.entry.app !== "" ? detailPane.entry.app : qsTr("No game linked")
                        elide: Text.ElideMiddle
                        color: Theme.colors.textSecondary
                        font: detailPane.entry !== null && detailPane.entry.app !== "" ? Theme.type.monoSmall.font : Theme.type.small.font
                    }

                    Button {
                        id: linkButton

                        objectName: "detailLink"
                        anchors.verticalCenter: parent.verticalCenter
                        visible: detailPane.entry !== null && !detailPane.entry.readOnly
                        tiny: true
                        tone: "ghost"
                        iconName: "pencil"
                        description: qsTr("Change the linked game")
                        toolTip: description
                        onClicked: linkMenu.popup(linkButton, 0, linkButton.height)

                        Menu {
                            id: linkMenu

                            Instantiator {
                                model: detailPane.entry !== null ? page.runningApps(detailPane.entry.app) : []

                                delegate: MenuItem {
                                    id: linkItem

                                    required property string modelData

                                    iconName: "link"
                                    text: qsTr("Link to %1").arg(linkItem.modelData)
                                    onTriggered: page.link(detailPane.entry, linkItem.modelData)
                                }

                                onObjectAdded: (index, object) => linkMenu.insertItem(index, object as Item)
                                onObjectRemoved: (index, object) => linkMenu.removeItem(object as Item)
                            }

                            MenuItem {
                                enabled: detailPane.entry !== null && detailPane.entry.app !== ""
                                iconName: "unlink"
                                text: qsTr("Unlink the game")
                                onTriggered: page.link(detailPane.entry, "")
                            }
                        }
                    }
                }

                LabelRow {
                    id: patchRow

                    objectName: "patchedBy"
                    visible: detailPane.usable && (detailPane.entry.patchedBy ?? []).length > 0
                    label: qsTr("Patches")

                    Repeater {
                        model: detailPane.entry !== null ? detailPane.entry.patchedBy ?? [] : []

                        delegate: Chip {
                            required property string modelData
                            required property int index

                            y: (patchRow.lineHeight - height) / 2
                            iconName: "puzzle"
                            text: (detailPane.entry.patchCounts ?? [])[index] !== undefined
                                  ? qsTr("%1 · %n change(s)", "", (detailPane.entry.patchCounts ?? [])[index]).arg(modelData)
                                  : modelData
                        }
                    }
                }

                Text {
                    objectName: "userEdits"
                    width: parent.width
                    visible: detailPane.entry !== null && detailPane.entry.readOnly && (detailPane.entry.userEdits ?? 0) > 0
                    textFormat: Text.PlainText
                    text: detailPane.entry !== null ? qsTr("From %1 · %2 · you changed %n item(s)", "", detailPane.entry.userEdits ?? 0)
                                                  .arg(detailPane.entry.extensionName ?? "").arg(detailPane.entry.version ?? "") : ""
                    wrapMode: Text.Wrap
                    color: Theme.colors.accentText
                    font: Theme.type.cap.font
                }

                InlineAlert {
                    width: parent.width
                    visible: detailPane.usable && ((detailPane.entry.conflicts ?? []).length > 0
                                               || (detailPane.entry.userPatchProblem ?? "") !== "")
                    tone: "warn"
                    compact: true
                    title: detailPane.entry === null ? ""
                           : (detailPane.entry.conflicts ?? []).length > 0 ? page.conflictText(detailPane.entry.conflicts)
                           : detailPane.entry.userPatchProblem ?? ""
                }

                InlineAlert {
                    width: parent.width
                    visible: detailPane.draftBy !== ""
                    tone: "info"
                    compact: true
                    iconName: "sparkles"
                    title: qsTr("%1's draft, not in effect yet").arg(detailPane.draftBy)
                    actionText: qsTr("See the changes")
                    onActionTriggered: DeviceManager.openDraftPreview("profile:" + detailPane.entry.id)
                }

                Card {
                    width: parent.width
                    visible: detailPane.usable
                    topPadding: Theme.space.xs
                    bottomPadding: Theme.space.xs
                    leftPadding: Theme.space.sm - Theme.space.xxs
                    rightPadding: Theme.space.sm - Theme.space.xxs

                    Column {
                        width: parent.width

                        DetailRow {
                            objectName: "detailPicture"
                            iconName: "image"
                            title: qsTr("Picture")
                            note: detailPane.entry === null ? ""
                                  : [qsTr("%n key(s)", "", detailPane.entry.controls ?? 0),
                                     (detailPane.entry.conflicts ?? []).length > 0
                                     ? qsTr("%n conflict(s)", "", (detailPane.entry.conflicts ?? []).length) : ""]
                                      .filter(part => part !== "").join(" · ")
                            warn: detailPane.entry !== null && (detailPane.entry.conflicts ?? []).length > 0
                            onClicked: page.edit(detailPane.entry, detailPane.editOn)
                        }

                        DetailRow {
                            objectName: "detailLogic"
                            iconName: "workflow"
                            title: qsTr("Logic")
                            note: detailPane.stats.logicFiles === undefined ? ""
                                  : [qsTr("%n file(s)", "", detailPane.stats.logicFiles),
                                     detailPane.stats.logicChanged > 0 ? qsTr("%n changed", "", detailPane.stats.logicChanged) : ""]
                                      .filter(part => part !== "").join(" · ")
                            onClicked: page.openLogic(detailPane.entry)
                        }

                        DetailRow {
                            objectName: "detailVision"
                            iconName: "scan"
                            title: qsTr("Vision")
                            note: detailPane.stats.resources === undefined ? "" : qsTr("%n resource(s)", "", detailPane.stats.resources)
                            onClicked: page.openVision(detailPane.entry)
                        }
                    }
                }
            }
        }

        Row {
            id: detailActions

            anchors.left: parent.left
            anchors.bottom: parent.bottom
            anchors.leftMargin: Theme.size.profileDetailPad
            anchors.bottomMargin: Theme.size.devicesPadV - Theme.space.sm
            spacing: Theme.space.sm

            Button {
                objectName: "detailEdit"
                tone: "primary"
                small: true
                iconName: "pencil"
                text: qsTr("Edit")
                enabled: detailPane.usable
                onClicked: page.edit(detailPane.entry, detailPane.editOn)
            }

            Button {
                objectName: "duplicate"
                small: true
                iconName: "copy"
                text: detailPane.entry !== null && detailPane.entry.readOnly === true ? qsTr("Copy to mine") : qsTr("Duplicate")
                enabled: detailPane.usable
                onClicked: page.duplicate(detailPane.entry)
            }

            Button {
                small: true
                iconName: "share"
                text: qsTr("Export…")
                enabled: detailPane.usable
                onClicked: page.startExport(detailPane.entry)
            }
        }
    }

    Menu {
        id: cardMenu

        property var entry: null
        readonly property bool usable: cardMenu.entry !== null && cardMenu.entry.error === ""
        readonly property bool mine: cardMenu.entry !== null && cardMenu.entry.readOnly !== true

        objectName: "profileMenu"

        Instantiator {
            model: cardMenu.usable ? page.mirrors : []

            delegate: MenuItem {
                id: useItem

                required property var modelData

                objectName: "useProfile"
                choice: true
                chosen: useItem.modelData.profileId === cardMenu.entry.id
                text: qsTr("Use on %1").arg(useItem.modelData.name)
                onTriggered: DeviceManager.useProfile(useItem.modelData.serial, cardMenu.entry.id)
            }

            onObjectAdded: (index, object) => cardMenu.insertItem(index, object as Item)
            onObjectRemoved: (index, object) => cardMenu.removeItem(object as Item)
        }

        MenuSeparator {
            visible: cardMenu.usable && page.mirrors.length > 0
        }

        MenuItem {
            objectName: "renameProfile"
            visible: cardMenu.mine
            iconName: "pencil"
            text: qsTr("Rename…")
            onTriggered: page.startRename(cardMenu.entry)
        }

        MenuItem {
            objectName: "visionResources"
            visible: cardMenu.usable
            iconName: "scan"
            text: qsTr("Vision resources…")
            onTriggered: page.openVision(cardMenu.entry)
        }

        MenuItem {
            objectName: "editLogic"
            visible: cardMenu.usable
            iconName: "workflow"
            text: qsTr("Edit logic…")
            onTriggered: page.openLogic(cardMenu.entry)
        }

        MenuItem {
            visible: cardMenu.usable
            iconName: "share"
            text: qsTr("Export…")
            onTriggered: page.startExport(cardMenu.entry)
        }

        MenuItem {
            objectName: "restoreOriginal"
            visible: cardMenu.entry !== null && cardMenu.entry.readOnly && cardMenu.entry.userPatch === true
            iconName: "undo"
            text: qsTr("Restore original…")
            onTriggered: page.confirmRestore(cardMenu.entry)
        }

        MenuItem {
            visible: cardMenu.mine
            iconName: "folder"
            text: qsTr("Show in folder")
            onTriggered: ProfileLibrary.reveal(cardMenu.entry.id)
        }

        MenuItem {
            iconName: "folder"
            text: qsTr("Open the profiles folder")
            onTriggered: ProfileLibrary.openFolder()
        }

        MenuSeparator {
            visible: profileExtensionItems.count > 0
        }

        UiCardMenuItems {
            id: profileExtensionItems

            menu: cardMenu
            before: dangerSeparator
            kind: "profile"
            target: cardMenu.entry !== null ? cardMenu.entry.id : ""
            targetName: cardMenu.entry !== null ? cardMenu.entry.name : ""
        }

        MenuSeparator {
            id: dangerSeparator

            visible: cardMenu.mine
        }

        MenuItem {
            visible: cardMenu.mine
            iconName: "trash"
            danger: true
            text: qsTr("Delete")
            onTriggered: page.confirmRemoval(cardMenu.entry)
        }
    }

    FileDialog {
        id: importDialog

        title: qsTr("Import profiles")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Key mapping profiles (*.json *.gsprofile)")]
        onAccepted: {
            DialogFolders.remember(importDialog, "profiles")
            page.importRouted(importDialog.selectedFiles, false,
                              Converters.filterConverter("profile", importDialog.selectedNameFilter.index))
        }
    }

    ProfileExportDialog {
        id: exportChoice

        onFinished: (ok, message) => {
            if (ok)
                page.notify(message, "ok")
            else
                page.failed(message)
        }
    }

    Connections {
        target: Converters

        function onImported(ticket: int, result: var) {
            if (!page.converting.includes(ticket))
                return
            page.converting = page.converting.filter(each => each !== ticket)
            page.showImport(result)
        }
    }

    RestoreDialog {
        id: restoreDialog

        property string profileId

        onAccepted: {
            if (!DeviceManager.restoreProfile(restoreDialog.profileId))
                page.failed(qsTr("Could not restore %1.").arg(restoreDialog.profileName))
        }
    }

    LogicImportDialog {
        id: logicImport

        objectName: "logicImportDialog"
        onConfirmed: urls => page.importChecked(urls, true)
        onKeysChosen: urls => page.showImport(ProfileLibrary.importKeysOnly(urls))
    }

    CopyToMineDialog {
        id: copyToMine

        onConfirmed: (kind, source, sourceName) => page.copyProfile(source, sourceName, true)
    }

    NewProfileDialog {
        id: newProfileDialog

        objectName: "newProfileDialog"
        importable: true
        onImportRequested: page.openImport()
        onCreated: (id, editing) => page.showCreated(id, editing)
        onUsedOn: (id, serial, name, previous) => {
            appliedNotice.made = id
            appliedNotice.serial = serial
            appliedNotice.previous = previous
            appliedNotice.show(qsTr("Now used on %1").arg(name), "ok")
        }
    }

    Toast {
        id: appliedNotice

        property string made
        property string serial
        property string previous

        objectName: "appliedNotice"
        actionText: qsTr("Undo")
        onActionTriggered: {
            if (!ProfileLibrary.undoApply(appliedNotice.serial, appliedNotice.made, appliedNotice.previous))
                page.failed(qsTr("Could not switch back to the previous profile."))
        }
    }

    RenameProfileDialog {
        id: renameDialog

        objectName: "renameProfileDialog"
    }

    TourOverlay {
        id: tour

        anchors.fill: parent
        objectName: "profilesTour"
        tourKey: "profiles"
        settings: AppSettings
        startWhen: page.visible && !AppSettings.toursQuiet
        steps: [
            {
                centered: true,
                title: qsTr("Profiles"),
                text: qsTr("A profile is a set of keys: which key taps where on the screen and how it feels, "
                           + "optionally with logic and pictures to look for. A game can have several, and you can "
                           + "switch between them at any time.")
            },
            {
                target: function() { return tour.findItem(page, "newProfile") },
                title: qsTr("New profile"),
                text: qsTr("Start from a template or a blank one, or let the AI assistant build one with you. Then "
                           + "edit its keys in the mirror window.")
            },
            {
                target: search,
                title: qsTr("Search"),
                text: qsTr("Narrow the list down by profile or game name.")
            },
            {
                target: function() { return tour.findItem(page, "allChip") },
                optional: true,
                title: qsTr("Filters"),
                text: qsTr("Show only the profiles for this game, the ones you made, the ones that came with "
                           + "extensions, or the ones with a problem to fix.")
            },
            {
                target: function() { return tour.findItem(page, "profileCard") },
                optional: true,
                title: qsTr("A profile card"),
                text: qsTr("The card shows the game's picture with the keys on it, which phone is using it and "
                           + "whether something needs fixing. Click it to see it on the right.")
            },
            {
                target: function() { return tour.findItem(page, "profileDetail") },
                optional: true,
                title: qsTr("Use it on a phone"),
                text: qsTr("Apply puts the profile on a phone that is mirroring. Picture, Logic and Vision open the "
                           + "editor right where you want to work. A profile linked to a game comes on by itself "
                           + "when the game opens.")
            },
            {
                target: function() { return tour.findItem(page, "profileMore") },
                optional: true,
                title: qsTr("More for a profile"),
                text: qsTr("Renaming, exporting, restoring the original and deleting are in this menu; right-clicking "
                           + "a card opens it too.")
            },
            {
                target: function() { return tour.findItem(page, "importProfile") },
                title: qsTr("Import"),
                text: qsTr("Add a profile file someone shared with you; dropping the file on the window works too.")
            },
            {
                centered: true,
                title: qsTr("That's profiles"),
                text: qsTr("Share a profile you made by exporting it, or pack it as an extension. Help can replay "
                           + "this tour.")
            }
        ]
        advance: {
            switch (tour.step) {
            case 1:
                return page.profiles.length > page.tourBaseProfiles
            case 2:
                return page.query !== ""
            case 7:
                return importDialog.visible
            }
            return false
        }
        onStarted: page.tourBaseProfiles = page.profiles.length
    }

    function startTour() {
        tour.restart()
    }
}
