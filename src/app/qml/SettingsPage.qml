pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import QtQml.Models
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App
import "ExtensionLook.js" as ExtensionLook

Item {
    id: page

    property string current: "video"
    property var phone: ({})
    property string videoProblem
    property bool searchOpen: false
    property string shortcutQuery
    property bool shortcutAssignedOnly
    readonly property bool narrow: page.Window.window !== null && page.Window.window.width < Theme.size.narrowWindow
    readonly property string currentText: (page.navGroups.find(entry => entry.name === page.current) ?? {}).title ?? ""
    readonly property real titleReserve: scopeRow.visible ? scopeRow.width + Theme.space.lg : 0
    readonly property int nativeSide: phone.longSide ?? 0
    readonly property var ownGrants: HardwareAccess.grants["mine"] ?? []
    readonly property var ownFolders: FileAccess.folders["mine"] ?? []
    readonly property var settingsPanels: ExtensionPanels.panels.filter(entry => entry.where === "settings")

    readonly property var navGroups: {
        if (!SettingsCatalog.scoped)
            return page.groups
        const pages = SettingsCatalog.perDevicePages
        const list = []
        let heading = null
        for (const entry of page.groups) {
            if (entry.label !== undefined) {
                heading = entry
                continue
            }
            if (!page.pagesOf(entry.name).some(name => pages.indexOf(name) >= 0))
                continue
            if (heading !== null) {
                list.push(heading)
                heading = null
            }
            list.push(entry)
        }
        return list
    }

    readonly property var groupIcons: ({
        video: "monitor", window: "monplay", audio: "vol", input: "gamepad", shortcuts: "keyboard", phone: "phone",
        recording: "record", ai: "sparkles", mcp: "plug", appearance: "palette", startup: "power", extensions: "puzzle",
        about: "info"
    })
    readonly property var groups: SettingsCatalog.groups.map(group => ({ name: group.name, title: group.title,
                                                                         icon: page.groupIcons[group.name] ?? "" }))
    readonly property var catalogPages: ({
        video: ["video"], window: ["video"], audio: ["audio"], input: ["input"], shortcuts: ["shortcuts"],
        phone: ["general"], recording: ["video"], ai: ["ai", "assistant"], mcp: ["ai"], appearance: ["appearance"],
        startup: ["general"], extensions: ["extensions", "general"], about: ["about"]
    })
    readonly property var ownedPages: ({
        video: "video", audio: "audio", input: "input", shortcuts: "shortcuts", phone: "general", ai: "ai",
        appearance: "appearance", extensions: "extensions", about: "about"
    })

    signal diagnosticsRequested()
    signal extensionWanted(string id)
    signal globalSearchWanted(string text)

    function open(name: string) {
        search.clear()
        current = name === "assistant" ? "ai" : name === "general" ? "phone" : name
        content.contentY = 0
    }

    function stepCategory(direction: int, fromIndex: int) {
        if (SettingsCatalog.searching)
            return
        const rows = []
        for (let i = 0; i < page.navGroups.length; ++i)
            if (page.navGroups[i].label === undefined)
                rows.push(i)
        const at = rows.indexOf(fromIndex)
        if (at < 0)
            return
        const next = Math.max(0, Math.min(at + direction, rows.length - 1))
        if (rows[next] === fromIndex)
            return
        page.open(page.navGroups[rows[next]].name)
        const item = groupList.itemAt(rows[next])
        if (item !== null)
            item.groupRow.forceActiveFocus(Qt.TabFocusReason)
    }

    function showSetting(name: string, key: string) {
        search.clear()
        const row = page.rowFor(sections, key)
        let holder = row
        while (holder !== null && holder.parent !== sections)
            holder = holder.parent
        const section = holder as Section
        page.open(section !== null ? section.name : name)
        if (row !== null)
            Qt.callLater(page.reveal, row)
    }

    function rowFor(from: Item, key: string): Item {
        if (from === null)
            return null
        if ((from as SettingRow) !== null && (from as SettingRow).path === key)
            return from
        const kids = from.children
        for (let index = 0; index < kids.length; ++index) {
            const found = page.rowFor(kids[index], key)
            if (found !== null)
                return found
        }
        return null
    }

    function pagesOf(name: string): var {
        return page.catalogPages[name] ?? [name]
    }

    function focusSearch() {
        search.forceActiveFocus(Qt.ShortcutFocusReason)
    }

    function searchFor(text: string) {
        page.searchOpen = true
        search.text = text
    }

    function openCropDialog() {
        cropDialog.open()
    }

    function startTour() {
        tour.restart()
    }

    TourOverlay {
        id: tour

        anchors.fill: parent
        objectName: "settingsTour"
        tourKey: "settings"
        title: qsTr("Settings")
        settings: AppSettings
        startWhen: page.visible && !AppSettings.toursQuiet
        steps: [
            {
                target: search,
                title: qsTr("Search settings"),
                text: qsTr("Not sure where a setting is? Search for it, such as frame rate or key hints."),
                keys: searchCommand.shortcut
            },
            {
                target: nav,
                title: qsTr("Groups"),
                text: qsTr("The settings are grouped by what they change. A number next to a group counts the "
                           + "settings a phone has changed for itself.")
            },
            {
                target: content,
                title: qsTr("The settings"),
                text: qsTr("Each row says what it is for on the left and has its control on the right.")
            },
            {
                target: scopeRow,
                optional: true,
                title: qsTr("All phones or this phone"),
                text: qsTr("With a phone connected, choose this phone to change a setting for it alone; the rest "
                           + "follow the default for all phones. Reset takes a changed setting back to that "
                           + "default.")
            },
            {
                centered: true,
                title: qsTr("That's settings"),
                text: qsTr("The AI assistant's service and key are set up under AI. Help can replay this tour.")
            }
        ]
    }

    function openDevicePage() {
        const pages = SettingsCatalog.perDevicePages
        const fits = name => page.pagesOf(name).some(part => pages.indexOf(part) >= 0)
        const first = page.groups.find(group => fits(group.name))
        page.open(fits(page.current) || first === undefined ? page.current : first.name)
    }

    function shows(name: string, searchable: bool): bool {
        if (!SettingsCatalog.searching)
            return current === name
        return searchable && (SettingsCatalog.groupHits[name] ?? 0) > 0
    }

    function reveal(item: Item) {
        let shown = item
        let ancestor = item
        while (ancestor !== null && ancestor !== content.contentItem) {
            if ((ancestor as SettingRow) !== null)
                shown = ancestor
            ancestor = ancestor.parent
        }
        if (ancestor === null)
            return
        const top = shown.mapToItem(content.contentItem, 0, 0).y - Theme.space.lg
        const bottom = top + shown.height + 2 * Theme.space.lg
        if (top < content.contentY)
            content.contentY = Math.max(0, top)
        else if (bottom > content.contentY + content.height)
            content.contentY = Math.min(bottom - content.height, content.contentHeight - content.height)
    }

    function refreshPhone() {
        phone = SettingsCatalog.device === "" ? ({}) : DeviceManager.phoneDetails(SettingsCatalog.device)
        refreshVideoProblem()
    }

    function refreshVideoProblem() {
        videoProblem = SettingsCatalog.device === "" ? "" : DeviceManager.videoProblem(SettingsCatalog.device)
    }

    function settingOf(path: string): var {
        const own = SettingsCatalog.device === "" ? undefined
                                                  : (AppSettings.overrides[SettingsCatalog.device] ?? {})[path]
        return own !== undefined ? own : AppSettings.values[path]
    }

    readonly property size naturalScreen: {
        const chosen = Number(settingOf("video.displayId") ?? 0)
        const display = (phone.displays ?? []).find(entry => Number(entry.id) === chosen) ?? null
        if (display === null)
            return Qt.size(0, 0)
        const sideways = (Number(display.rotation) & 1) !== 0
        return Qt.size(Number(sideways ? display.height : display.width), Number(sideways ? display.width : display.height))
    }

    readonly property string cropProblem: {
        const width = Number(settingOf("video.cropWidth") ?? 0)
        const height = Number(settingOf("video.cropHeight") ?? 0)
        if (naturalScreen.width <= 0 || naturalScreen.height <= 0 || width <= 0 || height <= 0)
            return ""
        const fits = Number(settingOf("video.cropX") ?? 0) + width <= naturalScreen.width
                     && Number(settingOf("video.cropY") ?? 0) + height <= naturalScreen.height
        return fits ? "" : qsTr("The crop is larger than the %1 × %2 display.").arg(naturalScreen.width)
                                                                               .arg(naturalScreen.height)
    }

    function aligned(length: real, limit: int): int {
        let result = Math.round(length / 8) * 8
        if (limit > 0 && result > limit)
            result = Math.floor(limit / 8) * 8
        return Math.max(8, result)
    }

    function sentSize(maxSize: int): string {
        const longSide = phone.longSide ?? 0
        const shortSide = phone.shortSide ?? 0
        if (longSide === 0)
            return ""
        const scale = maxSize > 0 && longSide > maxSize ? maxSize / longSide : 1
        const own = longSide + " × " + shortSide
        const sent = aligned(longSide * scale, maxSize) + " × " + aligned(shortSide * scale, maxSize)
        return sent === own ? own : own + " → " + sent
    }

    function refreshText(): string {
        const hertz = phone.refreshHz ?? 0
        return hertz > 0 ? qsTr("The phone is at %1 Hz now").arg(Math.round(hertz)) : ""
    }

    function touchRateText(rate: int): string {
        if (rate > 0)
            return qsTr("A move every %1 ms").arg((1000 / Math.max(rate, 60)).toFixed(1))
        const hertz = phone.refreshHz ?? 0
        if (hertz <= 0)
            return ""
        const sent = Math.min(Math.max(2 * hertz, 120), 480)
        return qsTr("%1 times a second for the phone at %2 Hz now").arg(Math.round(sent)).arg(Math.round(hertz))
    }

    function toggleLabels(reducedBySystem: bool): var {
        return {
            system: qsTr("Follow Windows (%1)").arg(reducedBySystem ? qsTr("on") : qsTr("off")),
            on: qsTr("On"),
            off: qsTr("Off")
        }
    }

    Component.onCompleted: {
        refreshPhone()
        if (SettingsCatalog.scoped)
            openDevicePage()
    }

    CommandState {
        id: searchCommand

        command: "settings.search"
    }

    Connections {
        target: SettingsCatalog

        function onScopeChanged() {
            if (SettingsCatalog.scoped)
                page.openDevicePage()
        }
    }

    CommandState {
        id: hintsCommand

        command: "device.keyHints"
    }

    Connections {
        target: page.Window.window

        function onActiveFocusItemChanged() {
            const item = page.Window.activeFocusItem
            const reason = (item as T.Control)?.focusReason ?? (item as T.TextField)?.focusReason
            if (reason === Qt.TabFocusReason || reason === Qt.BacktabFocusReason || reason === Qt.ShortcutFocusReason)
                page.reveal(item)
        }
    }

    Connections {
        target: SettingsCatalog

        function onQueryChanged() {
            content.contentY = 0
        }

        function onScopeChanged() {
            page.refreshPhone()
        }

        function onOpenRequested() {
            page.openDevicePage()
        }
    }

    Connections {
        target: DeviceManager

        function onDetailsChanged() {
            page.refreshPhone()
        }

        function onDataChanged() {
            page.refreshVideoProblem()
        }
    }

    TextMetrics {
        id: deviceName

        font: scopeChoice.font
        text: SettingsCatalog.scopeDeviceName
        elide: Text.ElideRight
        elideWidth: Theme.size.scopeName
    }

    Toast {
        id: recordsNotice

        objectName: "recordsNotice"
    }

    Item {
        id: nav

        visible: !page.narrow
        width: page.narrow ? 0 : Theme.size.settingsNav
        anchors.top: parent.top
        anchors.bottom: parent.bottom

        SearchField {
            id: search

            parent: page.narrow ? narrowBar : nav
            x: page.narrow ? narrowBar.width - width : Theme.space.md
            y: page.narrow ? (narrowBar.height - height) / 2 : Theme.space.lg + Theme.space.xxs
            width: page.narrow ? Math.min(Theme.size.fieldWidth, narrowBar.width - categoryButton.width - Theme.space.sm)
                               : nav.width - 2 * Theme.space.md
            visible: !page.narrow || page.searchOpen || text !== ""
            dense: true
            placeholderText: qsTr("Search settings")
            shortcut: searchCommand.shortcut
            onTextChanged: SettingsCatalog.query = text
            onActiveFocusChanged: {
                if (!activeFocus && text === "")
                    page.searchOpen = false
            }
        }

        Column {
            id: groupColumn

            x: Theme.space.md
            y: Theme.space.lg + Theme.space.xxs + search.height + Theme.space.sm + Theme.space.xxs
            width: nav.width - 2 * Theme.space.md

            Repeater {
                id: groupList

                model: page.navGroups

                delegate: Item {
                    id: entry

                    required property var modelData
                    required property int index
                    readonly property bool heading: modelData.label !== undefined
                    readonly property int hits: SettingsCatalog.groupHits[entry.modelData.name ?? ""] ?? 0
                    readonly property int own: (SettingsCatalog.pageOverrides[page.ownedPages[entry.modelData.name] ?? ""]
                                                ?? []).length
                    readonly property Item groupRow: groupButton

                    width: parent ? parent.width : implicitWidth
                    height: heading ? groupLabel.implicitHeight : groupButton.implicitHeight

                    Keys.onUpPressed: page.stepCategory(-1, entry.index)
                    Keys.onDownPressed: page.stepCategory(1, entry.index)

                    Text {
                        id: groupLabel

                        visible: entry.heading
                        leftPadding: Theme.space.sm + Theme.space.xxs
                        topPadding: Theme.space.md + Theme.space.xxs
                        bottomPadding: Theme.space.xs
                        textFormat: Text.PlainText
                        text: entry.modelData.label ?? ""
                        color: Theme.colors.textTertiary
                        font: Theme.type.micro.font
                        Accessible.role: Accessible.Heading
                        Accessible.name: entry.modelData.label ?? ""
                        Accessible.ignored: !entry.heading
                    }

                    ListRow {
                        id: groupButton

                        objectName: "settingsGroup"
                        visible: !entry.heading
                        width: parent.width
                        sideNav: true
                        text: entry.modelData.title ?? ""
                        iconName: entry.modelData.icon ?? ""
                        current: !SettingsCatalog.searching && page.current === entry.modelData.name
                        detail: SettingsCatalog.searching ? (entry.hits > 0 ? String(entry.hits) : "")
                                                          : entry.own > 0 ? String(entry.own) : ""
                        Accessible.role: Accessible.PageTab
                        Accessible.description: entry.own > 0 ? qsTr("%n setting(s) of its own", "", entry.own) : ""
                        onClicked: page.open(entry.modelData.name)
                    }
                }
            }
        }
    }

    Item {
        id: narrowBar

        objectName: "settingsNarrowBar"
        visible: page.narrow
        x: Theme.space.xl
        y: Theme.space.md
        width: page.width - 2 * Theme.space.xl
        height: Theme.size.buttonSmall

        Button {
            id: categoryButton

            objectName: "settingsCategory"
            small: true
            chevron: true
            iconName: (page.navGroups.find(entry => entry.name === page.current) ?? {}).icon ?? ""
            text: SettingsCatalog.searching ? qsTr("Search results") : page.currentText
            Accessible.description: qsTr("Choose a settings group")
            onClicked: categoryMenu.popup(categoryButton, 0, categoryButton.height + Theme.space.xs)

            Menu {
                id: categoryMenu

                objectName: "settingsCategoryMenu"

                Instantiator {
                    model: page.navGroups.filter(entry => entry.label === undefined)

                    delegate: MenuItem {
                        id: categoryItem

                        required property var modelData

                        iconName: categoryItem.modelData.icon ?? ""
                        text: categoryItem.modelData.title ?? ""
                        checkable: true
                        checked: page.current === categoryItem.modelData.name
                        onTriggered: page.open(categoryItem.modelData.name)
                    }

                    onObjectAdded: (index, object) => categoryMenu.insertItem(index, object as Item)
                    onObjectRemoved: (index, object) => categoryMenu.removeItem(object as Item)
                }
            }
        }

        Button {
            objectName: "settingsSearchToggle"
            anchors.right: parent.right
            visible: !search.visible
            small: true
            tone: "ghost"
            iconName: "search"
            description: qsTr("Search settings")
            onClicked: {
                page.searchOpen = true
                search.forceActiveFocus(Qt.MouseFocusReason)
            }
        }
    }

    Item {
        id: fadeMask

        anchors.fill: content
        visible: false
        layer.enabled: true

        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop {
                    position: 0
                    color: Theme.glass.maskOpaque
                }
                GradientStop {
                    position: Math.max(0, 1 - Theme.size.settingsFade / Math.max(1, fadeMask.height))
                    color: Theme.glass.maskOpaque
                }
                GradientStop {
                    position: Math.max(0, 1 - Theme.size.settingsFadeEnd / Math.max(1, fadeMask.height))
                    color: "transparent"
                }
                GradientStop {
                    position: 1
                    color: "transparent"
                }
            }
        }
    }

    Flickable {
        id: content

        anchors.left: nav.right
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: page.narrow ? narrowBar.y + narrowBar.height : 0
        anchors.bottom: parent.bottom
        contentWidth: width
        contentHeight: sections.y + sections.implicitHeight + Theme.size.settingsBottom
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        layer.enabled: true
        layer.effect: MultiEffect {
            maskEnabled: true
            maskSource: fadeMask
            maskThresholdMin: 0
            maskSpreadAtMin: 1
        }

        T.ScrollBar.vertical: ScrollBar {}

        Row {
            id: scopeRow

            anchors.right: sections.right
            y: sections.y + (Theme.type.title.lineHeight - height) / 2
            z: 1
            visible: SettingsCatalog.scopeDevice !== ""
            spacing: Theme.space.sm + Theme.space.xxs

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: qsTr("Applies to")
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            SegmentedControl {
                id: scopeChoice

                objectName: "scopeChoice"
                small: true
                model: [qsTr("Global default"), { text: deviceName.elidedText, icon: "phone" }]
                currentIndex: SettingsCatalog.scoped ? 1 : 0
                Accessible.name: SettingsCatalog.scoped ? deviceName.text : qsTr("Global default")
                Accessible.description: qsTr("Applies to")
                onActivated: index => {
                    if (index === 1)
                        SettingsCatalog.enterDevice(SettingsCatalog.scopeDevice, SettingsCatalog.scopeDeviceName)
                    else
                        SettingsCatalog.enterGlobal()
                }
            }
        }

        Column {
            id: sections

            x: page.narrow ? Theme.space.xl : Theme.space.sm
            y: page.narrow ? Theme.space.lg : Theme.size.settingsTop
            width: page.narrow ? content.width - 2 * Theme.space.xl
                               : Math.min(content.width - Theme.space.sm - Theme.size.settingsRight, Theme.size.settingsContent)
            spacing: Theme.space.md

            Column {
                objectName: "searchHeading"
                visible: SettingsCatalog.searching
                width: parent.width
                bottomPadding: Theme.space.xs
                spacing: Theme.space.xxs + Theme.space.xxs / 2

                Text {
                    textFormat: Text.PlainText
                    text: qsTr("Search results")
                    color: Theme.colors.textPrimary
                    font: Theme.type.title.font
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }

                Text {
                    textFormat: Text.PlainText
                    text: qsTr("“%1” · %n result(s)", "", SettingsCatalog.hitCount).arg(SettingsCatalog.query.trim())
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.figures
                }
            }

            Section {
                name: "video"
                titleReserve: page.titleReserve
                shown: page.shows(name, true)

                InlineAlert {
                    objectName: "videoRefusal"
                    width: parent ? parent.width : implicitWidth
                    visible: page.videoProblem !== "" && !SettingsCatalog.searching
                    tone: "warn"
                    title: page.videoProblem
                }

                SettingCard {
                    title: qsTr("Quality")
                    iconName: "monitor"
                    tone: "orange"
                    note: DeviceManager.mirroringCount > 0
                          ? qsTr("Changes take effect from the next connection.") : ""

                    SliderSetting {
                        path: "video.maxSize"
                        unit: "px"
                        step: 40
                        sliderFrom: 480
                        sliderTo: page.nativeSide > 0 ? page.nativeSide : 3200
                        marks: page.nativeSide > 0
                               ? [720, 1080, 1440, 1920, 2400, 3200].filter(mark => mark < page.nativeSide - 160)
                                     .concat([{ value: page.nativeSide, text: qsTr("Original %1").arg(page.nativeSide) }])
                               : [720, 1080, 1440, 1920, 2400, 3200]
                        info: page.sentSize(value ?? 0)
                        special: ({
                            value: 0,
                            text: qsTr("Original resolution"),
                            word: qsTr("Original"),
                            fallback: 1920,
                            atEnd: true,
                            note: page.nativeSide > 0 ? page.sentSize(0) : ""
                        })
                    }
                    FrameRateSetting {
                        objectName: "frameRate"
                        path: "video.maxFps"
                        fact: page.refreshText()
                    }
                    SegmentsSetting {
                        path: "video.priority"
                        labels: ({ balanced: qsTr("Balanced"), quality: qsTr("Picture quality"),
                                   latency: qsTr("Low latency") })
                    }
                    SliderSetting {
                        path: "video.bitrateKbps"
                        unit: "Mb/s"
                        factor: 1000
                        decimals: 1
                        logarithmic: true
                        sliderFrom: 1
                        sliderTo: 100
                        marks: [1, 2, 4, 8, 16, 32, 64, 100]
                    }
                }

                SettingCard {
                    title: qsTr("Encoding")
                    iconName: "chip"
                    tone: "azure"

                    SelectSetting {
                        path: "video.codec"
                        labels: ({ h264: qsTr("H.264 (AVC)"), h265: qsTr("H.265 (HEVC)"), av1: "AV1" })
                        fact: (page.phone.codecs ?? []).length > 0
                              ? qsTr("This phone supports %1").arg(page.phone.codecs.join(" · ")) : ""
                    }
                    VideoEncoderSetting {
                        objectName: "videoEncoder"
                        path: "video.encoder"
                    }
                }

                SettingCard {
                    objectName: "videoSourceCard"
                    title: qsTr("Picture area")
                    iconName: "crop"
                    tone: "teal"

                    VideoDisplaySetting {
                        objectName: "videoDisplay"
                        path: "video.displayId"
                        displays: page.phone.displays ?? []
                    }
                    SettingsRow {
                        id: cropRow

                        readonly property bool cropped: (cropWidth.value ?? 0) > 0 && (cropHeight.value ?? 0) > 0

                        objectName: "videoCropRow"
                        width: parent ? parent.width : implicitWidth
                        visible: (!SettingsCatalog.searching
                                  || ["video.cropX", "video.cropY", "video.cropWidth", "video.cropHeight"]
                                         .some(path => SettingsCatalog.hits[path] === true))
                                 && (SettingsCatalog.device === "" || (cropX.entry?.perDevice ?? false))
                        title: qsTr("Only part of the screen")
                        description: qsTr("Sends only the area you choose, such as the middle of a tablet screen.")
                        note: cropRow.cropped
                              ? qsTr("%1 × %2 from %3, %4").arg(cropWidth.value).arg(cropHeight.value)
                                                          .arg(cropX.value ?? 0).arg(cropY.value ?? 0)
                              : ""
                        overridden: cropX.ownValue || cropY.ownValue || cropWidth.ownValue || cropHeight.ownValue
                        below: ProblemLine {
                            objectName: "cropProblem"
                            text: page.cropProblem
                        }

                        Switch {
                            objectName: "videoCropSwitch"
                            checked: cropRow.cropped
                            Accessible.name: cropRow.title
                            onToggled: on => {
                                if (on) {
                                    cropDialog.open()
                                    return
                                }
                                for (const row of [cropX, cropY, cropWidth, cropHeight])
                                    row.commit(0)
                            }
                        }

                        Button {
                            objectName: "videoCropAdjust"
                            tiny: true
                            tone: "ghost"
                            text: qsTr("Select the area…")
                            onClicked: cropDialog.open()
                        }
                    }
                }

                Dialog {
                    id: cropDialog

                    function commitArea(area: rect) {
                        const screen = page.naturalScreen
                        const left = Math.round(area.x * screen.width)
                        const top = Math.round(area.y * screen.height)
                        const width = Math.min(Math.round(area.width * screen.width), screen.width - left)
                        const height = Math.min(Math.round(area.height * screen.height), screen.height - top)
                        const whole = left === 0 && top === 0 && width === screen.width && height === screen.height
                        cropX.commit(whole ? 0 : left)
                        cropY.commit(whole ? 0 : top)
                        cropWidth.commit(whole ? 0 : width)
                        cropHeight.commit(whole ? 0 : height)
                        cropFrame.area = Qt.binding(() => cropPicture.stored)
                    }

                    objectName: "videoCropDialog"
                    implicitWidth: Theme.size.cropDialog
                    iconName: "crop"
                    tone: "teal"
                    title: qsTr("Choose the part of the screen")
                    subtitle: cropPicture.visible
                              ? [SettingsCatalog.scopeDeviceName,
                                 qsTr("%1 × %2").arg(page.naturalScreen.width).arg(page.naturalScreen.height)]
                                    .filter(text => text !== "").join(" · ")
                              : qsTr("In pixels of the phone screen; 0 sends the whole screen")
                    acceptText: qsTr("Done")
                    rejectText: ""
                    alternativeText: cropRow.cropped ? qsTr("Restore the whole picture") : ""
                    alternativeIcon: "reset"
                    onAlternativeChosen: {
                        for (const row of [cropX, cropY, cropWidth, cropHeight])
                            row.commit(0)
                    }

                    Column {
                        width: parent.width
                        spacing: Theme.space.md

                        Item {
                            id: cropPicture

                            readonly property size screen: page.naturalScreen
                            readonly property real fit: screen.width > 0 && screen.height > 0 ? Math.min(width / screen.width, height / screen.height) : 0
                            readonly property rect picture: Qt.rect((width - screen.width * fit) / 2,
                                                                    (height - screen.height * fit) / 2,
                                                                    screen.width * fit, screen.height * fit)
                            readonly property rect stored: cropRow.cropped && screen.width > 0 && screen.height > 0
                                                           ? Qt.rect((cropX.value ?? 0) / screen.width,
                                                                     (cropY.value ?? 0) / screen.height,
                                                                     cropWidth.value / screen.width,
                                                                     cropHeight.value / screen.height)
                                                           : Qt.rect(0, 0, 1, 1)

                            objectName: "cropPicture"
                            visible: screen.width > 0 && screen.height > 0
                            width: parent.width
                            height: Theme.size.cropPicture

                            Rectangle {
                                anchors.fill: parent
                                radius: Theme.radius.thumb
                                color: Theme.colors.videoBackdrop
                            }

                            Rectangle {
                                x: cropPicture.picture.x
                                y: cropPicture.picture.y
                                width: cropPicture.picture.width
                                height: cropPicture.picture.height
                                color: Theme.colors.bgElevated
                                border.width: Theme.size.stroke
                                border.color: Theme.colors.strokeDefault
                            }

                            CropFrame {
                                id: cropFrame

                                objectName: "cropFrame"
                                anchors.fill: parent
                                picture: cropPicture.picture
                                area: cropPicture.stored
                                onReleased: cropDialog.commitArea(cropFrame.area)
                            }
                        }

                        Row {
                            spacing: Theme.space.sm

                            NumberSetting {
                                id: cropX

                                objectName: "videoCropX"
                                path: "video.cropX"
                                width: Theme.size.cropField
                                fieldWidth: Theme.size.cropField
                                headless: true
                                compact: true
                                divider: false
                                prefix: qsTr("Left")
                                unit: "px"
                                searched: false
                            }
                            NumberSetting {
                                id: cropY

                                objectName: "videoCropY"
                                path: "video.cropY"
                                width: Theme.size.cropField
                                fieldWidth: Theme.size.cropField
                                headless: true
                                compact: true
                                divider: false
                                prefix: qsTr("Top")
                                unit: "px"
                                searched: false
                            }
                            NumberSetting {
                                id: cropWidth

                                objectName: "videoCropWidth"
                                path: "video.cropWidth"
                                width: Theme.size.cropField
                                fieldWidth: Theme.size.cropField
                                headless: true
                                compact: true
                                divider: false
                                prefix: qsTr("Width")
                                unit: "px"
                                searched: false
                            }
                            NumberSetting {
                                id: cropHeight

                                objectName: "videoCropHeight"
                                path: "video.cropHeight"
                                width: Theme.size.cropField
                                fieldWidth: Theme.size.cropField
                                headless: true
                                compact: true
                                divider: false
                                prefix: qsTr("Height")
                                unit: "px"
                                searched: false
                            }
                        }

                        ProblemLine {
                            objectName: "cropDialogProblem"
                            width: parent.width
                            text: page.cropProblem
                        }
                    }
                }

                SettingCard {
                    title: qsTr("Independent displays")
                    iconName: "monitor"
                    tone: "azure"

                    SelectSetting {
                        id: independentSize

                        path: "independentDisplay.size"
                        labels: ({ same: qsTr("Same as the phone"), screen: qsTr("Match the computer screen"),
                                   "720p": "720p", "1080p": "1080p", "1440p": "1440p", custom: qsTr("Custom…"),
                                   window: qsTr("Follow the window") })
                        fact: independentSize.value === "screen"
                              ? qsTr("Apps on an independent display get the shape of your computer screen, so full screen fills it without stretching.")
                              : independentSize.value === "window"
                                ? qsTr("The display takes the size of its window each time you finish resizing, maximizing or restoring the window.")
                                : ""
                    }
                    NumberSetting {
                        objectName: "independentDisplayWidth"
                        path: "independentDisplay.width"
                        unit: "px"
                        shown: independentSize.value === "custom"
                    }
                    NumberSetting {
                        objectName: "independentDisplayHeight"
                        path: "independentDisplay.height"
                        unit: "px"
                        shown: independentSize.value === "custom"
                    }
                    SliderSetting {
                        path: "independentDisplay.density"
                        unit: "dpi"
                        step: 10
                        sliderFrom: 72
                        sliderTo: 640
                        marks: [120, 160, 240, 320, 480, 640]
                        special: ({
                            value: 0,
                            text: qsTr("Same as the phone"),
                            word: qsTr("Same"),
                            fallback: 420,
                            note: qsTr("Keeps the layout the size it is on the phone")
                        })
                    }
                }
            }

            Section {
                name: "window"
                titleReserve: page.titleReserve
                shown: page.shows(name, true)

                SettingCard {
                    objectName: "mirrorWindowCard"
                    title: qsTr("Window")
                    iconName: "monplay"
                    tone: "orange"

                    SegmentsSetting {
                        path: "display.titleBar"
                        labels: ({ fixed: qsTr("Fixed above the picture"), auto: qsTr("Shown with the toolbar") })
                    }
                    SegmentsSetting {
                        path: "display.toolbar"
                        presets: ["pinned", "dwell", "shortcut"]
                        labels: ({ pinned: qsTr("Fixed"), dwell: qsTr("When the pointer rests at the top"),
                                   shortcut: qsTr("Shortcut only") })
                    }
                    SegmentsSetting {
                        path: "display.statusCapsule"
                        labels: ({ auto: qsTr("Automatic"), always: qsTr("Always shown"), hidden: qsTr("Hidden") })
                    }
                    SettingsRow {
                        id: widgetsRow

                        objectName: "capsuleWidgetsRow"
                        readonly property var mirrors: DeviceManager.mirrors
                        width: parent ? parent.width : implicitWidth
                        visible: !SettingsCatalog.searching && SettingsCatalog.device === ""
                        title: qsTr("Widgets on the capsule")
                        note: widgetsRow.mirrors.length === 0
                              ? qsTr("Open a mirror window, then choose More at the end of its toolbar.") : ""

                        Button {
                            objectName: "capsuleWidgetsEdit"
                            tiny: true
                            tone: "ghost"
                            iconName: "ext"
                            text: qsTr("Edit in the mirror window…")
                            enabled: widgetsRow.mirrors.length > 0
                            onClicked: MirrorRequests.openWidgetLibrary(widgetsRow.mirrors[0].serial)
                        }
                    }
                    SelectSetting {
                        objectName: "closeWhileEditing"
                        path: "display.closeWhileEditing"
                        labels: ({ ask: qsTr("Ask each time"), exitEditing: qsTr("Leave editing"),
                                   closeWindow: qsTr("Close the mirror window") })
                    }
                }

                SettingCard {
                    objectName: "onPictureCard"
                    title: qsTr("On the picture")
                    iconName: "eye"
                    tone: "teal"

                    SwitchSetting {
                        id: hints

                        path: "keymap.hints"
                        keys: hintsCommand.shortcut === "" ? [] : Commands.shortcutCaps(hintsCommand.command)
                    }
                    SliderSetting {
                        path: "keymap.hintOpacity"
                        unit: "%"
                        step: 5
                        nested: true
                        numberWidth: Theme.size.rangeNumberSmall
                        enabled: hints.value === true
                    }
                    SwitchSetting {
                        objectName: "phoneStatusSwitch"
                        path: "display.phoneStatus"
                    }
                    SwitchSetting {
                        objectName: "cameraGlowSwitch"
                        path: "display.cameraGlow"
                    }
                    SwitchSetting {
                        id: intro

                        path: "keymap.hintIntro"
                        enabled: hints.value === true
                    }
                    SliderSetting {
                        path: "keymap.hintIntroMs"
                        unit: qsTr("s")
                        factor: 1000
                        step: 0.5
                        decimals: 1
                        nested: true
                        numberWidth: Theme.size.rangeNumberSmall
                        enabled: hints.value === true && intro.value === true
                    }
                }

                SettingCard {
                    objectName: "pictureLookCard"
                    title: qsTr("Picture")
                    iconName: "gauge"
                    tone: "azure"

                    SwitchSetting {
                        path: "display.lowLatency"
                    }
                    SliderSetting {
                        path: "display.sharpness"
                        unit: "%"
                        step: 5
                        numberWidth: Theme.size.rangeNumberSmall
                    }
                }
            }

            Section {
                name: "audio"
                titleReserve: page.titleReserve
                shown: page.shows(name, true)

                SettingCard {
                    title: qsTr("Sound")
                    iconName: "vol"
                    tone: "violet"
                    note: DeviceManager.mirroringCount > 0
                          ? qsTr("Changes take effect from the next connection.") : ""

                    SoundPlaceSetting {
                        id: sound

                        objectName: "soundPlace"
                        places: page.phone.soundPlaces ?? []
                        phoneName: SettingsCatalog.device !== "" ? SettingsCatalog.scopeDeviceName : ""
                    }
                    SliderSetting {
                        objectName: "audioDelay"
                        path: "audio.delayMs"
                        unit: "ms"
                        step: 10
                        marks: [0, 100, 200, 300, 400, 500]
                        enabled: sound.value === true
                    }
                    SelectSetting {
                        id: soundSource

                        path: "audio.source"
                        labels: ({ system: qsTr("The phone's sound"), microphone: qsTr("Microphone") })
                        enabled: sound.value === true
                    }
                    SliderSetting {
                        path: "audio.bitrateKbps"
                        unit: "kb/s"
                        logarithmic: true
                        marks: [32, 64, 128, 256, 512]
                        enabled: sound.value === true
                    }
                }

                SpeechSettings {
                    objectName: "speechSettings"
                }
            }

            Section {
                name: "input"
                titleReserve: page.titleReserve
                shown: page.shows(name, true)

                SettingCard {
                    objectName: "pictureCard"
                    title: qsTr("Defaults")
                    iconName: "phone"
                    tone: "azure"

                    TouchMethodSetting {
                        id: touchMethod

                        property string pending
                        readonly property string baseDescription: touchMethod.entry?.description ?? ""
                        readonly property string methodInfo: {
                            if (touchMethod.method !== null)
                                return ""
                            if (touchMethod.current === "uhid")
                                return qsTr("Up to 16 fingers. On an independent display touches still go the normal way.")
                            if (touchMethod.current === "aoa")
                                return qsTr("A touch screen, mouse and keyboard on the USB cable that work even without "
                                            + "USB debugging. On Windows USB debugging cannot be used while AOA is, so "
                                            + "the picture comes over wireless debugging when the phone has it, "
                                            + "otherwise there is no picture. Needs the WinUSB driver.")
                            if (touchMethod.current === "none")
                                return qsTr("Only shows the picture; taps, swipes and key mapping do not reach the phone.")
                            return ""
                        }
                        readonly property string stateText: {
                            if (touchMethod.methodMissing)
                                return qsTr("The extension that adds this touch method is off, so touches go the "
                                            + "normal way.")
                            if (touchMethod.method !== null)
                                return touchMethod.method.description !== ""
                                       ? qsTr("%1 From %2; when it fails, touches go the normal way.")
                                         .arg(touchMethod.method.description).arg(touchMethod.method.extension)
                                       : qsTr("From %1; when it fails, touches go the normal way.")
                                         .arg(touchMethod.method.extension)
                            return ""
                        }

                        objectName: "touchMethod"
                        path: "touch.method"
                        labels: ({ inject: qsTr("Normal"), uhid: qsTr("UHID"), aoa: qsTr("AOA"),
                                   none: qsTr("No touch") })
                        description: [touchMethod.baseDescription, touchMethod.methodInfo]
                                     .filter(text => text !== "").join("\n\n")
                        confirmFirst: ["aoa"]
                        fact: [touchMethod.stateText, touchMethod.writeProblem]
                              .filter(text => text !== "").join("\n")
                        onConfirmationWanted: option => touchMethod.pending = String(option)
                        onCurrentChanged: touchMethod.pending = ""
                    }

                    SettingRow {
                        id: touchDevice

                        readonly property string chosen: String(touchDevice.value ?? "")
                        readonly property var choices: {
                            const ids = [""].concat(HardwareAccess.devices.map(entry => entry.id))
                            return ids.indexOf(touchDevice.chosen) >= 0 ? ids : ids.concat([touchDevice.chosen])
                        }

                        function titleOf(id: string): string {
                            return id === "" ? qsTr("None") : HardwareAccess.deviceTitle(id)
                        }

                        objectName: "touchDevice"
                        path: "touch.device"
                        nested: true
                        visible: touchDevice.matched && touchMethod.method !== null
                                 && touchMethod.method.wantsDevice === true
                        globalText: touchDevice.titleOf(String(touchDevice.globalValue ?? ""))

                        Select {
                            id: deviceSelect

                            objectName: "touchDeviceSelect"
                            model: touchDevice.choices.map(id => touchDevice.titleOf(id))
                            currentIndex: touchDevice.choices.indexOf(touchDevice.chosen)
                            Accessible.name: touchDevice.title
                            onActivated: index => touchDevice.commit(touchDevice.choices[index])
                        }
                    }

                    Item {
                        objectName: "aoaConfirm"
                        readonly property bool wantsConfirm: touchMethod.pending !== "" && touchMethod.matched && touchMethod.shown
                        visible: wantsConfirm
                        width: parent.width
                        height: wantsConfirm ? aoaColumn.implicitHeight + Theme.space.md : 0

                        Column {
                            id: aoaColumn

                            x: touchMethod.inset
                            width: parent.width - 2 * touchMethod.inset
                            spacing: Theme.space.sm

                            InlineAlert {
                                width: parent.width
                                tone: "warn"
                                title: qsTr("Without wireless debugging, AOA has no picture")
                                detail: qsTr("You then watch the phone itself while the keys work. These do not work "
                                             + "without a picture: %1")
                                        .arg(DeviceManager.noPictureLimits().join(qsTr(", ")))
                                actionText: qsTr("Use AOA")
                                onActionTriggered: {
                                    const option = touchMethod.pending
                                    touchMethod.pending = ""
                                    touchMethod.apply(option)
                                }
                            }

                        Button {
                            objectName: "aoaCancel"
                            tone: "ghost"
                            tiny: true
                                text: qsTr("Keep the current touch method")
                                onClicked: touchMethod.pending = ""
                            }
                        }
                    }

                    Item {
                        objectName: "aoaGuide"
                        readonly property bool wantsGuide: (touchMethod.current === "aoa" || touchMethod.pending !== "")
                                                        && touchMethod.matched && touchMethod.shown
                        visible: wantsGuide
                        width: parent.width
                        height: wantsGuide ? guideButton.implicitHeight + Theme.space.md : 0

                        Button {
                            id: guideButton

                            x: touchMethod.inset - Theme.space.sm
                            tone: "ghost"
                            tiny: true
                            iconName: "help"
                            text: qsTr("How to install the WinUSB driver")
                            onClicked: Commands.trigger("app.help", "aoa-driver")
                        }
                    }

                    PictureSourceSetting {
                        id: pictureSource

                        objectName: "pictureSource"
                        path: "picture.source"
                        labels: ({ phone: qsTr("Phone mirroring"), capture: qsTr("Capture card"), none: qsTr("No picture") })
                    }

                    Item {
                        objectName: "pictureCaptureLink"
                        readonly property bool wantsOpen: pictureSource.captureOpenable && pictureSource.matched && pictureSource.shown
                        visible: wantsOpen
                        width: parent.width
                        height: wantsOpen ? captureSettingsButton.implicitHeight + Theme.space.md : 0

                        Button {
                            id: captureSettingsButton

                            objectName: "pictureCaptureSettings"
                            x: pictureSource.inset - Theme.space.sm
                            tone: "ghost"
                            tiny: true
                            iconName: "monplay"
                            text: qsTr("Capture card settings…")
                            onClicked: Commands.trigger("device.settings", pictureSource.captureSerial)
                        }
                    }

                    SliderSetting {
                        objectName: "touchRate"
                        path: "touch.rateHz"
                        unit: "Hz"
                        step: 10
                        sliderFrom: 60
                        marks: [120, 240, 360, 480, 1000]
                        info: page.touchRateText(value ?? 0)
                        special: ({
                            value: 0,
                            text: qsTr("Twice the screen's refresh rate"),
                            fallback: 240,
                            note: page.touchRateText(0)
                        })
                    }
                }

                SettingCard {
                    objectName: "phoneCursorCard"
                    title: qsTr("Controls")
                    iconName: "mouse"
                    tone: "lime"

                    SwitchSetting {
                        objectName: "phoneCursorSwitch"
                        path: "companion.cursor"
                    }
                    SwitchSetting {
                        objectName: "phoneImeSwitch"
                        path: "companion.ime"
                    }
                    SwitchSetting {
                        objectName: "phoneHintsSwitch"
                        path: "companion.hints"
                    }
                    SliderSetting {
                        objectName: "phoneHintOpacity"
                        path: "companion.hintOpacity"
                        unit: "%"
                        step: 5
                        nested: true
                    }
                    SwitchSetting {
                        objectName: "phoneAutoConnectSwitch"
                        path: "companion.autoConnect"
                    }
                }

                SettingCard {
                    title: qsTr("Profiles")
                    iconName: "layers"
                    tone: "amber"

                    SwitchSetting {
                        path: "keymap.autoProfile"
                    }
                }
            }

            Section {
                name: "shortcuts"
                titleReserve: page.titleReserve
                shown: page.shows(name, true)

                Item {
                    objectName: "shortcutTools"
                    visible: !SettingsCatalog.searching
                    width: parent.width
                    height: Theme.size.buttonSmall

                    SearchField {
                        id: commandSearch

                        objectName: "shortcutSearch"
                        anchors.verticalCenter: parent.verticalCenter
                        width: Theme.size.searchMin
                        dense: true
                        placeholderText: qsTr("Search commands")
                        onTextChanged: page.shortcutQuery = text
                    }

                    FilterChip {
                        objectName: "assignedOnlyChip"
                        anchors.left: commandSearch.right
                        anchors.leftMargin: Theme.space.sm
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Assigned only")
                        selected: page.shortcutAssignedOnly
                        onClicked: page.shortcutAssignedOnly = !page.shortcutAssignedOnly
                    }

                    Button {
                        objectName: "restoreAllShortcuts"
                        anchors.right: parent.right
                        tone: "ghost"
                        small: true
                        iconName: "reset"
                        text: qsTr("Restore all defaults")
                        enabled: Commands.customized
                        onClicked: Commands.resetAllShortcuts()
                    }
                }

                ShortcutCard {
                    objectName: "shortcutAnyWindow"
                    title: qsTr("Any window")
                    iconName: "globe"
                    tone: "azure"
                    device: false
                    query: page.shortcutQuery
                    assignedOnly: page.shortcutAssignedOnly
                }

                ShortcutCard {
                    objectName: "shortcutMirror"
                    title: qsTr("Mirror window")
                    iconName: "monplay"
                    tone: "orange"
                    device: true
                    query: page.shortcutQuery
                    assignedOnly: page.shortcutAssignedOnly
                }
            }

            Section {
                name: "phone"
                titleReserve: page.titleReserve
                shown: page.shows(name, true)

                SettingCard {
                    objectName: "connectionsCard"
                    title: qsTr("Connection")
                    iconName: "link"
                    tone: "azure"

                    SwitchSetting {
                        objectName: "autoMirrorOnUsbSwitch"
                        path: "connections.autoMirrorOnUsb"
                    }
                }

                SettingCard {
                    objectName: "phoneScreenCard"
                    title: qsTr("Screen")
                    iconName: "moon"
                    tone: "violet"

                    SwitchSetting {
                        objectName: "screenOffWhileMirroringSwitch"
                        path: "display.screenOffWhileMirroring"
                    }
                    SwitchSetting {
                        objectName: "wakeOnConnectSwitch"
                        path: "display.wakeOnConnect"
                    }
                    SwitchSetting {
                        objectName: "stayAwakeSwitch"
                        path: "display.stayAwake"
                    }
                    SwitchSetting {
                        objectName: "showTouchesSwitch"
                        path: "display.showTouches"
                    }
                }

                SettingCard {
                    objectName: "hiddenDevicesCard"
                    title: qsTr("Hidden devices")
                    iconName: "eye-off"
                    tone: "slate"
                    visible: !SettingsCatalog.searching && SettingsCatalog.device === ""
                             && DeviceManager.hiddenCaptureCards.length > 0

                    Repeater {
                        model: DeviceManager.hiddenCaptureCards

                        delegate: SettingsRow {
                            id: hiddenRow

                            required property int index
                            required property var modelData

                            objectName: "hiddenDevice"
                            width: hiddenRow.parent ? hiddenRow.parent.width : implicitWidth
                            divider: hiddenRow.index > 0
                            title: hiddenRow.modelData.name
                            note: qsTr("Not shown on the Devices page")

                            Button {
                                tiny: true
                                tone: "ghost"
                                iconName: "eye"
                                text: qsTr("Show")
                                onClicked: DeviceManager.unhideCaptureDevice(hiddenRow.modelData.serial)
                            }
                        }
                    }
                }
            }

            Section {
                name: "recording"
                titleReserve: page.titleReserve
                shown: page.shows(name, true)

                SettingCard {
                    title: qsTr("Recording")
                    iconName: "record"
                    tone: "rose"

                    FolderSetting {
                        objectName: "recordingLocation"
                        path: "capture.folder"
                    }
                    SelectSetting {
                        objectName: "recordingContainer"
                        path: "capture.container"
                        labels: ({ mp4: qsTr("MP4"), mkv: qsTr("MKV") })
                    }
                    SwitchSetting {
                        objectName: "recordingSoundOnly"
                        path: "capture.soundOnly"
                    }
                    SelectSetting {
                        id: recordingLimit

                        objectName: "recordingLimit"
                        path: "capture.limit"
                        labels: ({ off: qsTr("Off"), "5": qsTr("5 minutes"), "10": qsTr("10 minutes"),
                                   "30": qsTr("30 minutes"), "60": qsTr("1 hour"), custom: qsTr("Custom…") })
                    }
                    NumberSetting {
                        objectName: "recordingLimitMinutes"
                        path: "capture.limitMinutes"
                        unit: qsTr("min")
                        shown: recordingLimit.value === "custom"
                    }
                }

                SettingCard {
                    title: qsTr("Screenshots")
                    iconName: "camera"
                    tone: "amber"

                    FolderSetting {
                        objectName: "screenshotLocation"
                        path: "screenshots.folder"
                        folderSource: ScreenshotFiles
                    }
                    SwitchSetting {
                        objectName: "screenshotCopy"
                        path: "screenshots.copyToClipboard"
                    }
                }

                SettingCard {
                    objectName: "taskHistoryCard"
                    title: qsTr("Task run records")
                    iconName: "bot"
                    tone: "teal"

                    TaskKeepSetting {
                        objectName: "taskKeepRow"
                    }
                    SettingsRow {
                        objectName: "clearTaskRecords"
                        width: parent ? parent.width : implicitWidth
                        visible: !SettingsCatalog.searching && SettingsCatalog.device === ""
                        title: qsTr("Clear all records")

                        Button {
                            objectName: "clearTaskRecordsButton"
                            tiny: true
                            tone: "ghost"
                            danger: true
                            iconName: "trash"
                            text: qsTr("Clear")
                            onClicked: {
                                if (TaskRecords.clearAll())
                                    return
                                recordsNotice.show(qsTr("Could not clear the task run records"), "bad")
                            }
                        }
                    }
                }
            }

            Section {
                name: "ai"
                info: qsTr("The assistant in the key editor answers questions and changes the keys, the logic and the "
                         + "blueprint of the profile you edit. Only when you send a message, it sends what you wrote, "
                         + "the profile with its logic and, when it needs one, a picture of the phone's screen, to "
                         + "the model service you choose here. Its changes wait in a draft until you apply them.")
                titleReserve: page.titleReserve
                shown: page.shows(name, true)

                AiSettings {
                    objectName: "aiSettings"
                }
            }

            Section {
                name: "mcp"
                info: qsTr("AI clients on this computer can use GameScrcpy through MCP: look up the script API, try "
                         + "logic on recordings, see a phone's picture, read the log, change profiles and run "
                         + "scripts. They connect through a named pipe that only your Windows account can open; no "
                         + "network port is opened.")
                titleReserve: page.titleReserve
                shown: page.shows(name, true)

                McpSettings {
                    objectName: "mcpSettings"
                }
            }

            Section {
                name: "appearance"
                titleReserve: page.titleReserve
                shown: page.shows(name, true)

                SettingCard {
                    title: qsTr("Theme")
                    iconName: "palette"
                    tone: "rose"

                    ThemeSetting {
                        path: "appearance.theme"
                        order: ["system", "dark", "light"]
                        labels: ({
                            dark: qsTr("Dark"),
                            light: qsTr("Light"),
                            system: Application.styleHints.colorScheme === Qt.ColorScheme.Light
                                    ? qsTr("Follow Windows (light)") : qsTr("Follow Windows (dark)")
                        })
                    }
                    AccentSetting {
                        path: "appearance.accent"
                        divider: false
                        labels: ({
                            ember: qsTr("Ember"),
                            teal: qsTr("Teal"),
                            azure: qsTr("Azure"),
                            lime: qsTr("Lime"),
                            rose: qsTr("Rose"),
                            amber: qsTr("Amber")
                        })
                    }
                    SettingsRow {
                        width: parent ? parent.width : implicitWidth
                        visible: !SettingsCatalog.searching && SettingsCatalog.device === "" && paletteSelect.themes.length > 0
                        divider: true
                        title: qsTr("Color theme")
                        description: qsTr("Colors from installed extensions")

                        Select {
                            id: paletteSelect

                            readonly property var themes: ExtensionHost.themes

                            width: Theme.size.fieldWidth
                            model: [qsTr("Default")].concat(paletteSelect.themes.map(theme => theme.name))
                            currentIndex: paletteSelect.themes.findIndex(theme => theme.key === AppSettings.palette) + 1
                            Accessible.name: qsTr("Color theme")
                            onActivated: index => {
                                AppSettings.palette = index === 0 ? "" : paletteSelect.themes[index - 1].key
                            }
                        }
                    }
                }

                SettingCard {
                    objectName: "styleCard"
                    title: qsTr("Style")
                    iconName: "image"
                    tone: "azure"

                    ThemeSetting {
                        objectName: "styleSetting"
                        path: "appearance.style"
                        styles: true
                        labels: ({ blue: qsTr("Blue"), neutral: qsTr("Neutral") })
                    }
                    SegmentsSetting {
                        path: "appearance.reducedTransparency"
                        divider: false
                        labels: page.toggleLabels(AppSettings.systemReducedTransparency)
                    }
                    SegmentsSetting {
                        path: "appearance.reducedMotion"
                        labels: page.toggleLabels(AppSettings.systemReducedMotion)
                    }
                }

                SettingCard {
                    title: qsTr("Language")
                    iconName: "lang"
                    tone: "teal"

                    LanguageSetting {
                        labels: ({ system: qsTr("Follow Windows"), zh_CN: "简体中文", en: "English" })
                    }
                }
            }

            Section {
                name: "startup"
                titleReserve: page.titleReserve
                shown: page.shows(name, true)

                SettingCard {
                    objectName: "startupCard"
                    title: qsTr("Startup")
                    iconName: "power"
                    tone: "lime"

                    SwitchSetting {
                        objectName: "autoConnectLastSwitch"
                        path: "connections.autoConnectLast"
                    }
                    SettingRow {
                        id: autostartRow

                        readonly property var autostart: AppSettings.autostartState
                        readonly property bool turnedOff: autostart.windows === "disabled"
                        readonly property bool starting: autostart.entry === "thisProgram" && !turnedOff

                        objectName: "startAtLogonRow"
                        path: "startup.startAtLogon"
                        fact: autostartRow.turnedOff ? qsTr("Turned off in the startup apps of Windows")
                              : autostart.entry === "anotherProgram" ? qsTr("Another copy starts at sign-in: %1").arg(autostart.program ?? "")
                              : autostart.entry === "unreadable" ? qsTr("The startup entry of Windows could not be read") : ""

                        Row {
                            spacing: Theme.space.sm

                            Button {
                                objectName: "openStartupApps"
                                anchors.verticalCenter: parent.verticalCenter
                                visible: autostartRow.turnedOff
                                tiny: true
                                tone: "ghost"
                                iconName: "external-link"
                                text: qsTr("Open startup apps")
                                onClicked: AppSettings.openStartupSettings()
                            }

                            Switch {
                                id: autostartSwitch

                                objectName: "startAtLogonSwitch"
                                anchors.verticalCenter: parent.verticalCenter
                                checked: autostartRow.starting
                                enabled: !autostartRow.turnedOff
                                Accessible.name: autostartRow.title
                                onToggled: on => {
                                    const done = AppSettings.setStartAtLogon(on)
                                    autostartSwitch.checked = Qt.binding(() => autostartRow.starting)
                                    if (!done)
                                        recordsNotice.show(qsTr("The startup entry of Windows could not be changed"), "bad")
                                }
                            }
                        }
                    }
                }

                SettingCard {
                    objectName: "closingCard"
                    title: qsTr("When the main window closes")
                    iconName: "tray"
                    tone: "slate"

                    SegmentsSetting {
                        objectName: "closeMainWindow"
                        path: "tray.closeMainWindow"
                        labels: ({ ask: qsTr("Ask each time"), keepRunning: qsTr("Minimize to the tray"),
                                   quit: qsTr("Quit") })
                    }
                }

                SettingCard {
                    objectName: "noticesCard"
                    title: qsTr("Notifications")
                    iconName: "bell"
                    tone: "amber"

                    SwitchSetting {
                        path: "notifications.mcp"
                    }
                    SwitchSetting {
                        path: "notifications.clip"
                    }
                    SwitchSetting {
                        path: "notifications.logic"
                    }
                    SwitchSetting {
                        path: "notifications.update"
                    }
                }

                SettingCard {
                    objectName: "updatesCard"
                    title: qsTr("Updates")
                    iconName: "refresh"
                    tone: "azure"

                    SwitchSetting {
                        objectName: "appUpdatesSwitch"
                        path: "updates.app"
                    }
                    SwitchSetting {
                        objectName: "extensionUpdatesSwitch"
                        path: "updates.extensions"
                    }
                }

                SettingCard {
                    objectName: "trashCard"
                    title: qsTr("Recently deleted")
                    iconName: "trash"
                    tone: "slate"

                    NumberSetting {
                        path: "trash.keepDays"
                        unit: qsTr("days")
                    }
                }
            }

            Section {
                name: "extensions"
                titleReserve: page.titleReserve
                shown: page.shows(name, true)

                Repeater {
                    model: SettingsCatalog.extensionGroups

                    SettingCard {
                        id: extensionCard

                        required property var modelData
                        readonly property var extension: ExtensionHost.entries.find(entry => entry.id === modelData.id) ?? ({})
                        readonly property string lead: ExtensionLook.lead(extensionCard.extension)

                        title: modelData.name
                        iconName: ExtensionLook.icon(lead)
                        tone: ExtensionLook.tone(lead)
                        actions: Button {
                            tiny: true
                            tone: "ghost"
                            iconName: "ext"
                            text: qsTr("Open on the Extensions page")
                            onClicked: page.extensionWanted(extensionCard.modelData.id)
                        }

                        Repeater {
                            model: extensionCard.modelData.settings

                            delegate: DelegateChooser {
                                role: "control"

                                DelegateChoice {
                                    roleValue: "switch"

                                    SwitchSetting {
                                        required property var modelData

                                        path: modelData.path
                                    }
                                }
                                DelegateChoice {
                                    roleValue: "select"

                                    SelectSetting {
                                        id: choiceRow

                                        required property var modelData

                                        path: modelData.path
                                        labels: choiceRow.entry?.choiceLabels ?? ({})
                                    }
                                }
                                DelegateChoice {
                                    roleValue: "slider"

                                    SliderSetting {
                                        id: sliderRow

                                        required property var modelData

                                        path: modelData.path
                                        step: sliderRow.entry?.step ?? 1
                                        decimals: sliderRow.entry?.decimals ?? 0
                                    }
                                }
                                DelegateChoice {
                                    roleValue: "number"

                                    NumberSetting {
                                        id: numberRow

                                        required property var modelData

                                        path: modelData.path
                                        decimals: numberRow.entry?.decimals ?? 0
                                    }
                                }
                                DelegateChoice {
                                    roleValue: "text"

                                    TextSetting {
                                        required property var modelData

                                        path: modelData.path
                                    }
                                }
                            }
                        }
                    }
                }

                Repeater {
                    model: page.settingsPanels.length

                    SettingCard {
                        id: panelCard

                        required property int index
                        readonly property var panelEntry: page.settingsPanels[panelCard.index] ?? null

                        objectName: "extensionSettingsPanel"
                        custom: true
                        built: panelCard.panelEntry !== null
                        title: panelCard.panelEntry !== null ? panelCard.panelEntry.title : ""
                        note: panelCard.panelEntry !== null ? panelCard.panelEntry.extensionName : ""
                        iconName: panelCard.panelEntry !== null
                                  && (panelCard.panelEntry.icon !== "" || panelCard.panelEntry.iconPath !== "")
                                  ? panelCard.panelEntry.icon : "puzzle"
                        iconPath: panelCard.panelEntry !== null ? panelCard.panelEntry.iconPath : ""
                        tone: "azure"

                        UiPanelBlock {
                            objectName: "extensionSettingsPanelView"
                            width: parent ? parent.width : 0
                            height: implicitHeight
                            entry: panelCard.panelEntry
                            shown: page.visible && page.current === "extensions" && !SettingsCatalog.searching
                        }
                    }
                }

                SettingCard {
                    objectName: "ownDevices"
                    title: qsTr("Devices your own logic may use")
                    iconName: "usb"
                    tone: "amber"
                    visible: !SettingsCatalog.searching && SettingsCatalog.device === "" && page.ownGrants.length > 0

                    AllowedDevices {
                        owner: "mine"
                    }
                }

                SettingCard {
                    objectName: "ownFolders"
                    title: qsTr("Folders your own logic may use")
                    iconName: "folder-open"
                    tone: "amber"
                    visible: !SettingsCatalog.searching && SettingsCatalog.device === "" && page.ownFolders.length > 0

                    AllowedFolders {
                        owner: "mine"
                    }
                }

                SettingCard {
                    objectName: "linksCard"
                    title: qsTr("Extension links")
                    iconName: "link"
                    tone: "azure"
                    visible: ExtensionLinks.portable && !SettingsCatalog.searching && SettingsCatalog.device === ""

                    SettingsRow {
                        objectName: "linksRow"
                        width: parent ? parent.width : implicitWidth
                        title: qsTr("Open gamescrcpy:// links with this copy")
                        note: ExtensionLinks.registration === "this"
                              ? qsTr("Links on web pages that install or show extensions open in this copy.")
                              : ExtensionLinks.registration === "other"
                                ? qsTr("Another copy of GameScrcpy opens these links now.")
                                : qsTr("Web pages can offer extensions through gamescrcpy:// links. This portable copy "
                                       + "opens them once you register it.")

                        Button {
                            objectName: "registerLinks"
                            tiny: true
                            iconName: "link"
                            text: ExtensionLinks.registration === "this" ? qsTr("Remove gamescrcpy:// links")
                                                                         : qsTr("Register gamescrcpy:// links")
                            onClicked: {
                                if (ExtensionLinks.registration === "this")
                                    ExtensionLinks.unregisterLinks()
                                else
                                    ExtensionLinks.registerLinks()
                            }
                        }
                    }
                }
            }

            Section {
                name: "about"
                titleReserve: page.titleReserve
                holdsSettings: false
                shown: page.shows(name, false)

                AboutPage {
                    onDiagnosticsRequested: page.diagnosticsRequested()
                }
            }

            Column {
                objectName: "noSettingMatches"
                width: parent.width
                visible: SettingsCatalog.searching && SettingsCatalog.hitCount === 0
                spacing: Theme.space.sm

                Text {
                    width: parent.width
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    text: SettingsCatalog.device === ""
                          ? qsTr("No setting matches “%1”.").arg(SettingsCatalog.query.trim())
                          : qsTr("No per-device setting matches “%1”.").arg(SettingsCatalog.query.trim())
                    color: Theme.colors.textSecondary
                    font: Theme.type.text13.font
                }

                Row {
                    spacing: Theme.space.sm

                    Button {
                        visible: SettingsCatalog.device === ""
                        small: true
                        tone: "ghost"
                        iconName: "search"
                        text: qsTr("Find it in the global search")
                        onClicked: page.globalSearchWanted(SettingsCatalog.query.trim())
                    }

                    Button {
                        visible: SettingsCatalog.device !== ""
                        small: true
                        text: qsTr("Search the global defaults")
                        onClicked: SettingsCatalog.enterGlobal()
                    }
                }
            }
        }
    }

    component Section: Column {
        id: section

        required property string name
        readonly property string title: (SettingsCatalog.groups.find(group => group.name === section.name) ?? {}).title ?? ""
        property string info
        property real titleReserve: 0
        property bool holdsSettings: true
        property bool shown: true
        default property alias cards: cardList.data
        property alias tools: toolRow.data
        readonly property string owned: page.ownedPages[name] ?? ""
        readonly property var ownPaths: SettingsCatalog.pageOverrides[owned] ?? []
        readonly property var brokenPaths: {
            const rows = SettingsCatalog.invalidOverrides[SettingsCatalog.device] ?? []
            return rows.filter(row => owned !== "" && (SettingsCatalog.entries[row.path] ?? {}).page === owned)
        }

        function forgetAll() {
            const device = SettingsCatalog.device
            for (const path of ownPaths) {
                if (path.startsWith("ext:"))
                    ExtensionHost.resetDeviceValue(device, path)
                else
                    AppSettings.resetDeviceValue(device, path)
            }
        }

        width: parent ? parent.width : implicitWidth
        visible: shown
        spacing: Theme.space.md

        Text {
            visible: SettingsCatalog.searching
            textFormat: Text.PlainText
            text: section.title
            color: Theme.colors.textTertiary
            font: Theme.type.micro.font
        }

        Item {
            visible: !SettingsCatalog.searching
            width: parent.width
            height: heading.implicitHeight + Theme.space.xs

            Column {
                id: heading

                width: parent.width - section.titleReserve - (toolRow.width > 0 ? toolRow.width + Theme.space.lg : 0)
                spacing: Theme.space.xxs + Theme.space.xxs / 2

                Row {
                    width: parent.width
                    spacing: Theme.space.sm

                    Text {
                        width: Math.min(implicitWidth, parent.width - (section.info !== "" ? pageInfo.width + parent.spacing : 0))
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                        text: section.title
                        color: Theme.colors.textPrimary
                        font: Theme.type.title.font
                        Accessible.role: Accessible.Heading
                        Accessible.name: section.title
                    }

                    InfoButton {
                        id: pageInfo

                        anchors.verticalCenter: parent.verticalCenter
                        visible: section.info !== ""
                        title: section.title
                        info: section.info
                    }
                }

                Row {
                    visible: section.ownPaths.length > 0
                    spacing: Theme.space.sm

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("%n setting(s) of its own", "", section.ownPaths.length)
                        color: Theme.colors.textTertiary
                        font: Theme.type.cap.font
                    }

                    Button {
                        anchors.verticalCenter: parent.verticalCenter
                        tone: "ghost"
                        tiny: true
                        iconName: "reset"
                        text: qsTr("Restore all to the global defaults")
                        onClicked: section.forgetAll()
                    }
                }

                Column {
                    id: invalidOverrides

                    objectName: "invalidOverrides"

                    readonly property var rows: section.brokenPaths

                    visible: rows.length > 0
                    width: parent.width
                    spacing: Theme.space.xxs

                    Repeater {
                        model: invalidOverrides.rows

                        delegate: Row {
                            id: brokenRow

                            required property var modelData

                            objectName: "invalidOverride"
                            width: parent ? parent.width : implicitWidth
                            spacing: Theme.space.sm

                            Text {
                                objectName: "invalidOverrideText"
                                anchors.verticalCenter: parent.verticalCenter
                                width: Math.max(0, brokenRow.width - forgetOne.width - brokenRow.spacing)
                                textFormat: Text.PlainText
                                wrapMode: Text.Wrap
                                text: qsTr("%1 no longer applies here: %2")
                                          .arg((SettingsCatalog.entries[brokenRow.modelData.path] ?? {}).title
                                               ?? brokenRow.modelData.path)
                                          .arg(brokenRow.modelData.reason ?? "")
                                color: Theme.colors.warningText
                                font: Theme.type.cap.font
                            }

                            Button {
                                id: forgetOne

                                objectName: "invalidOverrideForget"
                                anchors.verticalCenter: parent.verticalCenter
                                tone: "ghost"
                                tiny: true
                                iconName: "trash"
                                text: qsTr("Remove this value")
                                onClicked: AppSettings.resetDeviceValue(SettingsCatalog.device,
                                                                        brokenRow.modelData.path ?? "")
                            }
                        }
                    }
                }
            }

            Row {
                id: toolRow

                anchors.right: parent.right
                anchors.rightMargin: section.titleReserve
                y: (Theme.type.title.lineHeight - height) / 2
                spacing: Theme.space.sm
            }
        }

        Text {
            width: parent.width
            visible: section.holdsSettings && SettingsCatalog.device !== ""
                     && SettingsCatalog.perDevicePages.indexOf(section.name) < 0
            textFormat: Text.PlainText
            text: qsTr("Everything on this page applies to all devices.")
            color: Theme.colors.textSecondary
            font: Theme.type.text13.font
            wrapMode: Text.Wrap
        }

        Column {
            id: cardList

            width: parent.width
            spacing: Theme.space.md
        }
    }

    component ShortcutCard: Card {
        id: shortcutCard

        property string title
        property string iconName
        property string tone
        property bool device: false
        property string query
        property bool assignedOnly: false
        readonly property var shortcutModel: entries

        width: parent ? parent.width : implicitWidth
        visible: entries.count > 0
        padding: 0
        horizontalPadding: 0

        ShortcutModel {
            id: entries

            device: shortcutCard.device
            filtered: SettingsCatalog.searching
            hits: SettingsCatalog.hits
            query: SettingsCatalog.searching ? "" : shortcutCard.query
            assignedOnly: !SettingsCatalog.searching && shortcutCard.assignedOnly
        }

        Column {
            width: parent.width

            Item {
                visible: !SettingsCatalog.searching
                width: parent.width
                height: Theme.space.md + Theme.space.xxs + Theme.size.tileSmall + Theme.space.sm + Theme.space.xxs

                Tile {
                    id: cardTile

                    x: Theme.size.settingRowPaddingH
                    y: Theme.space.md + Theme.space.xxs
                    small: true
                    iconName: shortcutCard.iconName
                    tone: shortcutCard.tone
                }

                Text {
                    anchors.left: cardTile.right
                    anchors.leftMargin: Theme.space.sm + Theme.space.xxs
                    anchors.verticalCenter: cardTile.verticalCenter
                    textFormat: Text.PlainText
                    text: shortcutCard.title
                    color: Theme.colors.textPrimary
                    font: Theme.type.groupTitle.font
                }

                Button {
                    objectName: "restoreShortcutGroup"
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.size.settingRowPaddingH
                    anchors.verticalCenter: cardTile.verticalCenter
                    visible: Commands.groupCustomized(shortcutCard.device)
                    tone: "ghost"
                    tiny: true
                    iconName: "reset"
                    text: qsTr("Restore this group's defaults")
                    onClicked: Commands.resetShortcutGroup(shortcutCard.device, shortcutCard.title)
                }
            }

            Repeater {
                model: entries

                delegate: ShortcutRow {
                    required property int index

                    width: parent ? parent.width : implicitWidth
                    divider: index > 0
                }
            }
        }
    }

    component TaskKeepSetting: SettingRow {
        id: keepRow

        readonly property var dayChoices: SettingsCatalog.taskRecordKeepDays ?? []
        readonly property var dayValue: device !== "" && deviceValues !== undefined
                                        && deviceValues["taskHistory.keepDays"] !== undefined
                                        ? deviceValues["taskHistory.keepDays"]
                                        : AppSettings.values["taskHistory.keepDays"]
        readonly property string mode: String(value)
        readonly property int days: dayValue === undefined ? -1 : Number(dayValue)
        readonly property int selected: {
            if (mode === "forever")
                return dayChoices.length
            return mode === "days" ? dayChoices.indexOf(days) : -1
        }
        readonly property bool custom: mode === "days" && selected < 0 && days > 0
        readonly property string label: {
            if (mode === "forever")
                return qsTr("Forever")
            if (mode === "days")
                return qsTr("%n day(s)", "", days)
            return mode === "runs" ? qsTr("By runs") : ""
        }
        readonly property Connections recordWatch: Connections {
            target: TaskRecords

            function onRecordsChanged() {
                keepRow.refreshUsage()
            }
        }
        property real usedBytes: 0

        function sizeText(bytes: real): string {
            if (bytes >= 1024 * 1024 * 1024)
                return (bytes / (1024 * 1024 * 1024)).toFixed(1) + " GB"
            if (bytes >= 10 * 1024 * 1024)
                return Math.round(bytes / (1024 * 1024)) + " MB"
            if (bytes >= 1024 * 1024)
                return (bytes / (1024 * 1024)).toFixed(1) + " MB"
            return (bytes > 0 ? Math.max(1, Math.ceil(bytes / 1024)) : 0) + " KB"
        }

        function refreshUsage() {
            usedBytes = TaskRecords.usageBytes("")
        }

        function write(values: var): bool {
            return device === "" ? AppSettings.setValues(values) : AppSettings.setDeviceValues(device, values)
        }

        function apply(index: int) {
            if (index >= dayChoices.length) {
                write({ [path]: "forever" })
                return
            }
            write({ [path]: "days", "taskHistory.keepDays": dayChoices[index] })
        }

        globalText: label
        path: "taskHistory.keep"
        fact: [TaskRecords.keepProblem,
               custom ? qsTr("Kept for %n day(s)", "", days) : "",
               qsTr("%1 used").arg(sizeText(usedBytes))].filter(text => text !== "").join(" · ")

        Component.onCompleted: refreshUsage()

        SegmentedControl {
            id: segments

            objectName: "taskKeepSegments"
            small: true
            model: keepRow.dayChoices.map(choice => qsTr("%n day(s)", "", choice)).concat([qsTr("Forever")])
            currentIndex: keepRow.selected
            Accessible.name: segments.currentIndex >= 0 && segments.currentIndex < segments.model.length
                             ? segments.model[segments.currentIndex] : keepRow.title
            Accessible.description: keepRow.title
            onActivated: index => keepRow.apply(index)
        }
    }

    component ProblemLine: Row {
        id: problemLine

        property string text

        visible: text !== ""
        width: parent ? parent.width : implicitWidth
        spacing: Theme.space.xs + Theme.space.xxs

        Accessible.role: Accessible.AlertMessage
        Accessible.name: problemLine.text

        Icon {
            y: (Theme.type.cap.lineHeight - height) / 2
            name: "alert"
            size: Theme.size.iconSmall
            color: Theme.colors.warningText
        }

        Text {
            width: parent.width - Theme.size.iconSmall - parent.spacing
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: problemLine.text
            color: Theme.colors.warningText
            font: Theme.type.cap.font
            lineHeight: Theme.type.cap.lineHeight
            lineHeightMode: Text.FixedHeight
            Accessible.ignored: true
        }
    }
}
