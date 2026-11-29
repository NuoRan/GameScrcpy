pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App
import "ExtensionLook.js" as ExtensionLook

Item {
    id: page

    property string failure
    property string filter: ""
    property string highlighted: ""
    property int tourBaseEnabled: 0
    property int tab: 0
    readonly property var updates: page.extensions.filter(entry => !entry.builtin
                                                           && (ExtensionUpdates.states[entry.id]?.version ?? "") !== "")
    readonly property int updateCount: page.updates.length
    readonly property var extensions: ExtensionHost.entries
    readonly property int extensionCount: page.extensions.length
    readonly property int loadedCount: page.extensions.filter(entry => entry.active).length
    readonly property int enabledCount: page.extensions.filter(entry => entry.enabled).length
    readonly property bool bisecting: ExtensionHost.bisect.active === true
    readonly property string query: search.text.trim().toLowerCase()
    readonly property var capabilities: ["filter", "theme", "profile", "script", "command", "preset", "hardware",
                                         "component", "nodes", "task", "panel", "locale"]
        .filter(kind => page.extensions.some(entry => ExtensionLook.capabilities(entry).includes(kind)))
    readonly property var shown: page.extensions.filter(entry => page.matches(entry)
                                                         && (page.filter === ""
                                                             || ExtensionLook.capabilities(entry).includes(page.filter)))
    readonly property int gap: Theme.space.md
    readonly property int columns: Math.max(1, Math.min(4, Math.floor((cards.width + gap) / (Theme.size.extensionCard + gap))))
    readonly property real cardWidth: (cards.width - (columns - 1) * gap) / columns

    signal packageChosen(string url)
    signal tourRequested(string key)

    ScrollReveal {
        id: revealer

        view: content
        margin: Theme.space.lg
    }

    onVisibleChanged: {
        if (!page.visible)
            page.highlighted = ""
    }
    onHighlightedChanged: {
        if (page.highlighted === "")
            revealer.cancel()
    }
    onCapabilitiesChanged: {
        if (page.filter !== "" && !page.capabilities.includes(page.filter))
            page.filter = ""
    }

    function pointName(point: string): string {
        switch (point) {
        case "profile":
            return qsTr("key mapping profiles")
        case "theme":
            return qsTr("themes")
        case "filter":
            return qsTr("video filters")
        case "script":
            return qsTr("scripts")
        case "command":
            return qsTr("commands")
        case "preset":
            return qsTr("presets")
        case "native":
            return qsTr("touch methods and system nodes from a DLL")
        case "component":
            return qsTr("components")
        case "task":
            return qsTr("tasks")
        case "panel":
            return qsTr("panels in GameScrcpy windows")
        case "help":
            return qsTr("help articles")
        case "tour":
            return qsTr("guided tours")
        case "locale":
            return qsTr("interface languages")
        default:
            return point
        }
    }

    function placeName(where: string): string {
        switch (where) {
        case "mirror":
            return qsTr("Mirror window side panel")
        case "menu":
            return qsTr("Right-click menu")
        case "status":
            return qsTr("Status bar")
        case "page":
            return qsTr("Main window page")
        case "device":
            return qsTr("Device settings on the devices page")
        case "settings":
            return qsTr("Section in Settings")
        case "extension":
            return qsTr("Its settings window")
        case "toolbar":
            return qsTr("Mirror window toolbar button")
        case "contextMenu":
            return qsTr("More menu of cards")
        case "tray":
            return qsTr("Tray menu")
        default:
            return where
        }
    }

    function convertText(converter: var): string {
        const formats = { profile: qsTr("profiles"), task: qsTr("tasks"), recording: qsTr("recordings") }
        if (converter.imports) {
            const read = (converter.extensions.length > 0 ? converter.extensions : [converter.from])
                .map(each => "." + each).join(qsTr(", ", "list separator"))
            return qsTr("Imports %1 files as %2").arg(read).arg(formats[converter.to] ?? converter.to)
        }
        return qsTr("Exports %1 as .%2 files").arg(formats[converter.from] ?? converter.from).arg(converter.to)
    }

    function nativeText(dll: var): string {
        if (dll === undefined || dll === null)
            return ""
        const lines = []
        if (dll.touchMethods.length > 0)
            lines.push(qsTr("Touch methods: %1").arg(dll.touchMethods.join(qsTr(", ", "list separator"))))
        if (dll.nodes.length > 0)
            lines.push(qsTr("System nodes: %1").arg(dll.nodes.join(qsTr(", ", "list separator"))))
        if ((dll.attachments ?? []).length > 0)
            lines.push(qsTr("Add-ons: %1").arg(dll.attachments.join(qsTr(", ", "list separator"))))
        if ((dll.behaviors ?? []).length > 0)
            lines.push(qsTr("Components: %1").arg(dll.behaviors.join(qsTr(", ", "list separator"))))
        if ((dll.speechEngines ?? []).length > 0)
            lines.push(qsTr("Speech engines: %1").arg(dll.speechEngines.join(qsTr(", ", "list separator"))))
        if ((dll.inputSources ?? []).length > 0)
            lines.push(qsTr("Input devices: %1").arg(dll.inputSources.join(qsTr(", ", "list separator"))))
        if ((dll.transports ?? []).length > 0)
            lines.push(qsTr("Connection methods: %1").arg(dll.transports.join(qsTr(", ", "list separator"))))
        if ((dll.sources ?? []).length > 0)
            lines.push(qsTr("Pictures and sound: %1").arg(dll.sources.join(qsTr(", ", "list separator"))))
        if ((dll.sinks ?? []).length > 0)
            lines.push(qsTr("Sends windows to: %1").arg(dll.sinks.join(qsTr(", ", "list separator"))))
        if ((dll.exporters ?? []).length > 0)
            lines.push(qsTr("Exports recordings as: %1").arg(dll.exporters.join(qsTr(", ", "list separator"))))
        if ((dll.frameTaps ?? []).length > 0)
            lines.push(qsTr("Picture readers: %1").arg(dll.frameTaps.join(qsTr(", ", "list separator"))))
        if ((dll.aiProviders ?? []).length > 0)
            lines.push(qsTr("AI model services: %1").arg(dll.aiProviders.join(qsTr(", ", "list separator"))))
        if ((dll.visionEngines ?? []).length > 0)
            lines.push(qsTr("Recognition engines: %1").arg(dll.visionEngines.join(qsTr(", ", "list separator"))))
        if (dll.restricted === true)
            lines.push(qsTr("Its DLL runs restricted, in a process of its own without rights of its own: it reaches "
                            + "devices only through GameScrcpy, as far as you allow. When that process stops three "
                            + "times within a minute, the extension is turned off."))
        else
            lines.push(dll.ownProcess
                       ? qsTr("Its DLL runs in a process of its own; when that stops three times within a minute, the "
                              + "extension is turned off.")
                       : qsTr("Its DLL runs inside GameScrcpy."))
        if ((dll.architectures ?? []).length > 0)
            lines.push(qsTr("Built for: %1").arg(dll.architectures.join(qsTr(", ", "list separator"))))
        return lines.join("\n")
    }

    function pointLabel(point: string): string {
        switch (point) {
        case "profile":
            return qsTr("Profiles")
        case "theme":
            return qsTr("Theme")
        case "filter":
            return qsTr("Video filter")
        case "script":
            return qsTr("Scripts")
        case "command":
            return qsTr("Commands")
        case "preset":
            return qsTr("Presets")
        case "hardware":
            return qsTr("Hardware")
        case "nodes":
            return qsTr("System nodes")
        case "component":
            return qsTr("Components")
        case "task":
            return qsTr("Tasks")
        case "panel":
            return qsTr("Panels")
        case "help":
            return qsTr("Help")
        case "tour":
            return qsTr("Tours")
        case "locale":
            return qsTr("Languages")
        default:
            return point
        }
    }

    function failureText(errors: var, writtenFor: string): string {
        switch (errors.length > 0 ? errors[0].code : "") {
        case "host-api-missing":
        case "host-api-version":
            return writtenFor !== ""
                   ? qsTr("Made for GameScrcpy %1; needs a newer GameScrcpy").arg(writtenFor)
                   : qsTr("Needs a newer GameScrcpy")
        case "host-api-outdated":
            return writtenFor !== ""
                   ? qsTr("Made for GameScrcpy %1; does not work with %2").arg(writtenFor)
                         .arg(ExtensionHost.hostVersion)
                   : qsTr("Made for an older GameScrcpy")
        case "dependency-missing":
            return qsTr("Needs an extension that is not installed")
        case "dependency-version":
        case "dependency-conflict":
            return qsTr("Needs a different version of another extension")
        case "filter-compile-failed":
            return qsTr("The video filter does not compile")
        case "texture-unreadable":
            return qsTr("A picture it needs could not be read")
        case "native-architecture-missing":
            return qsTr("This extension has no version for this computer")
        case "locale-invalid":
            return qsTr("Its language file is not a compiled translation")
        default:
            return qsTr("Could not load")
        }
    }

    function publisherColor(kind: string): color {
        switch (kind) {
        case "verified":
            return Theme.colors.successText
        case "signed":
            return Theme.colors.textSecondary
        case "unsigned":
            return Theme.colors.textTertiary
        default:
            return Theme.colors.warningText
        }
    }

    function publisherIcon(kind: string): string {
        return kind === "verified" || kind === "signed" || kind === "unsigned" ? "shield" : "alert"
    }

    function publisherIconOnly(kind: string): bool {
        return kind === "unsigned" || kind === "signed"
    }

    function publisherNote(kind: string): string {
        switch (kind) {
        case "verified":
        case "signed":
            return ""
        case "unsigned":
            return qsTr("Nothing tells who made it or whether it was changed.")
        case "changed":
            return qsTr("It is signed with a different key than the one it had when it was first installed.")
        default:
            return qsTr("Its files no longer match its signature.")
        }
    }

    function reveal(id: string): bool {
        search.clear()
        page.filter = ""
        const found = page.extensions.some(entry => entry.id === id)
        page.highlighted = found ? id : ""
        return found
    }

    function healthText(health: var): string {
        if ((health.off ?? "") === "stopped")
            return qsTr("Stopped working three times within a minute, so it was turned off")
        if ((health.off ?? "") === "modulesFailed")
            return qsTr("Failed three times within 10 seconds, so it was turned off")
        if ((health.recent ?? 0) > 0)
            return qsTr("Stopped working %n time(s) in the last 7 days", "", health.recent)
        return ""
    }

    function eventText(event: var): string {
        switch (event.kind) {
        case "stopped":
            return qsTr("Turned off after its process stopped three times within a minute")
        case "modulesFailed":
            return qsTr("Turned off after its attachments or behaviors failed three times within 10 seconds")
        default:
            switch (event.stop ?? -1) {
            case 1:
                return qsTr("Its process did not answer in time and was stopped")
            case 2:
                return qsTr("Its process stopped talking to GameScrcpy and was stopped")
            case 3:
                return qsTr("Its process offered other attachments or behaviors after it started again and was stopped")
            case 4:
                return qsTr("GameScrcpy was closing, so its process was stopped")
            }
            return event.code !== "" ? qsTr("Its process stopped unexpectedly (%1)").arg(event.code)
                                     : qsTr("Its process stopped unexpectedly")
        }
    }

    function placeOf(location: string, detail: string): string {
        let place = ""
        if (location.startsWith("panel."))
            place = location === "panel.mirror" ? qsTr("Mirror window › Widgets") : qsTr("Panels")
        else if (location === "menu")
            place = qsTr("Card menus")
        else if (location === "status")
            place = qsTr("Mirror window › Status")
        else if (location === "appearance")
            place = qsTr("Settings › Appearance")
        else if (location === "blueprint")
            place = qsTr("Logic › Block picker")
        else if (location === "settings")
            place = qsTr("Settings › Extensions")
        return [place, detail].filter(part => part !== "").join(" · ")
    }

    function byline(entry: var): string {
        if (entry.builtin === true)
            return qsTr("Built-in")
        const parts = [qsTr("Community")]
        if ((entry.authors ?? []).length > 0)
            parts.push(entry.authors.join(qsTr(", ", "list separator")))
        return parts.join(" · ")
    }

    function matches(entry: var): bool {
        if (query === "")
            return true
        return [entry.name, entry.id, entry.description ?? "", entry.authors.join(" ")]
            .some(text => text.toLowerCase().includes(query))
    }

    function startExport(entry: var) {
        page.failure = ""
        exportDialog.extensionId = entry.id
        exportDialog.extensionVersion = entry.version
        exportDialog.extensionName = entry.name
        DialogFolders.apply(exportDialog, "extensions")
        exportDialog.selectedFile = entry.id + "-" + entry.version + ".gsext"
        exportDialog.open()
    }

    function confirmRemoval(entry: var) {
        page.failure = ""
        removeDialog.extensionId = entry.id
        removeDialog.extensionVersion = entry.version
        removeDialog.extensionName = entry.name
        removeDialog.extensionFolder = entry.usable ? "" : entry.folder
        removeDialog.superseded = entry.superseded === true
        removeDialog.open()
    }

    function showDetails(entry: var) {
        detailsDialog.entryKey = entry.key
        detailsDialog.open()
    }

    function openSettings(entry: var) {
        settingsSheet.openFor(entry)
    }

    function installQuietUpdate(fileUrl: string): bool {
        const record = ExtensionHost.inspect(fileUrl)
        if (record.ok !== true || record.changes === undefined || record.changes === null
            || record.changes.needsConsent === true || ExtensionHost.installing
            || ExtensionUpdates.states[record.id ?? ""]?.needsPermissions === true)
            return false
        ExtensionHost.installPackage(fileUrl)
        return true
    }

    component DetailHead: Text {
        width: parent ? parent.width : 0
        topPadding: Theme.space.md + Theme.space.xxs
        bottomPadding: Theme.space.sm - Theme.space.xxs
        textFormat: Text.PlainText
        color: Theme.colors.textTertiary
        font: Theme.type.micro.font
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }

    component DetailNote: Text {
        width: parent ? parent.width : 0
        visible: text !== ""
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        color: Theme.colors.textTertiary
        font: Theme.type.cap.font
        Accessible.role: Accessible.StaticText
        Accessible.name: text
    }

    component DetailRow: Item {
        id: detailRow

        property string iconName
        property string iconPath
        property bool tiled: true
        property color ink: Theme.colors.textSecondary
        property string title
        property string note
        property color noteInk: Theme.colors.textTertiary
        default property alias trailing: detailTrail.data

        width: parent ? parent.width : 0
        height: Math.max(Theme.size.settingCompact, detailText.implicitHeight + 2 * Theme.space.xs)

        Tile {
            id: detailTile

            anchors.verticalCenter: parent.verticalCenter
            visible: detailRow.tiled
            small: true
            iconName: detailRow.iconName
            iconPath: detailRow.iconPath
            tone: "slate"
        }

        Icon {
            id: detailIcon

            anchors.verticalCenter: parent.verticalCenter
            visible: !detailRow.tiled
            name: detailRow.iconName
            customPath: detailRow.iconPath
            color: detailRow.ink
        }

        Column {
            id: detailText

            anchors.left: detailRow.tiled ? detailTile.right : detailIcon.right
            anchors.leftMargin: Theme.space.md - Theme.space.xxs
            anchors.right: detailTrail.left
            anchors.rightMargin: detailTrail.width > 0 ? Theme.space.sm : 0
            anchors.verticalCenter: parent.verticalCenter

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: detailRow.title
                wrapMode: Text.Wrap
                color: Theme.colors.textPrimary
                font: Theme.type.label.font
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            Text {
                width: parent.width
                visible: text !== ""
                textFormat: Text.PlainText
                text: detailRow.note
                wrapMode: Text.Wrap
                color: detailRow.noteInk
                font: Theme.type.cap.font
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
        }

        Row {
            id: detailTrail

            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.xs
        }
    }

    PageHeader {
        id: header

        x: Theme.size.pagePaddingH
        y: Theme.size.pagePaddingV
        width: page.width - 2 * Theme.size.pagePaddingH
        title: qsTr("Extensions")
        summary: page.extensionCount === 0 ? qsTr("No extensions yet")
                 : qsTr("%n extension(s)", "", page.extensionCount) + " · " + qsTr("%n turned on", "", page.enabledCount)

        Button {
            id: findProblem

            objectName: "findProblem"
            small: true
            enabled: ExtensionHost.mode !== "safeRequested" && page.enabledCount > 0 && !ExtensionHost.installing
                     && !page.bisecting
            tone: "ghost"
            iconName: "search"
            text: qsTr("Find a problem extension")
            toolTip: findProblem.enabled ? ""
                     : ExtensionHost.mode === "safeRequested" ? qsTr("Extensions are not loaded in safe mode")
                     : page.bisecting ? qsTr("Already looking for it")
                     : qsTr("Turn on an extension first")
            onClicked: ExtensionHost.startBisect()
        }

        Button {
            objectName: "exportBundle"
            small: true
            enabled: page.enabledCount > 0 && !ExtensionHost.installing
            tone: "ghost"
            iconName: "box"
            text: qsTr("Export bundle…")
            onClicked: DialogFolders.open(bundleExport, "extensions")
        }

        Button {
            objectName: "installExtension"
            small: true
            enabled: !ExtensionHost.installing
            tone: "primary"
            iconName: "import"
            text: ExtensionHost.installing ? qsTr("Installing…") : qsTr("Install from file…")
            onClicked: DialogFolders.open(installDialog, "extensions")
        }
    }

    Column {
        id: alerts

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: header.bottom
        anchors.leftMargin: Theme.size.pagePaddingH
        anchors.rightMargin: Theme.size.pagePaddingH

        Column {
            width: parent.width
            topPadding: visibleChildren.length > 0 ? Theme.space.md + Theme.space.xxs : 0
            spacing: Theme.space.md

            InlineAlert {
                width: parent.width
                visible: ExtensionHost.mode !== "normal"
                tone: "warn"
                title: qsTr("No extension is loaded this time")
                detail: ExtensionHost.mode === "safeRequested"
                        ? qsTr("Started with --safe-mode. Start GameScrcpy without it to load extensions again.")
                        : qsTr("The last run ended while extensions were loaded. They load again at the next start; "
                               + "if it happens again, turn off the extension you installed last.")
                actionText: ExtensionHost.mode === "safeAfterCrash" && page.enabledCount > 0 ? qsTr("Find the extension") : ""
                onActionTriggered: ExtensionHost.startBisect()
            }

            InlineAlert {
                width: parent.width
                visible: page.failure !== ""
                tone: "bad"
                title: page.failure
                actionText: qsTr("Dismiss")
                onActionTriggered: page.failure = ""
            }

            InlineAlert {
                objectName: "updatesProblem"
                width: parent.width
                visible: ExtensionUpdates.saveProblem !== ""
                tone: "warn"
                title: qsTr("The record of extension updates was not saved: %1.").arg(ExtensionUpdates.saveProblem)
                actionText: qsTr("Try again")
                onActionTriggered: ExtensionUpdates.retrySave()
            }
        }

        Item {
            width: parent.width
            height: Theme.space.lg + Math.max(pageTabs.height, filterRow.height)
            visible: page.extensionCount > 0

            Tabs {
                id: pageTabs

                objectName: "extensionTabs"
                y: Theme.space.lg
                model: [{ text: qsTr("Installed"), count: page.extensionCount }, qsTr("Browse"),
                        page.updateCount > 0 ? { text: qsTr("Updates"), badge: page.updateCount } : qsTr("Updates")]
                currentIndex: page.tab
                onActivated: index => page.tab = index
            }

            Row {
                id: filterRow

                anchors.right: parent.right
                y: Theme.space.lg + (pageTabs.height - height) / 2
                visible: page.tab === 0
                spacing: Theme.space.sm - Theme.space.xxs

                SearchField {
                    id: search

                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.size.widgetSearch
                    dense: true
                    placeholderText: qsTr("Search installed")
                }

                FilterChip {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: page.capabilities.length > 1
                    text: qsTr("All")
                    count: page.extensionCount
                    selected: page.filter === ""
                    onClicked: page.filter = ""
                }

                Repeater {
                    model: page.capabilities.length > 1 ? page.capabilities : []

                    delegate: FilterChip {
                        required property string modelData

                        y: (filterRow.height - height) / 2
                        text: page.pointLabel(modelData)
                        count: page.extensions.filter(entry => ExtensionLook.capabilities(entry).includes(modelData)).length
                        selected: page.filter === modelData
                        onClicked: page.filter = modelData
                    }
                }
            }
        }
    }

    Flickable {
        id: content

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: alerts.bottom
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.size.pagePaddingH - Theme.size.cardRoom
        anchors.rightMargin: Theme.size.pagePaddingH - Theme.size.cardRoom
        anchors.topMargin: Theme.space.md + Theme.space.xxs - Theme.size.ringRoom
        contentWidth: width
        contentHeight: cards.implicitHeight + Theme.size.ringRoom + Theme.size.pagePaddingV
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: cards

            x: Theme.size.cardRoom
            y: Theme.size.ringRoom
            width: content.width - 2 * Theme.size.cardRoom
            spacing: page.gap

            Column {
                id: empty

                width: cards.width
                visible: page.extensionCount === 0
                topPadding: Theme.space.x4 + Theme.space.x4
                spacing: Theme.space.md

                Tile {
                    anchors.horizontalCenter: parent.horizontalCenter
                    huge: true
                    iconName: "puzzle"
                    tone: "violet"
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(implicitWidth, empty.width)
                    textFormat: Text.PlainText
                    text: qsTr("No extensions yet")
                    color: Theme.colors.textPrimary
                    font: Theme.type.sub.font
                    horizontalAlignment: Text.AlignHCenter
                }

                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    tone: "primary"
                    iconName: "import"
                    text: qsTr("Install from file…")
                    enabled: !ExtensionHost.installing
                    onClicked: DialogFolders.open(installDialog, "extensions")
                }
            }

            Text {
                width: cards.width
                visible: page.tab === 0 && page.extensionCount > 0 && page.shown.length === 0
                topPadding: Theme.space.x3
                horizontalAlignment: Text.AlignHCenter
                textFormat: Text.PlainText
                text: page.query !== "" ? qsTr("No extension matches “%1”.").arg(search.text.trim())
                                        : qsTr("No extension here.")
                color: Theme.colors.textSecondary
                font: Theme.type.body.font
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            Card {
                id: browseCard

                objectName: "extensionBrowse"
                width: cards.width
                visible: page.tab === 1 && page.extensionCount > 0
                padding: Theme.space.lg

                Item {
                    width: browseCard.availableWidth
                    implicitHeight: Math.max(browseTile.height, browseText.implicitHeight)

                    Tile {
                        id: browseTile

                        anchors.verticalCenter: parent.verticalCenter
                        huge: true
                        iconName: "github"
                        tone: "slate"
                    }

                    Column {
                        id: browseText

                        anchors.left: browseTile.right
                        anchors.leftMargin: Theme.space.lg
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Theme.space.sm

                        Chip {
                            tone: "info"
                            text: qsTr("Coming soon")
                        }

                        Text {
                            width: parent.width
                            wrapMode: Text.Wrap
                            textFormat: Text.PlainText
                            text: qsTr("Extension packs shared on GitHub will be listed here by kind, ready to install in one click.")
                            color: Theme.colors.textSecondary
                            font: Theme.type.small.font
                        }
                    }
                }
            }

            Column {
                objectName: "extensionUpdates"
                width: Math.min(cards.width, Theme.size.deletedList)
                visible: page.tab === 2 && page.extensionCount > 0
                spacing: Theme.space.md - Theme.space.xxs

                Item {
                    width: parent.width
                    height: Math.max(checkUpdates.height, updateAll.height)

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: page.updateCount === 0
                        textFormat: Text.PlainText
                        text: ExtensionUpdates.sources > 0 ? qsTr("Every extension is up to date")
                                                           : qsTr("None of these extensions says where to look for updates")
                        color: Theme.colors.textTertiary
                        font: Theme.type.small.font
                    }

                    Row {
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Theme.space.sm

                        Button {
                            id: checkUpdates

                            objectName: "checkUpdates"
                            small: true
                            visible: ExtensionUpdates.sources > 0
                            enabled: !ExtensionUpdates.checking
                            iconName: "refresh"
                            text: ExtensionUpdates.checking ? qsTr("Checking…") : qsTr("Check for updates")
                            onClicked: ExtensionUpdates.check()
                        }

                        Button {
                            id: updateAll

                            objectName: "updateAll"
                            small: true
                            visible: page.updateCount > 0 || ExtensionUpdates.updatingAll
                            enabled: !ExtensionUpdates.checking && !ExtensionUpdates.updatingAll
                                     && ExtensionUpdates.downloading === "" && !ExtensionHost.installing
                                     && !page.bisecting
                            busy: ExtensionUpdates.updatingAll
                            iconName: "refresh"
                            text: ExtensionUpdates.updatingAll ? qsTr("Updating… %n left", "", ExtensionUpdates.queued)
                                                               : qsTr("Update all")
                            onClicked: ExtensionUpdates.updateAll()
                        }
                    }
                }

                Repeater {
                    model: page.tab === 2 ? page.updates : []

                    delegate: Card {
                        id: updateCard

                        required property var modelData
                        readonly property var offer: ExtensionUpdates.states[updateCard.modelData.id] ?? ({})
                        readonly property var kinds: ExtensionLook.capabilities(updateCard.modelData)
                        readonly property string lead: updateCard.kinds.length > 0 ? updateCard.kinds[0] : ""
                        readonly property bool fetching: ExtensionUpdates.downloading === updateCard.modelData.id

                        objectName: "extensionUpdateRow"
                        width: parent.width
                        topPadding: Theme.space.md
                        bottomPadding: Theme.space.md
                        leftPadding: Theme.space.md + Theme.space.xxs
                        rightPadding: Theme.space.md + Theme.space.xxs

                        Item {
                            width: updateCard.availableWidth
                            implicitHeight: Math.max(updateTile.height, updateText.implicitHeight)

                            Tile {
                                id: updateTile

                                anchors.verticalCenter: parent.verticalCenter
                                large: true
                                iconName: ExtensionLook.icon(updateCard.lead)
                                tone: ExtensionLook.tone(updateCard.lead)
                            }

                            Column {
                                id: updateText

                                anchors.left: updateTile.right
                                anchors.leftMargin: Theme.space.md + Theme.space.xxs
                                anchors.right: updateButton.left
                                anchors.rightMargin: Theme.space.md
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: Theme.space.xs

                                Row {
                                    spacing: Theme.space.sm

                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        textFormat: Text.PlainText
                                        text: updateCard.modelData.name
                                        color: Theme.colors.textPrimary
                                        font: Theme.type.head.font
                                    }

                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        textFormat: Text.PlainText
                                        text: qsTr("%1 → %2").arg(updateCard.offer.fromVersion ?? updateCard.modelData.version)
                                                             .arg(updateCard.offer.version ?? "")
                                        color: Theme.colors.textTertiary
                                        font: Theme.type.cap.figures
                                    }

                                    Chip {
                                        anchors.verticalCenter: parent.verticalCenter
                                        visible: updateCard.offer.needsPermissions === true
                                        tone: "warn"
                                        iconName: "shield"
                                        text: qsTr("Needs a new permission: %1").arg((updateCard.offer.newPermissions ?? [])
                                                                                     .join(qsTr(", ", "list separator")))
                                    }
                                }

                                Text {
                                    width: parent.width
                                    visible: text !== ""
                                    textFormat: Text.PlainText
                                    text: updateCard.fetching
                                          ? qsTr("Downloading… %1%").arg(Math.round(ExtensionUpdates.progress * 100))
                                          : updateCard.offer.notes ?? ""
                                    wrapMode: Text.Wrap
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                    color: Theme.colors.textSecondary
                                    font: Theme.type.cap.font
                                }
                            }

                            Button {
                                id: updateButton

                                objectName: "extensionUpdate"
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                enabled: updateCard.fetching
                                         || (ExtensionUpdates.downloading === "" && !ExtensionUpdates.updatingAll
                                             && !ExtensionHost.installing && !page.bisecting)
                                small: true
                                tone: updateCard.fetching ? "ghost" : "primary"
                                text: updateCard.fetching ? qsTr("Cancel") : qsTr("Update")
                                Accessible.description: updateCard.modelData.name
                                onClicked: {
                                    if (updateCard.fetching)
                                        ExtensionUpdates.cancel()
                                    else
                                        ExtensionUpdates.update(updateCard.modelData.id)
                                }
                            }
                        }
                    }
                }
            }

            Flow {
                objectName: "extensionGrid"
                width: cards.width
                visible: page.tab === 0 && page.shown.length > 0
                spacing: page.gap

                Repeater {
                    model: page.tab === 0 ? page.shown : []

                    delegate: Item {
                        id: cardRow

                        required property var modelData

                        readonly property bool highlighted: page.highlighted !== ""
                                                            && page.highlighted === cardRow.modelData.id

                        property bool menuClosing: false
                        property bool reopenOnClose: false

                        objectName: "extensionCard"
                        width: page.cardWidth
                        height: Theme.size.extensionCardHeight

                        activeFocusOnTab: true
                        Accessible.role: Accessible.ListItem
                        Accessible.name: cardRow.modelData.name
                        Accessible.onPressAction: cardRow.openMenu()
                        Keys.onSpacePressed: event => cardRow.openFromKey(event)
                        Keys.onReturnPressed: event => cardRow.openFromKey(event)
                        Keys.onEnterPressed: event => cardRow.openFromKey(event)
                        Keys.onPressed: event => {
                            if (event.key === Qt.Key_Menu
                                || (event.key === Qt.Key_F10 && (event.modifiers & Qt.ShiftModifier)))
                                cardRow.openFromKey(event)
                        }

                        function openMenu() {
                            if (cardRow.menuClosing) {
                                cardRow.reopenOnClose = true
                                return
                            }
                            moreMenu.popup(moreButton, moreButton.width - moreMenu.width, moreButton.height + Theme.space.xs)
                        }

                        function openFromKey(event: KeyEvent) {
                            event.accepted = true
                            if (!event.isAutoRepeat)
                                cardRow.openMenu()
                        }

                        onHighlightedChanged: {
                            if (cardRow.highlighted)
                                revealer.request(cardRow)
                        }
                        Component.onCompleted: {
                            if (cardRow.highlighted)
                                revealer.request(cardRow)
                        }

                        FocusRing {
                            visible: cardRow.activeFocus
                            baseRadius: Theme.radius.lg
                        }

                        Card {
                            id: card

                            width: cardRow.width
                            height: cardRow.height
                            active: cardRow.highlighted
                            topPadding: Theme.space.md + Theme.space.xxs
                            bottomPadding: Theme.space.md
                            leftPadding: Theme.space.md + Theme.space.xxs
                            rightPadding: Theme.space.md + Theme.space.xxs

                            readonly property bool superseded: cardRow.modelData.superseded === true
                            readonly property var errors: cardRow.modelData.problems.filter(item => item.severity === "error")
                            readonly property bool failing: (!cardRow.modelData.usable && !card.superseded) || card.errors.length > 0
                            readonly property var kinds: ExtensionLook.capabilities(cardRow.modelData)
                            readonly property string lead: card.kinds.length > 0 ? card.kinds[0] : ""
                            readonly property string stateText: card.superseded ? qsTr("Not used")
                                                                : !cardRow.modelData.usable ? ""
                                                                : !cardRow.modelData.enabled ? qsTr("Off")
                                                                : !cardRow.modelData.active && !card.failing ? qsTr("Not loaded")
                                                                : ""
                            readonly property var health: cardRow.modelData.health ?? ({})
                            readonly property string healthText: page.healthText(card.health)
                            readonly property string noticeText: cardRow.modelData.problems.some(item => item.code === "consent-required")
                                                                 ? qsTr("Turn it on again to allow what's new")
                                                                 : card.healthText
                            readonly property var publisher: cardRow.modelData.publisher ?? ({})
                            readonly property string publisherState: card.publisher.state ?? ""
                            readonly property string offered: cardRow.modelData.builtin
                                                              ? "" : ExtensionUpdates.states[cardRow.modelData.id]?.version ?? ""
                            readonly property bool fetching: card.offered !== ""
                                                             && ExtensionUpdates.downloading === cardRow.modelData.id

                            TapHandler {
                                acceptedButtons: Qt.RightButton
                                gesturePolicy: TapHandler.ReleaseWithinBounds
                                onTapped: eventPoint => {
                                    const spot = card.mapToItem(moreButton, eventPoint.position.x, eventPoint.position.y)
                                    moreMenu.popup(moreButton, spot.x, spot.y)
                                }
                            }

                            Item {
                                width: card.availableWidth
                                height: card.availableHeight

                                Tile {
                                    id: cardTile

                                    large: true
                                    iconName: ExtensionLook.icon(card.lead)
                                    tone: ExtensionLook.tone(card.lead)
                                }

                                Column {
                                    anchors.left: cardTile.right
                                    anchors.leftMargin: Theme.space.md
                                    anchors.right: toggle.left
                                    anchors.rightMargin: Theme.space.sm
                                    y: (cardTile.height - height) / 2

                                    Row {
                                        width: parent.width
                                        spacing: Theme.space.sm - Theme.space.xxs

                                        Text {
                                            id: nameText

                                            width: Math.min(implicitWidth, parent.width - versionText.width - parent.spacing)
                                            textFormat: Text.PlainText
                                            text: cardRow.modelData.name
                                            color: Theme.colors.textPrimary
                                            font: Theme.type.head.font
                                            elide: Text.ElideRight

                                            HoverHandler {
                                                id: nameHover
                                            }

                                            Tooltip {
                                                text: cardRow.modelData.name
                                                wanted: nameText.truncated && nameHover.hovered
                                            }
                                        }

                                        Text {
                                            id: versionText

                                            anchors.baseline: nameText.baseline
                                            visible: text !== ""
                                            textFormat: Text.PlainText
                                            text: cardRow.modelData.version
                                            color: Theme.colors.textTertiary
                                            font: Theme.type.cap.figures
                                        }
                                    }

                                    Row {
                                        width: parent.width
                                        topPadding: Theme.space.xxs
                                        spacing: Theme.space.xs

                                        Text {
                                            id: bylineText

                                            objectName: "publisherText"
                                            width: Math.min(implicitWidth, parent.width - (signatureMark.visible
                                                                                           ? signatureMark.width + parent.spacing : 0))
                                            textFormat: Text.PlainText
                                            text: page.byline(cardRow.modelData)
                                            color: cardRow.modelData.builtin ? Theme.colors.textTertiary : Theme.colors.accentText
                                            font: Theme.type.cap.font
                                            elide: Text.ElideRight

                                            HoverHandler {
                                                id: bylineHover
                                            }

                                            Tooltip {
                                                text: [bylineText.text, card.publisher.text ?? ""].filter(part => part !== "").join(" · ")
                                                wanted: bylineHover.hovered && (bylineText.truncated || (card.publisher.text ?? "") !== "")
                                            }
                                        }

                                        Icon {
                                            id: signatureMark

                                            anchors.verticalCenter: bylineText.verticalCenter
                                            visible: card.publisherState !== ""
                                            name: page.publisherIcon(card.publisherState)
                                            size: Theme.size.iconTiny
                                            color: page.publisherColor(card.publisherState)
                                            Accessible.role: Accessible.StaticText
                                            Accessible.name: card.publisher.text ?? ""
                                        }
                                    }
                                }

                                Switch {
                                    id: toggle

                                    objectName: "extensionToggle"
                                    anchors.right: parent.right
                                    enabled: cardRow.modelData.usable && !ExtensionHost.installing && !page.bisecting
                                    checked: cardRow.modelData.enabled
                                    Accessible.name: cardRow.modelData.name
                                    onToggled: on => ExtensionHost.enable(cardRow.modelData.id, on)
                                }

                                Text {
                                    id: descriptionText

                                    y: cardTile.height + Theme.space.md - Theme.space.xxs
                                    width: parent.width
                                    height: Theme.size.extensionDescription
                                    textFormat: Text.PlainText
                                    text: cardRow.modelData.description ?? ""
                                    color: Theme.colors.textSecondary
                                    font: Theme.type.cap.font
                                    lineHeight: Theme.size.extensionDescriptionLine
                                    lineHeightMode: Text.FixedHeight
                                    wrapMode: Text.Wrap
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                }

                                Flow {
                                    y: descriptionText.y + descriptionText.height + Theme.space.md - Theme.space.xxs
                                    width: parent.width
                                    height: Theme.size.chip
                                    clip: true
                                    spacing: Theme.space.xs

                                    Repeater {
                                        model: card.kinds

                                        delegate: Chip {
                                            required property string modelData

                                            objectName: "capabilityBadge"
                                            text: page.pointLabel(modelData)
                                        }
                                    }
                                }

                                Item {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    height: Theme.size.buttonTiny

                                    Row {
                                        anchors.left: parent.left
                                        anchors.right: cardButtons.left
                                        anchors.rightMargin: Theme.space.sm
                                        anchors.verticalCenter: parent.verticalCenter
                                        spacing: Theme.space.xs + Theme.size.stroke
                                        visible: footNote.text !== ""

                                        Icon {
                                            anchors.verticalCenter: parent.verticalCenter
                                            name: card.failing ? "xc" : card.noticeText !== "" ? "alert"
                                                  : card.offered !== "" ? "sparkles" : "pause"
                                            size: Theme.size.iconSmall
                                            color: footNote.color
                                        }

                                        Text {
                                            id: footNote

                                            objectName: "footNote"
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: parent.width - Theme.size.iconSmall - parent.spacing
                                            textFormat: Text.PlainText
                                            text: card.failing
                                                  ? page.failureText(card.errors, cardRow.modelData.writtenFor ?? "")
                                                  : card.noticeText !== ""
                                                    ? card.noticeText
                                                    : card.fetching
                                                      ? qsTr("Downloading %1… %2%").arg(card.offered)
                                                            .arg(Math.round(ExtensionUpdates.progress * 100))
                                                      : card.offered !== ""
                                                        ? qsTr("Update available: %1").arg(card.offered)
                                                        : card.stateText
                                            color: card.failing ? Theme.colors.dangerText
                                                 : card.noticeText !== "" ? Theme.colors.warningText
                                                 : card.offered !== "" ? Theme.colors.infoText
                                                 : Theme.colors.textTertiary
                                            font: Theme.type.cap.font
                                            elide: Text.ElideRight
                                        }
                                    }

                                    Row {
                                        id: cardButtons

                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        spacing: Theme.space.xs

                                        Button {
                                            objectName: "extensionSettings"
                                            visible: ExtensionLook.showsSettings(cardRow.modelData,
                                                                                 (HardwareAccess.grants[cardRow.modelData.id] ?? []).length
                                                                                 + (FileAccess.folders[cardRow.modelData.id] ?? []).length)
                                                     || ExtensionPanels.panels.some(each => each.where === "extension"
                                                                                            && each.extension === cardRow.modelData.id)
                                            tiny: true
                                            tone: "ghost"
                                            iconName: "sliders"
                                            text: qsTr("Settings")
                                            Accessible.description: cardRow.modelData.name
                                            onClicked: page.openSettings(cardRow.modelData)
                                        }

                                        Button {
                                            id: moreButton

                                            objectName: "extensionMore"
                                            tiny: true
                                            tone: "ghost"
                                            iconName: "dots"
                                            description: qsTr("More")
                                            toolTip: description
                                            onClicked: cardRow.openMenu()

                                            Menu {
                                                id: moreMenu

                                                objectName: "extensionCardMenu"

                                                onOpenedChanged: cardRow.menuClosing = !opened && visible
                                                onClosed: {
                                                    cardRow.menuClosing = false
                                                    if (!cardRow.reopenOnClose)
                                                        return
                                                    cardRow.reopenOnClose = false
                                                    cardRow.openMenu()
                                                }

                                                MenuItem {
                                                    objectName: "extensionDetailsItem"
                                                    iconName: "info"
                                                    text: qsTr("Details…")
                                                    onTriggered: page.showDetails(cardRow.modelData)
                                                }

                                                MenuItem {
                                                    objectName: "extensionUpdateItem"
                                                    visible: card.offered !== ""
                                                    iconName: "refresh"
                                                    text: qsTr("Update to %1").arg(card.offered)
                                                    onTriggered: ExtensionUpdates.update(cardRow.modelData.id)
                                                }

                                                MenuItem {
                                                    enabled: cardRow.modelData.usable
                                                    iconName: "share"
                                                    text: qsTr("Export…")
                                                    onTriggered: page.startExport(cardRow.modelData)
                                                }

                                                MenuItem {
                                                    visible: !cardRow.modelData.builtin
                                                    enabled: !ExtensionHost.installing
                                                    iconName: "trash"
                                                    danger: true
                                                    text: qsTr("Remove…")
                                                    onTriggered: page.confirmRemoval(cardRow.modelData)
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    ExtensionSettingsSheet {
        id: settingsSheet
    }

    Dialog {
        id: detailsDialog

        property string entryKey: ""
        readonly property var entry: ExtensionHost.entries.find(each => each.key === detailsDialog.entryKey) ?? null
        readonly property var shown: detailsDialog.entry ?? ({})
        readonly property var kinds: detailsDialog.entry !== null ? ExtensionLook.capabilities(detailsDialog.entry) : []
        readonly property string lead: detailsDialog.kinds.length > 0 ? detailsDialog.kinds[0] : ""

        onEntryChanged: {
            if (detailsDialog.opened && detailsDialog.entryKey !== "" && detailsDialog.entry === null)
                detailsDialog.close()
        }

        objectName: "extensionDetailsDialog"
        implicitWidth: Theme.size.extensionDetails
        iconName: ExtensionLook.icon(detailsDialog.lead)
        tone: ExtensionLook.tone(detailsDialog.lead)
        title: detailsDialog.shown.name ?? ""
        subtitle: [qsTr("Extension"), detailsDialog.shown.version ?? "",
                   (detailsDialog.shown.writtenFor ?? "") !== ""
                   ? qsTr("Made for GameScrcpy %1").arg(detailsDialog.shown.writtenFor) : "",
                   detailsDialog.shown.name !== undefined ? page.byline(detailsDialog.shown) : "",
                   detailsDialog.shown.license ?? ""].filter(part => part !== "").join(" · ")
        acceptText: qsTr("Close")
        rejectText: ""
        alternativeText: detailsDialog.shown.usable === true ? qsTr("Export as extension package…") : ""
        onAlternativeChosen: page.startExport(detailsDialog.shown)

        Column {
            width: parent.width

            Text {
                width: parent.width
                visible: text !== ""
                textFormat: Text.PlainText
                text: detailsDialog.shown.description ?? ""
                color: Theme.colors.textSecondary
                font: Theme.type.cap.font
                lineHeight: Theme.size.detailsLine
                lineHeightMode: Text.FixedHeight
                wrapMode: Text.Wrap
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            Column {
                width: parent.width
                visible: (detailsDialog.shown.problems ?? []).length > 0
                topPadding: Theme.space.md
                spacing: Theme.space.sm

                Repeater {
                    model: detailsDialog.shown.problems ?? []

                    delegate: InlineAlert {
                        required property var modelData

                        width: parent.width
                        tone: modelData.severity === "error" ? "bad" : modelData.severity === "warning" ? "warn" : "info"
                        compact: true
                        title: modelData.detail ?? ""
                        detail: modelData.hint ?? ""
                        technicalDetail: modelData.path ? modelData.code + " · " + modelData.path : modelData.code ?? ""
                    }
                }
            }

            DetailHead {
                visible: additions.list.length > 0
                text: qsTr("What it provides")
            }

            Column {
                id: additions

                readonly property var list: detailsDialog.opened && (detailsDialog.shown.id ?? "") !== ""
                                            ? ExtensionHost.additionsOf(detailsDialog.shown.id) : []

                objectName: "extensionAdditions"
                width: parent.width
                visible: additions.list.length > 0

                Repeater {
                    model: additions.list

                    delegate: DetailRow {
                        id: added

                        required property var modelData

                        objectName: "extensionAddition"
                        iconName: added.modelData.kind === "panel" ? "panelb"
                                : added.modelData.kind === "menu" ? "list"
                                : added.modelData.kind === "block" ? "workflow"
                                : added.modelData.kind === "theme" ? "palette"
                                : added.modelData.kind === "status" ? "activity" : "sliders"
                        title: added.modelData.title ?? ""
                        note: page.placeOf(added.modelData.location ?? "", added.modelData.detail ?? "")
                    }
                }
            }

            DetailHead {
                visible: (detailsDialog.shown.permissions ?? []).length > 0
                text: qsTr("Permissions")
            }

            Repeater {
                model: detailsDialog.shown.permissions ?? []

                delegate: DetailRow {
                    id: permissionRow

                    required property var modelData

                    tiled: false
                    iconName: "shield"
                    title: permissionRow.modelData.title
                    note: [(permissionRow.modelData.reason ?? "") !== ""
                           ? qsTr("The author says: %1").arg(permissionRow.modelData.reason) : "",
                           permissionRow.modelData.scope ?? ""].filter(part => part !== "").join("\n")
                }
            }

            DetailHead {
                visible: publisherDetails.visible
                text: qsTr("Publisher")
            }

            DetailRow {
                id: publisherDetails

                readonly property string kind: detailsDialog.shown.publisher?.state ?? ""

                objectName: "publisherDetails"
                visible: publisherDetails.kind !== ""
                tiled: false
                iconName: page.publisherIcon(publisherDetails.kind)
                ink: page.publisherColor(publisherDetails.kind)
                title: detailsDialog.shown.publisher?.text ?? ""
                note: page.publisherNote(publisherDetails.kind)
            }

            Column {
                id: updateDetails

                readonly property var record: ExtensionUpdates.states[detailsDialog.shown.id ?? ""] ?? null
                readonly property string offered: updateDetails.record?.version ?? ""

                objectName: "extensionUpdateFacts"
                width: parent.width
                visible: updateDetails.record !== null && detailsDialog.shown.builtin !== true

                DetailHead {
                    text: qsTr("Updates")
                }

                DetailNote {
                    objectName: "updateSource"
                    text: [qsTr("From %1").arg(updateDetails.record?.host ?? ""),
                           (updateDetails.record?.checked ?? "") !== ""
                               ? qsTr("last checked %1").arg(new Date(updateDetails.record.checked)
                                                             .toLocaleString(Qt.locale(), Locale.ShortFormat))
                               : qsTr("not checked yet")].join(" · ")
                }

                DetailNote {
                    objectName: "updateProblem"
                    topPadding: Theme.space.xs
                    text: updateDetails.record?.problem ?? ""
                    color: Theme.colors.warningText
                }

                DetailRow {
                    objectName: "updateOffer"
                    visible: updateDetails.offered !== ""
                    iconName: "refresh"
                    title: qsTr("%1 → %2").arg(updateDetails.record?.fromVersion ?? detailsDialog.shown.version ?? "")
                                          .arg(updateDetails.offered)
                    note: [(updateDetails.record?.released ?? "") !== ""
                           ? qsTr("Released %1").arg(updateDetails.record.released) : "",
                           updateDetails.record?.needsPermissions === true
                           ? qsTr("Needs a new permission: %1").arg((updateDetails.record?.newPermissions ?? [])
                                                                    .join(qsTr(", ", "list separator"))) : "",
                           updateDetails.record?.notes ?? ""].filter(part => part !== "").join("\n")

                    Button {
                        objectName: "skipUpdate"
                        tiny: true
                        tone: "ghost"
                        text: qsTr("Skip this version")
                        onClicked: ExtensionUpdates.skip(detailsDialog.shown.id)
                    }

                    Button {
                        objectName: "detailsUpdate"
                        tiny: true
                        tone: "primary"
                        enabled: ExtensionUpdates.downloading === "" && !ExtensionUpdates.updatingAll
                                 && !ExtensionHost.installing && !page.bisecting
                        text: qsTr("Update")
                        onClicked: {
                            ExtensionUpdates.update(detailsDialog.shown.id)
                            detailsDialog.close()
                        }
                    }
                }

                DetailNote {
                    objectName: "updateSkipped"
                    visible: updateDetails.offered === "" && (updateDetails.record?.skipped ?? "") !== ""
                    topPadding: Theme.space.xs
                    text: qsTr("Version %1 is skipped; a newer one will be offered").arg(updateDetails.record?.skipped ?? "")
                }
            }

            DetailHead {
                visible: (detailsDialog.shown.points ?? []).length > 0 || nativeDetails.text !== ""
                         || (detailsDialog.shown.locales ?? []).length > 0
                text: qsTr("Also")
            }

            DetailNote {
                text: (detailsDialog.shown.points ?? []).length > 0
                      ? qsTr("Adds %1").arg((detailsDialog.shown.points ?? []).map(point => page.pointName(point))
                                            .join(qsTr(", ", "list separator"))) : ""
            }

            DetailNote {
                id: nativeDetails

                objectName: "nativeDetails"
                text: page.nativeText(detailsDialog.shown.native)
            }

            DetailNote {
                objectName: "localeDetails"
                text: (detailsDialog.shown.locales ?? []).length > 0
                      ? qsTr("Languages: %1").arg((detailsDialog.shown.locales ?? [])
                                                  .map(item => qsTr("%1 (%2)").arg(item.name).arg(item.locale))
                                                  .join(qsTr(", ", "list separator"))) : ""
            }

            DetailHead {
                visible: extensionPanelList.visible
                text: qsTr("Panels it adds")
            }

            Column {
                id: extensionPanelList

                objectName: "extensionPanelList"
                width: parent.width
                visible: (detailsDialog.shown.panels ?? []).length > 0

                Repeater {
                    model: detailsDialog.shown.panels ?? []

                    delegate: DetailRow {
                        id: panelRow

                        required property var modelData
                        readonly property bool troubled: (panelRow.modelData.problem ?? "") !== ""

                        iconName: panelRow.troubled ? "alert"
                                  : ExtensionPanels.iconOf(panelRow.modelData.icon ?? "") || "panelb"
                        iconPath: panelRow.troubled ? "" : panelRow.modelData.iconPath ?? ""
                        title: panelRow.modelData.title
                        note: panelRow.troubled ? panelRow.modelData.problem : page.placeName(panelRow.modelData.where)
                        noteInk: panelRow.troubled ? Theme.colors.warningText : Theme.colors.textTertiary
                    }
                }
            }

            DetailHead {
                visible: extensionServiceList.visible
                text: qsTr("Services it offers to other extensions")
            }

            Column {
                id: extensionServiceList

                objectName: "extensionServiceList"
                width: parent.width
                visible: (detailsDialog.shown.services ?? []).length > 0

                Repeater {
                    model: detailsDialog.shown.services ?? []

                    delegate: DetailRow {
                        id: serviceRow

                        required property var modelData

                        objectName: "extensionServiceItem"
                        iconName: "plug"
                        title: serviceRow.modelData.title
                        note: [serviceRow.modelData.description ?? "", serviceRow.modelData.call ?? ""]
                              .filter(part => part !== "").join("\n")
                    }
                }
            }

            DetailHead {
                visible: extensionConverterList.visible
                text: qsTr("File types it converts")
            }

            Column {
                id: extensionConverterList

                objectName: "extensionConverterList"
                width: parent.width
                visible: (detailsDialog.shown.converters ?? []).length > 0

                Repeater {
                    model: detailsDialog.shown.converters ?? []

                    delegate: DetailRow {
                        id: converterRow

                        required property var modelData

                        objectName: "extensionConverterItem"
                        iconName: "doc"
                        title: converterRow.modelData.title
                        note: page.convertText(converterRow.modelData)
                    }
                }
            }

            DetailHead {
                visible: localConnections.visible
                text: qsTr("Connections")
            }

            DetailRow {
                id: localConnections

                readonly property var open: LocalServers.ports[detailsDialog.shown.id] ?? []

                objectName: "localConnections"
                visible: detailsDialog.shown.localConnections !== undefined
                tiled: false
                iconName: "plug"
                title: qsTr("Accept connections from programs on this computer")
                note: localConnections.open.length > 0
                      ? qsTr("Listening on %1").arg(localConnections.open.map(port => "127.0.0.1:" + port).join(", "))
                      : qsTr("Not listening now")

                Switch {
                    objectName: "localConnectionsToggle"
                    checked: detailsDialog.shown.localConnections === true
                    Accessible.name: qsTr("Accept connections from programs on this computer")
                    onToggled: on => ExtensionHost.setLocalConnections(detailsDialog.shown.id, on)
                }
            }

            Flow {
                id: tourButtons

                readonly property var tours: ExtensionHost.tours.filter(tour => tour.extension === detailsDialog.shown.id)

                objectName: "extensionTours"
                width: parent.width
                visible: tourButtons.tours.length > 0
                topPadding: Theme.space.md
                spacing: Theme.space.xs

                Repeater {
                    model: tourButtons.tours

                    delegate: Button {
                        required property var modelData

                        tiny: true
                        tone: "ghost"
                        iconName: "compass"
                        text: qsTr("Tour: %1").arg(modelData.title)
                        onClicked: {
                            detailsDialog.close()
                            page.tourRequested(modelData.key)
                        }
                    }
                }
            }

            Item {
                width: parent.width
                height: healthHead.height
                visible: extensionHealth.visible

                DetailHead {
                    id: healthHead

                    width: parent.width - clearHealth.width
                    text: qsTr("Health")
                }

                Button {
                    id: clearHealth

                    objectName: "clearHealth"
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    tiny: true
                    tone: "ghost"
                    text: qsTr("Clear the record")
                    onClicked: ExtensionHost.clearHealth(detailsDialog.shown.id)
                }
            }

            Column {
                id: extensionHealth

                objectName: "extensionHealth"
                width: parent.width
                visible: (detailsDialog.shown.health?.events ?? []).length > 0

                Repeater {
                    model: detailsDialog.shown.health?.events ?? []

                    delegate: DetailRow {
                        id: eventRow

                        required property var modelData

                        tiled: false
                        iconName: eventRow.modelData.kind === "crashed" ? "xc" : "power"
                        ink: Theme.colors.warningText
                        title: page.eventText(eventRow.modelData)
                        note: [new Date(eventRow.modelData.at).toLocaleString(Qt.locale(), Locale.ShortFormat),
                               eventRow.modelData.version,
                               eventRow.modelData.report !== "" ? qsTr("crash report %1").arg(eventRow.modelData.report) : ""]
                              .filter(part => part !== "").join(" · ")
                    }
                }
            }
        }
    }

    FileDialog {
        id: installDialog

        title: qsTr("Install extension")
        nameFilters: [qsTr("GameScrcpy extensions and bundles (*.gsext *.gsbundle)")]
        onAccepted: {
            DialogFolders.remember(installDialog, "extensions")
            page.packageChosen(installDialog.selectedFile.toString())
        }
    }

    FileDialog {
        id: bundleExport

        title: qsTr("Export bundle")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "gsbundle"
        nameFilters: [qsTr("GameScrcpy bundle (*.gsbundle)")]
        onAccepted: {
            DialogFolders.remember(bundleExport, "extensions")
            page.failure = ""
            const url = bundleExport.selectedFile.toString()
            const name = decodeURIComponent(url.substring(url.lastIndexOf("/") + 1)).replace(/\.gsbundle$/i, "")
            const ids = [...new Set(page.extensions.filter(entry => entry.enabled).map(entry => entry.id))]
            if (!ExtensionHost.exportBundle(ids, name, url))
                page.failure = qsTr("Could not export the bundle.")
        }
    }

    FileDialog {
        id: exportDialog

        property string extensionId
        property string extensionVersion
        property string extensionName

        title: qsTr("Export %1").arg(exportDialog.extensionName)
        fileMode: FileDialog.SaveFile
        defaultSuffix: "gsext"
        nameFilters: [qsTr("GameScrcpy extension (*.gsext)")]
        onAccepted: {
            DialogFolders.remember(exportDialog, "extensions")
            if (!ExtensionHost.exportTo(exportDialog.extensionId, exportDialog.extensionVersion,
                                        exportDialog.selectedFile.toString()))
                page.failure = qsTr("Could not export %1.").arg(exportDialog.extensionName)
        }
    }

    Dialog {
        id: removeDialog

        property string extensionId
        property string extensionVersion
        property string extensionName
        property string extensionFolder
        property bool superseded

        title: qsTr("Remove %1?").arg(removeDialog.extensionName)
        acceptText: qsTr("Remove")
        danger: true
        onAccepted: {
            const removed = removeDialog.extensionFolder !== ""
                          ? ExtensionHost.removeFolder(removeDialog.extensionFolder)
                          : ExtensionHost.remove(removeDialog.extensionId, removeDialog.extensionVersion)
            if (!removed)
                page.failure = qsTr("Could not remove %1.").arg(removeDialog.extensionName)
        }

        Text {
            width: parent.width
            textFormat: Text.PlainText
            text: removeDialog.superseded
                  ? qsTr("This copy of version %1 is deleted from this computer. The built-in version stays.").arg(removeDialog.extensionVersion)
                  : qsTr("Version %1 is moved to Recently deleted. You can put it back from there, and its settings and data come back with it.").arg(removeDialog.extensionVersion)
            color: Theme.colors.textSecondary
            font: Theme.type.body.font
            wrapMode: Text.Wrap
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }
    }

    TourOverlay {
        id: tour

        anchors.fill: parent
        objectName: "extensionsTour"
        tourKey: "extensions"
        title: qsTr("Extensions")
        settings: AppSettings
        startWhen: page.visible && !AppSettings.toursQuiet
        steps: [
            {
                target: function() { return tour.findItem(page, "extensionCard") },
                optional: true,
                title: qsTr("An extension card"),
                text: qsTr("The card tells what the extension adds and what it may do.")
            },
            {
                target: function() { return tour.findItem(page, "extensionToggle") },
                optional: true,
                title: qsTr("Turn it on"),
                text: qsTr("An extension only loads once its switch is on. Turning it on allows the permissions it "
                           + "asks for.")
            },
            {
                target: function() { return tour.findItem(page, "extensionSettings") },
                optional: true,
                title: qsTr("Settings"),
                text: qsTr("Extensions that have settings are set up here.")
            },
            {
                target: function() { return tour.findItem(page, "extensionDetails") },
                optional: true,
                title: qsTr("Details"),
                text: qsTr("See everything it adds, the permissions it asked for and any problem it ran into.")
            },
            {
                target: function() { return tour.findItem(page, "installExtension") },
                title: qsTr("Install from file"),
                text: qsTr("Add an extension from a .gsext package. Before it installs, it shows what the extension "
                           + "may do.")
            },
            {
                target: function() { return tour.findItem(page, "findProblem") },
                optional: true,
                title: qsTr("Find a problem extension"),
                text: qsTr("When something goes wrong, this turns half of the extensions off at a time to find the "
                           + "one that causes it.")
            },
            {
                target: function() { return tour.findItem(page, "exportBundle") },
                optional: true,
                title: qsTr("Export bundle"),
                text: qsTr("Pack the extensions you use into one bundle file to set up another computer or share "
                           + "them.")
            },
            {
                centered: true,
                title: qsTr("That's extensions"),
                text: qsTr("Extensions only do what you allowed. Help can replay this tour.")
            }
        ]
        advance: {
            switch (tour.step) {
            case 2:
                return page.enabledCount !== page.tourBaseEnabled
            case 4:
                return settingsSheet.opened || detailsDialog.opened
            case 5:
                return installDialog.visible
            }
            return false
        }
        onStarted: page.tourBaseEnabled = page.enabledCount
    }

    function startTour() {
        tour.restart()
    }
}
