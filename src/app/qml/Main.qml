import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Window {
    id: root

    width: Theme.size.windowWidth
    height: Theme.size.windowHeight
    minimumWidth: Theme.size.mainWindowMinWidth
    minimumHeight: Theme.size.windowMinHeight
    visible: false
    title: qsTr("GameScrcpy")
    color: Theme.glass.base

    AmbientBackdrop {
        id: ambience

        objectName: "mainAmbience"
        z: -1
        frostSource: true
        anchors.fill: parent
    }

    property bool wasMaximized: false
    property bool greetingDue: false
    property bool searchOpen: false
    property bool guideAfterDisclaimer: false
    property string screenId: ""
    property bool screenStaged: false
    property bool screenDeferred: false
    property bool extensionsNoticeWanted: false
    property AiWindow assistantWindow: null
    readonly property bool narrow: root.width < Theme.size.narrowWindow
    readonly property real bubbleClear: hubAi.bubbleShown && hubAi.spot === null ? Theme.size.aiBubbleClear : 0
    readonly property int updateCount: Object.values(ExtensionUpdates.states)
                                             .filter(state => (state?.version ?? "") !== "").length
    readonly property var pageNames: ["devices", "profiles", "tasks", "extensions", "settings", "help"]
    readonly property var extensionPages: ExtensionPanels.panels.filter(entry => entry.where === "page")

    onVisibilityChanged: {
        if (visibility === Window.Maximized || visibility === Window.Windowed)
            wasMaximized = visibility === Window.Maximized
    }
    onVisibleChanged: {
        if (visible && greetingDue) {
            greetingDue = false
            greet()
        }
    }

    function greet() {
        if (!AppSettings.disclaimerShown)
            Qt.callLater(setupGuide.show, 0, "", "")
        else if (!AppSettings.setupGuideShown)
            Qt.callLater(setupGuide.show, 0, "", "")
        else if (AppSettings.sponsorMilestone > 0)
            Qt.callLater(sponsorDialog.ask, AppSettings.sponsorMilestone)
        if (CrashReport.pending)
            crashToast.open()
        Qt.callLater(root.playWaitingTour)
    }

    onClosing: close => {
        if (DeviceManager.quitting) {
            close.accepted = true
            return
        }
        const action = DeviceManager.mainWindowCloseAction()
        close.accepted = false
        if (action === "ask") {
            closeRemember.checkState = Qt.Unchecked
            closeWindowDialog.open()
            return
        }
        if (action === "keepRunning")
            root.keepInTray()
        else
            root.quitGameScrcpy()
    }

    function keepInTray() {
        if (!DeviceManager.keepRunningInTray())
            root.quitGameScrcpy()
        else
            root.hide()
    }

    function quitGameScrcpy() {
        if (root.assistantWindow !== null)
            root.assistantWindow.close()
        DeviceManager.quitFromMainWindow()
    }

    function bringForward() {
        if (!visible || visibility === Window.Minimized) {
            if (wasMaximized)
                showMaximized()
            else
                showNormal()
        }
        raise()
        requestActivate()
    }

    function attend(title: string, question: string) {
        const behind = !root.active
        root.bringForward()
        if (!behind)
            return
        root.alert(0)
        DeviceManager.notifyMain(title, question)
    }

    function confirmInstall(packageUrl: string) {
        installDialog.info = ExtensionHost.inspect(packageUrl)
        installDialog.packageUrl = packageUrl
        installDialog.source = ""
        installDialog.origin = ""
        installDialog.open()
    }

    function confirmDownloaded(packageUrl: string, source: string, origin: string) {
        root.confirmInstall(packageUrl)
        installDialog.source = source
        installDialog.origin = origin
    }

    function showExtension(id: string) {
        rail.currentIndex = 3
        const page = extensionsPage.ensure() as ExtensionsPage
        if (page === null || !page.reveal(id))
            root.notify(qsTr("This extension is not installed"), "warn")
    }

    function confirmBundle(bundleUrl: string) {
        bundleDialog.info = ExtensionHost.inspectBundle(bundleUrl)
        bundleDialog.bundleUrl = bundleUrl
        bundleDialog.open()
    }

    function confirmPackage(url: string) {
        if (url.toLowerCase().endsWith(".gsbundle"))
            root.confirmBundle(url)
        else
            root.confirmInstall(url)
    }

    function notify(message: string, tone: string) {
        toast.show(message, tone)
    }

    function reviewExtensions() {
        extensionsNotice.list = ExtensionHost.versionBlocked
        if (extensionsNotice.list.length === 0)
            return
        root.extensionsNoticeWanted = true
        root.maybeShowExtensionsNotice()
    }

    function maybeShowExtensionsNotice() {
        if (!root.extensionsNoticeWanted || ModalStack.anyOpenIn(root))
            return
        root.extensionsNoticeWanted = false
        extensionsNotice.open()
    }

    function exportDiagnostics() {
        DialogFolders.apply(diagnosticsDialog, "diagnostics")
        diagnosticsDialog.selectedFile = DiagnosticsBundle.suggestedName()
        diagnosticsDialog.open()
    }

    function showHelp(topic: string) {
        rail.currentIndex = 5
        const help = helpPage.ensure() as HelpPage
        help.open(topic)
    }

    function searchFor(text: string) {
        root.bringForward()
        root.searchOpen = true
        searchField.text = text
        searchField.begin()
    }

    function screenProfile(words: string, mirror: var): var {
        const profiles = ProfileLibrary.entries.filter(entry => (entry.error ?? "") === "")
        return profiles.find(entry => words !== "" && entry.name === words)
               ?? (mirror !== null ? profiles.find(entry => entry.id === mirror.profileId) : undefined)
               ?? profiles.find(entry => entry.logic === true) ?? profiles[0] ?? null
    }

    function screenReady(id: string): bool {
        if (!DeviceManager.adbReady)
            return false
        if (/^M2\./.test(id))
            return DeviceManager.mirrors.length >= 4
        const inMirror = /^(M1|E1\.[1-7]$|L1\.([1-9]|1[0-2])$)/.test(id)
                         || ["D1.7", "D1.10", "DL1.2", "DL1.3", "DL1.12"].includes(id)
        if (inMirror && DeviceManager.mirrors.length === 0)
            return false
        if (id === "DL1.9" || id === "DL1.14")
            return devicesPage.firstCapture() !== ""
        return true
    }

    function settleScreen() {
        if (!root.screenStaged || root.screenDeferred || MirrorRequests.screenAnnounced)
            return
        const id = MirrorRequests.screen
        if (id === "AI1.8" && McpServer.approval === "")
            return
        if (id === "DL1.11" && McpServer.confirmation.id === undefined) {
            if (McpServer.approval !== "")
                McpServer.approveForRun(McpServer.approval)
            return
        }
        if (id === "DL1.17") {
            if (ExtensionHost.versionBlocked.length === 0)
                return
            root.reviewExtensions()
        }
        MirrorRequests.announceScreen(root.contentItem, id)
    }

    function stageScreen() {
        const split = root.screenId.indexOf(":")
        const id = split >= 0 ? root.screenId.slice(0, split) : root.screenId
        const words = split >= 0 ? root.screenId.slice(split + 1) : ""
        if (id === "" || root.screenStaged || !root.screenReady(id))
            return
        root.screenStaged = true
        MirrorRequests.words = words
        MirrorRequests.screen = id
        const mirror = DeviceManager.mirrors.length > 0 ? DeviceManager.mirrors[0] : null
        const serial = mirror !== null ? mirror.serial : ""
        const profile = root.screenProfile(words, mirror)
        const settingsPages = { "A1.6": "video", "S1.1": "video", "S1.2": "window", "S1.3": "audio", "S1.4": "input",
                                "S1.5": "shortcuts", "S1.6": "phone", "S1.7": "recording", "S1.8": "ai", "S1.9": "mcp",
                                "S1.10": "appearance", "S1.11": "startup", "S1.12": "extensions", "S1.13": "about",
                                "S1.15": "video" }
        const helpTopics = { "H1.1": "", "H1.2": "connecting", "H1.3": "faq", "H1.4": "api/vision", "TR1.8": "tours" }
        if (settingsPages[id] !== undefined) {
            root.showSettings(settingsPages[id])
            root.settleScreen()
            return
        }
        if (helpTopics[id] !== undefined) {
            root.showHelp(helpTopics[id])
            root.settleScreen()
            return
        }
        const onProfiles = callback => {
            rail.currentIndex = 1
            profilesPage.whenReady(item => callback(item as ProfilesPage))
        }
        const onTasks = callback => {
            rail.currentIndex = 2
            tasksPage.whenReady(item => callback(item as TasksPage))
        }
        const onExtensions = callback => {
            rail.currentIndex = 3
            extensionsPage.whenReady(item => callback(item as ExtensionsPage))
        }
        switch (id) {
        case "A1.5":
            root.searchFor(words)
            break
        case "D1.5": {
            const chosen = DeviceManager.mirrors.map(each => each.serial)
            for (const each of DeviceManager.onlineSerials) {
                if (chosen.length < 3 && !chosen.includes(each))
                    chosen.push(each)
            }
            for (const each of chosen)
                DeviceManager.batch.setSelected(each, true)
            break
        }
        case "D1.6":
            Commands.trigger("wireless.pair", "")
            break
        case "D1.7":
            Commands.trigger("device.settings", serial)
            break
        case "D1.8":
        case "D1.9": {
            const mirrored = DeviceManager.mirrors.map(each => each.serial)
            const idle = DeviceManager.onlineSerials.find(each => !mirrored.includes(each)) ?? serial
            Commands.trigger(id === "D1.8" ? "device.apps" : "device.files", idle)
            break
        }
        case "D1.10":
            devicesPage.showSync(serial)
            break
        case "D1.12":
            devicesPage.showUnavailable()
            break
        case "DL1.9":
            devicesPage.openCaptureSheet(devicesPage.firstCapture())
            break
        case "DL1.14":
            devicesPage.showCaptureAssign(devicesPage.firstCapture())
            break
        case "P1.1":
        case "P1.7":
            onProfiles(page => page.chosen = profile !== null ? profile.id : "")
            break
        case "P1.2":
            onProfiles(page => page.filter = "deleted")
            break
        case "P1.3":
            onProfiles(page => page.startNewProfile())
            break
        case "P1.4":
        case "P1.5":
            onProfiles(page => page.startNewProfileFrom(id === "P1.4" ? "ai" : "community"))
            break
        case "P1.6":
            onProfiles(page => page.chosen = "")
            break
        case "DL1.6":
            onProfiles(page => page.startRename(profile))
            break
        case "DL1.7":
            onProfiles(page => page.startExport(profile))
            break
        case "DL1.15":
            onProfiles(page => page.copyProfile(profile.id, profile.name, false))
            break
        case "DL1.16":
            onProfiles(page => page.showImport({ failed: [], imported: [],
                                                 logic: [{ url: ProfileLibrary.folder + "/" + profile.id,
                                                           file: profile.name + ".gsprofile",
                                                           logic: ["logic.gsbp", "controls/fire.gsbp", "helper.ts"] }] }))
            break
        case "DL1.21":
            onProfiles(page => page.confirmRemoval(profile))
            break
        case "E1.8":
            onProfiles(page => page.edit(profile, null))
            break
        case "T1.1":
            onTasks(page => page.chosen = (page.tasks[0] ?? {}).id ?? "")
            break
        case "T1.2":
            onTasks(page => {
                const task = page.tasks[0] ?? null
                if (task !== null)
                    page.showRuns(task)
            })
            break
        case "T1.3":
        case "DL1.18":
            onTasks(page => page.startExample(id === "DL1.18"))
            break
        case "T1.4":
            onTasks(page => {
                const task = page.tasks.find(entry => entry.readOnly !== true) ?? null
                if (task !== null)
                    TaskLibrary.remove(task.id)
            })
            break
        case "L1.13":
            onTasks(page => DeviceManager.openTaskLogic((page.tasks[0] ?? {}).id ?? ""))
            break
        case "X1.1":
            onExtensions(page => page.tab = 0)
            break
        case "X1.2":
            onExtensions(page => {
                const entry = page.extensions.find(each => (each.settings ?? []).length > 0) ?? page.extensions[0]
                if (entry !== undefined)
                    page.openSettings(entry)
            })
            break
        case "X1.3":
            onExtensions(() => ExtensionHost.startBisect())
            break
        case "X1.4":
            onExtensions(page => page.tab = 1)
            break
        case "X1.5":
            onExtensions(page => page.tab = 2)
            break
        case "X1.6":
            onExtensions(page => {
                if (page.extensions.length > 0)
                    page.showDetails(page.extensions[0])
            })
            break
        case "S1.14":
            root.showSettings("video")
            settingsPage.whenReady(item => {
                (item as SettingsPage).searchFor(words)
                (item as SettingsPage).focusSearch()
            })
            break
        case "DL1.20":
            root.showSettings("video")
            settingsPage.whenReady(item => (item as SettingsPage).openCropDialog())
            break
        case "H1.5":
            root.showHelp("")
            HelpLibrary.query = words
            (helpPage.ensure() as HelpPage).focusSearch()
            break
        case "TR1.1":
            setupGuide.show(0, "", "")
            break
        case "TR1.2":
            disclaimerDialog.open()
            break
        case "TR1.3":
            setupGuide.show(1, "", "")
            break
        case "TR1.4":
            setupGuide.show(2, "", "")
            break
        case "TR1.5":
            welcomeTour.startAt(4)
            break
        case "TR1.6":
            AppSettings.markTourChapterSeen("welcome", welcomeTour.chapters[0].key)
            AppSettings.markTourChapterSeen("welcome", welcomeTour.chapters[1].key)
            welcomeTour.startAt(welcomeTour.chapters[2].first)
            welcomeTour.contentsOpen = true
            break
        case "TR1.7":
            root.replayTour("tasks")
            break
        case "DL1.1":
            closeWindowDialog.open()
            break
        case "DL1.4":
            root.confirmInstall(words)
            break
        case "DL1.5":
            sponsorDialog.ask(10)
            break
        case "DL1.13":
            updateDialog.open()
            break
        case "N1.1":
            trayMenu.popup()
            break
        case "AI1.2":
        case "AI1.4":
            hubAi.show()
            break
        case "AI1.3":
        case "DL1.19":
            root.screenDeferred = true
            hubAi.show()
            break
        case "AI1.5":
            AiChats.openWindow()
            break
        case "AI1.6":
            root.screenDeferred = true
            AiChats.openWindow()
            break
        case "AI1.7": {
            const draft = McpServer.pendingDrafts[0] ?? null
            if (draft !== null)
                mcpPrompts.showDraft(draft.client, draft.target, true)
            break
        }
        case "M1.5":
            Commands.trigger("device.fullscreen", serial)
            break
        case "M1.6":
            Commands.trigger("device.mini", serial)
            break
        case "M2.1":
            Commands.trigger("devices.grid", "")
            break
        case "M2.2":
            Commands.trigger("devices.grid", "")
            DeviceManager.setSyncFollowers(serial, DeviceManager.mirrors.slice(1).map(each => each.serial))
            DeviceManager.showWindow(DeviceManager.mirrors[1]?.serial ?? "")
            break
        case "E1.1":
            Commands.trigger("device.editKeymap", serial)
            break
        case "E1.2":
        case "E1.3":
        case "E1.4":
        case "E1.5":
        case "E1.6":
        case "E1.7":
        case "L1.2":
        case "L1.3":
        case "L1.4":
        case "L1.5":
        case "L1.6":
        case "L1.7":
        case "L1.8":
        case "L1.9":
        case "L1.10":
        case "L1.11":
        case "L1.12":
        case "DL1.12":
            root.screenDeferred = true
            Commands.trigger("device.editKeymap", serial)
            break
        case "L1.1":
            if (profile !== null)
                DeviceManager.openLogic(profile.id)
            break
        case "V1.1":
            if (profile !== null)
                DeviceManager.openVisionWorkbench("", profile.id)
            break
        default:
            if (mirror !== null && /^(M1|DL1\.[23]$)/.test(id)) {
                root.screenDeferred = true
                MirrorRequests.showScreen(serial, id)
            }
            break
        }
        root.settleScreen()
    }

    function showSettings(section: string) {
        SettingsCatalog.enterGlobal()
        const settings = settingsPage.ensure() as SettingsPage
        rail.currentIndex = 4
        if (section !== "")
            settings.open(section)
    }

    function showExtensionPage(entry: var) {
        extensionPage.entryId = entry.id
        rail.currentIndex = 6
    }

    function replayTour(key: string) {
        if (key === "setup") {
            setupGuide.show(0, "", "")
            root.bringForward()
            return
        }
        if (key.startsWith("welcome:")) {
            root.showTourChapter(Number(key.slice(8)))
            return
        }
        switch (key) {
        case "devices":
            AppSettings.resetTour(key)
            rail.currentIndex = 0
            devicesPage.startTour()
            break
        case "profiles":
            AppSettings.resetTour(key)
            rail.currentIndex = 1
            profilesPage.whenReady(item => (item as ProfilesPage).startTour())
            break
        case "tasks":
            AppSettings.resetTour(key)
            rail.currentIndex = 2
            tasksPage.whenReady(item => (item as TasksPage).startTour())
            break
        case "extensions":
            AppSettings.resetTour(key)
            rail.currentIndex = 3
            extensionsPage.whenReady(item => (item as ExtensionsPage).startTour())
            break
        case "settings":
            AppSettings.resetTour(key)
            rail.currentIndex = 4
            settingsPage.whenReady(item => (item as SettingsPage).startTour())
            break
        case "assistant":
            AppSettings.resetTour(key)
            root.notify(qsTr("The tour plays the next time you open the AI assistant"))
            break
        case "mirror":
            AppSettings.resetTour(key)
            root.notify(qsTr("The tour plays the next time you open a mirror window"))
            break
        case "keymap":
            AppSettings.resetTour(key)
            root.notify(qsTr("The tour plays the next time you edit the key mapping"))
            break
        case "logic":
            AppSettings.resetTour(key)
            root.notify(qsTr("The tour plays the next time you open the logic view"))
            break
        case "all":
            AppSettings.resetTours()
            root.notify(qsTr("The tours play again the next time you open each of them"))
            break
        default: {
            const found = ExtensionHost.tours.find(tour => tour.key === key)
            if (found === undefined) {
                root.notify(qsTr("The extension of this tour is not on"))
                break
            }
            AppSettings.resetTour(key)
            extensionTour.entry = found
            extensionTour.restart()
            break
        }
        }
        root.bringForward()
    }

    function tourStep(step: var): var {
        const target = step.target ?? ""
        if (target === "")
            return { centered: true, title: step.title, text: step.text }
        return { target: () => root.tourTarget(target), title: step.title, text: step.text }
    }

    function welcomeSteps(): var {
        const list = []
        const entries = welcomeTourScript.steps
        for (let index = 0; index < entries.length; ++index) {
            const entry = entries[index]
            const copy = Object.assign({}, entry)
            const target = entry.target ?? ""
            if (target !== "")
                copy.target = function() { return root.welcomeTarget(target) }
            list.push(copy)
        }
        return list
    }

    function welcomeTarget(target: string): Item {
        if (target === "corner")
            return root.findWhere(root.contentItem, item => item.objectName === "aiBubble")
        if (target === "devices-pair")
            return root.findWhere(devicesPage, item => item.objectName === "devicesPair")
        if (target === "devices-card")
            return root.findWhere(devicesPage, item => item.objectName === "deviceCard")
        if (target === "devices-mirror")
            return root.findWhere(devicesPage, item => item.objectName === "deviceMirror")
        const colon = target.indexOf("-")
        const area = target.slice(0, colon)
        const name = target.slice(colon + 1)
        if (area === "nav") {
            const index = root.pageNames.indexOf(name)
            if (index < 0)
                return null
            root.showTourPage(index)
            return root.findWhere(rail, item => item.objectName === "navItem" + index)
        }
        if (area === "profiles") {
            const page = profilesPage.item as ProfilesPage
            if (page === null)
                return null
            if (name === "list")
                return root.findWhere(page, item => item.objectName === "profilesList")
            if (name === "new")
                return root.findWhere(page, item => item.objectName === "newProfile"
                                                   || item.objectName === "firstProfile")
            if (name === "card")
                return root.findWhere(page, item => item.objectName === "profileCard")
            if (name === "more")
                return root.findWhere(page, item => item.objectName === "profileMore")
        }
        return null
    }

    function showTourChapter(index: int) {
        root.bringForward()
        welcomeTour.startAt(0)
        welcomeTour.startFromChapter(index)
    }

    function showTourPage(index: int) {
        if (index < 0 || index >= root.pageNames.length)
            return
        if (index === 1) {
            profilesPage.ensure()
        } else if (index === 2) {
            tasksPage.ensure()
        } else if (index === 3) {
            extensionsPage.ensure()
        } else if (index === 4) {
            SettingsCatalog.enterGlobal()
            settingsPage.ensure()
        } else if (index === 5) {
            helpPage.ensure()
        }
        rail.currentIndex = index
    }

    function tourNames(): var {
        const list = []
        for (let index = 0; index < welcomeTour.chapters.length; ++index)
            list.push({ key: "welcome:" + index, name: welcomeTour.chapters[index].name,
                        chapter: welcomeTour.chapters[index].key })
        return list
    }

    function tourTarget(target: string): Item {
        const extension = extensionTour.entry !== null ? extensionTour.entry.extension : ""
        if (target === "card") {
            rail.currentIndex = 3
            const page = extensionsPage.ensure() as ExtensionsPage
            return root.findWhere(page, item => item.objectName === "extensionCard"
                                               && item.modelData?.id === extension)
        }
        if (target === "device") {
            rail.currentIndex = 0
            return root.findWhere(devicesPage, item => typeof item.serial === "string"
                                                      && item.serial.startsWith("box:" + extension + "/"))
        }
        if (target.startsWith("page:")) {
            const name = target.slice(5)
            return root.findWhere(extensionNav, item => item.objectName === "extensionNavItem"
                                                       && item.modelData?.extension === extension
                                                       && item.modelData?.name === name)
        }
        if (target.startsWith("settings:")) {
            const name = target.slice(9)
            rail.currentIndex = 4
            const page = settingsPage.ensure() as SettingsPage
            if (page === null)
                return null
            if (page.current !== "extensions")
                page.open("extensions")
            return root.findWhere(page, item => item.objectName === "extensionSettingsPanel"
                                               && item.panelEntry?.extension === extension
                                               && item.panelEntry?.name === name)
        }
        return null
    }

    function findWhere(from: Item, wanted: var): Item {
        if (from === null)
            return null
        if (wanted(from))
            return from
        const kids = from.children
        for (let index = 0; index < kids.length; ++index) {
            const found = root.findWhere(kids[index], wanted)
            if (found !== null)
                return found
        }
        return null
    }

    function playWaitingTour() {
        if (extensionTour.running || AppSettings.toursQuiet || !root.visible)
            return
        const waiting = ExtensionHost.tours.find(tour => tour.start === "enabled" && !AppSettings.tourSeen(tour.key))
        if (waiting === undefined)
            return
        extensionTour.entry = waiting
        extensionTour.restart()
    }

    Binding {
        target: AppSettings
        property: "toursQuiet"
        value: ModalStack.anyOpenIn(root)
    }

    Binding {
        target: Theme
        property: "dark"
        value: AppSettings.theme === "system" ? Application.styleHints.colorScheme !== Qt.ColorScheme.Light
                                              : AppSettings.theme !== "light"
    }
    Binding {
        target: Theme
        property: "style"
        value: AppSettings.style
    }
    Binding {
        target: Theme
        property: "accentName"
        value: AppSettings.accent
    }
    Binding {
        target: Theme
        property: "reducedMotion"
        value: AppSettings.reducedMotion
    }
    Binding {
        target: Theme
        property: "reducedTransparency"
        value: AppSettings.reducedTransparency
    }
    Binding {
        target: Theme
        property: "palette"
        value: ExtensionHost.themes.find(theme => theme.key === AppSettings.palette) ?? ({})
    }

    Connections {
        target: SettingsCatalog

        function onOpenRequested() {
            rail.currentIndex = 4
        }
    }

    Connections {
        target: profilesPage.item as ProfilesPage

        function onNotify(message: string, tone: string) {
            root.notify(message, tone)
        }
    }

    Connections {
        target: tasksPage.item as TasksPage

        function onNotify(message: string, tone: string) {
            root.notify(message, tone)
        }
    }

    Connections {
        target: settingsPage.item as SettingsPage

        function onDiagnosticsRequested() {
            root.exportDiagnostics()
        }
    }

    Connections {
        target: helpPage.item as HelpPage

        function onGuideRequested() {
            setupGuide.show(1, "", "")
        }

        function onTourRequested(key: string) {
            root.replayTour(key)
        }

        function onSponsorRequested() {
            sponsorDialog.offer()
        }
    }

    Connections {
        target: AppSettings

        function onSaveBusy() {
            root.notify(qsTr("Not saved: another program is using the file"), "bad")
        }
    }

    Connections {
        target: ExtensionLinks

        function onExtensionWanted(id: string) {
            root.showExtension(id)
            root.bringForward()
        }

        function onPackageReady(fileUrl: string, source: string) {
            linkToast.close()
            if (installDialog.visible || bundleDialog.visible) {
                ExtensionLinks.release()
                root.notify(qsTr("Close the open install dialog first, then open the link again"), "warn")
                root.bringForward()
                return
            }
            rail.currentIndex = 3
            root.confirmDownloaded(fileUrl, source, "link")
            root.bringForward()
        }

        function onFailed(message: string) {
            linkToast.close()
            root.notify(message, "bad")
            root.bringForward()
        }

        function onDownloadChanged() {
            if (ExtensionLinks.downloading && !linkToast.opened)
                linkToast.open()
            else if (!ExtensionLinks.downloading)
                linkToast.close()
        }
    }

    Connections {
        target: ExtensionUpdates

        function onPackageReady(fileUrl: string, source: string) {
            if (installDialog.visible || bundleDialog.visible) {
                ExtensionUpdates.release()
                root.notify(qsTr("Close the open install dialog first, then choose Update again"), "warn")
                return
            }
            rail.currentIndex = 3
            const page = extensionsPage.ensure() as ExtensionsPage
            if (page === null || !page.installQuietUpdate(fileUrl))
                root.confirmDownloaded(fileUrl, source, "update")
        }

        function onFailed(message: string) {
            root.notify(message, "bad")
        }

        function onCheckFinished(offered: int, problems: int, manual: bool) {
            if (offered > 0)
                root.notify(qsTr("%n extension update(s) available", "", offered), "ok")
            else if (manual && problems > 0)
                root.notify(qsTr("Some update lists could not be read; the extension details say why"), "warn")
            else if (manual)
                root.notify(qsTr("Your extensions are up to date"), "ok")
        }
    }

    Connections {
        target: ExtensionHost

        function onInstallFinished(result: var) {
            ExtensionLinks.release()
            ExtensionUpdates.release()
            if (result.ok === true) {
                if (result.consentRequired === true)
                    root.notify(qsTr("Installed %1 %2. It needs more than before: turn it on in Extensions to allow it")
                                .arg(result.id).arg(result.version), "warn")
                else
                    root.notify(qsTr("Installed %1 %2").arg(result.id).arg(result.version), "ok")
                return
            }
            const problem = (result.problems ?? [])[0] ?? {}
            root.notify(problem.hint || problem.detail || problem.code || qsTr("Installation failed"), "bad")
        }

        function onBundleFinished(result: var) {
            const installed = result.installed ?? []
            if (result.ok === true) {
                root.notify(qsTr("Installed %n extension(s) from %1", "", installed.length).arg(result.name ?? ""), "ok")
                return
            }
            const problem = (result.problems ?? [])[0] ?? {}
            root.notify(problem.hint || problem.detail || problem.code || qsTr("Installation failed"), "bad")
        }

        function onSaveBusy() {
            root.notify(qsTr("Not saved: another program is using the file"), "bad")
        }

        function onNativeStopped(name: string) {
            root.notify(qsTr("%1 stopped working three times within a minute and was turned off").arg(name), "bad")
        }

        function onModulesFailed(name: string) {
            root.notify(qsTr("%1 failed three times within 10 seconds and was turned off").arg(name), "bad")
        }

        function onExtensionsChanged() {
            Qt.callLater(root.playWaitingTour)
        }
    }

    Connections {
        target: DeviceManager

        function onFilterBudgetExceeded(serial: string, filter: string, frameMs: real) {
            const id = filter.split("/")[0]
            const entry = ExtensionHost.entries.find(item => item.id === id)
            budgetToast.extensionId = id
            budgetToast.show(qsTr("%1: video filters take %2 ms a frame").arg(entry?.name ?? id).arg(frameMs.toFixed(1)),
                             "warn")
        }

        function onUsbDriverReady(name: string) {
            root.notify(qsTr("The driver is installed: %1 can be controlled over AOA now").arg(name), "ok")
        }

        function onRecordingFinished(info: var) {
            recordingDialog.show(info)
            root.bringForward()
        }

        function onRecordingNotice(text: string, tone: string) {
            root.notify(text, tone)
        }

        function onMainWindowWanted() {
            root.bringForward()
        }

        function onTrayMenuWanted() {
            trayMenu.popup()
        }

        function onTasksPageWanted(task: string) {
            Commands.trigger("hub.tasks")
            if (task !== "")
                (tasksPage.ensure() as TasksPage).chosen = task
        }

        function onExtensionStopped(name: string) {
            root.notify(qsTr("%1 stopped working three times within a minute and was turned off").arg(name), "bad")
        }

        function onRebootRequested(serial: string, name: string, mode: int) {
            rebootDialog.targetSerial = serial
            rebootDialog.targetName = name
            rebootDialog.mode = mode
            rebootDialog.open()
        }
    }

    Connections {
        target: DiagnosticsBundle

        function onExportFinished(result: var) {
            if (result.ok === true)
                root.notify(qsTr("Diagnostics saved as %1").arg(result.name ?? ""), "ok")
            else
                root.notify(qsTr("Could not save the diagnostics"), "bad")
        }
    }

    Connections {
        target: SetupGuide

        function onOpenRequested(page: int, vendor: string, step: string) {
            setupGuide.show(page, vendor, step)
            root.bringForward()
        }
    }

    Connections {
        target: AiAssistant

        function onSettingsWanted() {
            root.showSettings("assistant")
            root.bringForward()
        }
    }

    Connections {
        target: AiChats

        function onWindowWanted() {
            if (root.assistantWindow === null) {
                root.assistantWindow = assistantWindowMaker.createObject(null) as AiWindow
                AiChats.windowOpen = root.assistantWindow !== null
                return
            }
            if (root.assistantWindow.visibility === Window.Minimized)
                root.assistantWindow.showNormal()
            root.assistantWindow.raise()
            root.assistantWindow.requestActivate()
        }

        function onPageWanted(page: string, section: string) {
            if (page === "help") {
                root.showHelp(section)
            } else if (page === "settings") {
                root.showSettings(section)
            } else {
                const index = root.pageNames.indexOf(page)
                if (index < 0)
                    return
                rail.currentIndex = index
            }
            root.bringForward()
        }
    }

    Connections {
        target: Commands

        function onUiRequested(id: string, target: string) {
            switch (id) {
            case "hub.devices":
                rail.currentIndex = 0
                break
            case "hub.profiles":
                rail.currentIndex = 1
                break
            case "hub.tasks":
                rail.currentIndex = 2
                root.bringForward()
                break
            case "hub.extensions":
                rail.currentIndex = 3
                break
            case "hub.settings":
                SettingsCatalog.enterGlobal()
                rail.currentIndex = 4
                break
            case "settings.search":
                if (rail.currentIndex !== 4) {
                    SettingsCatalog.enterGlobal()
                    rail.currentIndex = 4
                }
                (settingsPage.ensure() as SettingsPage).focusSearch()
                break
            case "wireless.pair":
                rail.currentIndex = 0
                devicesPage.startPairing()
                break
            case "app.about":
                root.showSettings("about")
                break
            case "app.sponsor":
                sponsorDialog.offer()
                break
            case "app.help":
                root.showHelp(target !== "" ? target
                                            : HelpLibrary.articleFor(pageHost.current === helpPage ? "help"
                                                                     : root.pageNames[rail.currentIndex] ?? ""))
                break
            case "app.guide":
                root.showHelp("tours")
                break
            case "app.commandPalette":
                root.bringForward()
                root.searchOpen = true
                Qt.callLater(searchField.begin)
                return
            case "app.assistant":
                AiChats.toggle()
                return
            case "app.mainWindow":
                if (root.visible && root.active)
                    root.keepInTray()
                else
                    root.bringForward()
                return
            case "device.settings": {
                if (devicesPage.openCaptureSheet(target)) {
                    rail.currentIndex = 0
                    break
                }
                const device = Commands.device(target)
                if ((device.deviceId ?? "") === "")
                    return
                phoneSheet.show(device.deviceId, device.name, target)
                break
            }
            case "device.apps":
                rail.currentIndex = 0
                devicesPage.showApps(target)
                break
            case "device.appsHere":
                rail.currentIndex = 0
                devicesPage.showAppsForDisplay(target)
                break
            case "device.desktop":
                DeviceManager.openDesktop(target)
                break
            case "device.files":
                rail.currentIndex = 0
                devicesPage.showFiles(target)
                break
            case "device.network":
                rail.currentIndex = 0
                devicesPage.showNetwork()
                break
            case "devices.grid":
                DeviceManager.showGrid()
                return
            case "devices.tile":
                DeviceManager.tileMirrors()
                return
            default:
                console.warn("no handler for the command", id)
                return
            }
            root.bringForward()
        }
    }

    DeviceSettingsSheet {
        id: phoneSheet
    }

    Connections {
        target: PhoneSettings

        function onWanted(deviceId: string, name: string, serial: string) {
            phoneSheet.show(deviceId, name, serial)
            root.bringForward()
        }
    }

    WindowChrome {
        id: chrome
        window: root
        titleBar: titleBarItem
        minimizeButton: titleBarItem.minimizeButton
        maximizeButton: titleBarItem.maximizeButton
        closeButton: titleBarItem.closeButton
        darkMode: Theme.dark
    }

    TitleBar {
        id: titleBarItem

        window: root
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top

        GlobalSearchField {
            id: searchField

            x: compact ? (parent.width - width) / 2 : 0
            width: compact ? implicitWidth : parent.width
            height: parent.height
            compact: root.narrow && !root.searchOpen
            onExpandRequested: {
                root.searchOpen = true
                searchField.begin()
            }
            onSearchingChanged: {
                if (!searching)
                    root.searchOpen = false
            }
            Component.onCompleted: chrome.setHitTestVisible(searchField, true)
        }
    }

    NavRail {
        id: rail

        anchors.left: parent.left
        anchors.top: titleBarItem.bottom
        anchors.bottom: parent.bottom
        width: implicitWidth
        compact: root.narrow
        model: [
            { text: qsTr("Devices"), icon: "phone" },
            { text: qsTr("Profiles"), icon: "layers" },
            { text: qsTr("Tasks"), icon: "bot", dot: DeviceManager.taskRuns.length > 0 },
            { text: qsTr("Extensions"), icon: "puzzle", badge: root.updateCount > 0 ? String(root.updateCount) : "" },
            { text: qsTr("Help"), icon: "help", bottom: true, page: 5 },
            { text: qsTr("Settings"), icon: "gear", bottom: true, page: 4 }
        ]
        onActivated: index => {
            if (index === 4)
                SettingsCatalog.enterGlobal()
            rail.currentIndex = index
        }

        UiNavSection {
            id: extensionNav

            pages: root.extensionPages
            currentId: extensionPage.entryId
            active: pageHost.current === extensionPage
            maximumHeight: rail.availableHeight - 6 * (Theme.size.railItemHeight + Theme.size.railGap)
            onPicked: entry => root.showExtensionPage(entry)
        }
    }

    GlassPanel {
        id: panel

        objectName: "contentIsland"
        anchors.left: rail.right
        anchors.top: titleBarItem.bottom
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: Theme.size.islandGap
        anchors.bottomMargin: Theme.size.islandGap
        level: GlassPanel.Island
        clipped: true

        SettingsSaveBar {
            id: settingsSaveBar

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: Theme.space.lg
            anchors.rightMargin: Math.max(Theme.space.lg, root.bubbleClear)
        }

        BisectBar {
            id: bisectBar

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Theme.space.lg
        }

        PageHost {
            id: pageHost

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: settingsSaveBar.visible ? settingsSaveBar.top : parent.bottom
            anchors.top: bisectBar.visible ? bisectBar.bottom : parent.top
            currentIndex: rail.currentIndex

            DevicesPage {
                id: devicesPage
            }

            LazyPage {
                id: profilesPage

                page: Component {
                    ProfilesPage {}
                }
            }

            LazyPage {
                id: tasksPage

                page: Component {
                    TasksPage {
                        bubbleClear: root.bubbleClear
                    }
                }
            }

            LazyPage {
                id: extensionsPage

                page: Component {
                    ExtensionsPage {}
                }
            }

            Connections {
                target: extensionsPage.item as ExtensionsPage

                function onPackageChosen(url: string) {
                    root.confirmPackage(url)
                }

                function onTourRequested(key: string) {
                    root.replayTour(key)
                }
            }

            LazyPage {
                id: settingsPage

                page: Component {
                    SettingsPage {}
                }
                onItemReady: loaded => {
                    const settings = loaded as SettingsPage
                    settings.extensionWanted.connect(id => root.showExtension(id))
                    settings.globalSearchWanted.connect(text => root.searchFor(text))
                }
            }

            LazyPage {
                id: helpPage

                page: Component {
                    HelpPage {}
                }
                onItemReady: loaded => {
                    (loaded as HelpPage).tourChapters = Qt.binding(() => root.tourNames())
                }
            }

            UiPage {
                id: extensionPage
            }
        }
    }

    DropArea {
        id: packageDrop

        property bool profiles: false

        function packagesIn(urls: list<url>): list<string> {
            const found = []
            for (let i = 0; i < urls.length; ++i) {
                const candidate = urls[i].toString()
                const lower = candidate.toLowerCase()
                if (candidate.startsWith("file:") && (lower.endsWith(".gsext") || lower.endsWith(".gsbundle")))
                    found.push(candidate)
            }
            return found
        }

        function profilesIn(urls: list<url>): list<url> {
            const found = []
            for (let i = 0; i < urls.length; ++i) {
                if (ProfileLibrary.isProfileFile(urls[i]) || Converters.accepts("profile", urls[i]))
                    found.push(urls[i])
            }
            return found
        }

        anchors.fill: panel
        enabled: rail.currentIndex !== 0 || devicesPage.listShown
        onEntered: drag => {
            packageDrop.profiles = packageDrop.profilesIn(drag.urls).length > 0
            if (!packageDrop.profiles && packageDrop.packagesIn(drag.urls).length === 0)
                drag.accepted = false
            else
                drag.accept(Qt.CopyAction)
        }
        onDropped: drop => {
            const profiles = packageDrop.profilesIn(drop.urls)
            if (profiles.length > 0) {
                drop.accept(Qt.CopyAction)
                rail.currentIndex = 1
                profilesPage.whenReady(item => (item as ProfilesPage).importUrls(profiles))
                return
            }
            const found = packageDrop.packagesIn(drop.urls)
            if (found.length === 0)
                return
            if (!found.every(url => ExtensionHost.isLocalFile(url))) {
                root.notify(qsTr("Only packages on this computer can be installed. Copy it to this computer first"), "warn")
                return
            }
            drop.accept(Qt.CopyAction)
            if (found.length > 1) {
                root.notify(qsTr("Drop one extension package at a time"), "warn")
                return
            }
            Qt.callLater(root.confirmPackage, found[0])
        }

        Item {
            anchors.fill: parent
            visible: packageDrop.containsDrag

            GlassPanel {
                anchors.fill: parent
                level: GlassPanel.Thick
                outlined: false
                radius: Theme.radius.xl
            }

            Rectangle {
                anchors.fill: parent
                radius: Theme.radius.xl
                color: "transparent"
                border.width: Theme.size.focusRing
                border.color: Theme.colors.accent
            }

            Column {
                anchors.centerIn: parent
                spacing: Theme.space.md

                Tile {
                    anchors.horizontalCenter: parent.horizontalCenter
                    huge: true
                    tone: "accent"
                    iconName: packageDrop.profiles ? "keyboard" : "puzzle"
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    textFormat: Text.PlainText
                    text: packageDrop.profiles ? qsTr("Drop to import the profile") : qsTr("Drop to install the extension")
                    color: Theme.colors.textPrimary
                    font: Theme.type.sub.font
                }
            }
        }
    }

    CommandPalette {
        id: commandPalette

        field: searchField
    }

    Connections {
        target: GlobalSearch

        function onSettingRequested(page: string, key: string) {
            SettingsCatalog.enterGlobal()
            rail.currentIndex = 4
            settingsPage.whenReady(item => (item as SettingsPage).showSetting(page, key))
            root.bringForward()
        }

        function onProfileRequested(id: string) {
            rail.currentIndex = 1
            profilesPage.whenReady(item => (item as ProfilesPage).showProfile(id))
            root.bringForward()
        }

        function onDeviceRequested(serial: string) {
            Commands.trigger("device.settings", serial)
        }

        function onHelpRequested(article: string, anchor: string) {
            root.showHelp(anchor !== "" ? article + "#" + anchor : article)
        }
    }

    component CloseChoice: T.AbstractButton {
        id: choice

        property string iconName
        property string note

        implicitHeight: choiceColumn.implicitHeight + 2 * Theme.space.lg
        hoverEnabled: true
        Accessible.name: choice.text
        Accessible.description: choice.note

        background: Item {
            GlassPanel {
                anchors.fill: parent
                level: GlassPanel.Card
                radius: Theme.radius.option
                glinted: false
                hovered: choice.hovered
            }

            FocusRing {
                visible: choice.visualFocus
                baseRadius: Theme.radius.option
            }
        }

        SelectRing {
            visible: choice.hovered
            baseRadius: Theme.radius.option
            thickness: Theme.size.strokeBold
            ink: Theme.colors.strokeStrong
        }

        contentItem: Item {
            Column {
                id: choiceColumn

                x: Theme.space.lg
                y: Theme.space.lg
                width: parent.width - 2 * Theme.space.lg
                spacing: Theme.space.sm

                Tile {
                    large: true
                    iconName: choice.iconName
                }

                Text {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: choice.text
                    color: Theme.colors.textPrimary
                    font: Theme.type.labelLarge.font
                }

                Text {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: choice.note
                    wrapMode: Text.Wrap
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }
            }
        }
    }

    Dialog {
        id: closeWindowDialog

        property bool quitChosen: false

        function choose(keep: bool) {
            closeWindowDialog.quitChosen = !keep
            if (closeRemember.checked)
                DeviceManager.rememberCloseChoice(keep ? "keepRunning" : "quit")
            closeWindowDialog.close()
            if (keep)
                root.keepInTray()
            else
                root.quitGameScrcpy()
        }

        objectName: "closeWindowDialog"
        implicitWidth: Theme.size.closeDialogWidth
        iconName: "power"
        tone: "slate"
        title: qsTr("Close the main window")
        subtitle: [DeviceManager.mirroringCount > 0 ? qsTr("%n phone(s) mirroring", "", DeviceManager.mirroringCount) : "",
                   DeviceManager.taskRuns.length > 0 ? qsTr("%n task(s) running", "", DeviceManager.taskRuns.length) : ""]
                  .filter(part => part !== "").join(" · ")
        acceptText: ""
        rejectText: qsTr("Cancel")

        Column {
            width: parent.width
            spacing: Theme.space.md + Theme.space.xxs

            Row {
                width: parent.width
                spacing: Theme.space.md

                CloseChoice {
                    objectName: "closeQuits"
                    width: (parent.width - parent.spacing) / 2
                    iconName: "power"
                    text: qsTr("Quit GameScrcpy")
                    note: qsTr("Stops mirroring and tasks")
                    onClicked: closeWindowDialog.choose(false)
                }

                CloseChoice {
                    objectName: "closeToTray"
                    width: (parent.width - parent.spacing) / 2
                    iconName: "tray"
                    text: qsTr("Minimize to the tray")
                    note: qsTr("Keeps running in the background")
                    onClicked: closeWindowDialog.choose(true)
                }
            }

            Checkbox {
                id: closeRemember

                objectName: "rememberCloseChoice"
                text: qsTr("Remember my choice")
                onToggled: on => checkState = on ? Qt.Checked : Qt.Unchecked
            }
        }
    }

    Dialog {
        id: updateDialog

        readonly property var offer: Notifications.pendingUpdate
        readonly property var changes: (updateDialog.offer.note ?? "").split("\n").map(line => line.trim())
                                                                      .filter(line => line !== "")

        objectName: "appUpdateDialog"
        implicitWidth: Theme.size.updateDialogWidth
        iconName: "down"
        tone: "azure"
        title: qsTr("Version %1").arg(updateDialog.offer.version ?? "")
        subtitle: qsTr("You have %1").arg(AppInfo.version)
        acceptText: qsTr("Download")
        rejectText: qsTr("Later")
        alternativeText: qsTr("Release notes")
        alternativeIcon: "ext"
        alternativeCloses: false
        onAccepted: {
            AppUpdates.download(updateDialog.offer.url ?? "")
            Notifications.dismissUpdate()
        }
        onRejected: Notifications.dismissUpdate()
        onAlternativeChosen: Qt.openUrlExternally(updateDialog.offer.url ?? "")

        Column {
            width: parent.width
            spacing: Theme.space.xs + Theme.space.xxs

            Repeater {
                model: updateDialog.changes

                delegate: Row {
                    id: changeRow

                    required property string modelData

                    spacing: Theme.space.sm

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: "check"
                        color: Theme.colors.successText
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: (changeRow.parent?.width ?? 0) - Theme.size.icon - Theme.space.sm
                        textFormat: Text.PlainText
                        text: changeRow.modelData
                        wrapMode: Text.Wrap
                        color: Theme.colors.textPrimary
                        font: Theme.type.text13.font
                    }
                }
            }
        }
    }

    Connections {
        target: Notifications

        function onPendingUpdateChanged() {
            if ((Notifications.pendingUpdate.version ?? "") !== "" && !updateDialog.visible
                    && DeviceManager.mirroringCount === 0)
                updateDialog.open()
        }
    }

    DisclaimerDialog {
        id: disclaimerDialog

        store: AppSettings
        onQuitRequested: root.quitGameScrcpy()
        onAccepted: {
            if (root.guideAfterDisclaimer) {
                root.guideAfterDisclaimer = false
                Qt.callLater(setupGuide.show, 1, "", "")
            } else if (!AppSettings.setupGuideShown) {
                Qt.callLater(setupGuide.show, 0, "", "")
            } else if (AppSettings.sponsorMilestone > 0) {
                Qt.callLater(sponsorDialog.ask, AppSettings.sponsorMilestone)
            }
        }
    }

    GuideOverlay {
        id: setupGuide

        holdAfterWelcome: !AppSettings.disclaimerShown
        onWelcomeAccepted: root.guideAfterDisclaimer = true
        onClosed: {
            if (!AppSettings.disclaimerShown)
                Qt.callLater(disclaimerDialog.maybeOpen)
        }
    }

    SponsorDialog {
        id: sponsorDialog
    }

    Dialog {
        id: rebootDialog

        property string targetSerial
        property string targetName
        property int mode: 0

        objectName: "rebootDialog"
        iconName: "power"
        tone: "danger"
        title: rebootDialog.mode === 0 ? qsTr("Restart %1?").arg(targetName)
               : rebootDialog.mode === 1 ? qsTr("Restart %1 into recovery?").arg(targetName)
                                         : qsTr("Restart %1 into the bootloader?").arg(targetName)
        subtitle: rebootDialog.targetName
        acceptText: qsTr("Restart")
        danger: true

        Text {
            width: rebootDialog.availableWidth
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: rebootDialog.mode === 0 ? qsTr("The phone will restart; the picture stops until it is back.")
                  : rebootDialog.mode === 1
                    ? qsTr("The phone will restart into recovery; the picture stops until it is back on adb.")
                    : qsTr("The phone will restart into the bootloader; the picture stops until it is back on adb.")
            color: Theme.colors.textSecondary
            font: Theme.type.body.font
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.type.body.lineHeight
        }

        onAccepted: DeviceManager.reboot(rebootDialog.targetSerial, rebootDialog.mode)
    }

    InstallDialog {
        id: installDialog
    }

    BundleDialog {
        id: bundleDialog
    }

    RecordingDialog {
        id: recordingDialog

        objectName: "recordingDialog"
        onNotified: message => root.notify(message, "bad")
    }

    ExtensionCompatibilityDialog {
        id: extensionsNotice

        onCheckRequested: {
            rail.currentIndex = 3
            ExtensionUpdates.check()
        }
        onExtensionsRequested: rail.currentIndex = 3
        onDownloadRequested: Qt.openUrlExternally(AppInfo.releasesUrl)
    }

    McpPrompts {
        id: mcpPrompts

        onAttentionWanted: question => root.attend(qsTr("An AI connection is waiting for you"), question)
    }

    HardwarePicker {
        onAttentionWanted: question => root.attend(qsTr("A device permission is waiting for you"), question)
    }

    TrayMenuWindow {
        id: trayMenu
    }

    FilePrompts {
        onAttentionWanted: question => root.attend(qsTr("A file or folder request is waiting for you"), question)
    }

    Toast {
        id: toast
    }

    Toast {
        id: linkToast

        objectName: "linkDownload"
        iconName: "down"
        text: ExtensionLinks.progress >= 0
              ? qsTr("Downloading an extension from %1 · %2%").arg(ExtensionLinks.source)
                                                              .arg(Math.round(ExtensionLinks.progress * 100))
              : qsTr("Downloading an extension from %1…").arg(ExtensionLinks.source)
        actionText: qsTr("Cancel")
        actionDuration: 0
        onActionTriggered: ExtensionLinks.cancel()
    }

    Toast {
        id: budgetToast

        property string extensionId

        iconName: "gauge"
        actionText: qsTr("Turn off")
        onActionTriggered: ExtensionHost.enable(budgetToast.extensionId, false)
    }

    Toast {
        id: undoToast

        property string undoId
        property bool acted: false

        objectName: "undoNotice"
        iconName: "undo"
        actionText: qsTr("Undo")
        actionDuration: Theme.motion.undoStay
        onActionTriggered: {
            undoToast.acted = true
            const problem = UndoActions.undo(undoToast.undoId)
            if (problem !== "")
                root.notify(problem, "bad")
        }
        onClosed: {
            if (!undoToast.acted && undoToast.undoId !== "")
                UndoActions.dismiss(undoToast.undoId)
            undoToast.undoId = ""
        }
    }

    Connections {
        target: UndoActions

        function onLatestChanged() {
            const latest = UndoActions.latest
            if ((latest.id ?? "") === "" || latest.id === undoToast.undoId)
                return
            undoToast.acted = false
            undoToast.undoId = latest.id
            undoToast.iconName = ["delete", "clear-task-history", "remove-extension"].includes(latest.kind) ? "trash" : "reset"
            undoToast.text = latest.text ?? ""
            undoToast.open()
        }
    }

    Toast {
        id: crashToast

        objectName: "crashNotice"
        tone: "warn"
        iconName: "alert"
        closable: true
        text: qsTr("GameScrcpy closed unexpectedly last time.")
        actionText: qsTr("Export diagnostics…")
        actionDuration: 0
        onActionTriggered: root.exportDiagnostics()
        onClosed: CrashReport.acknowledge()
    }

    FileDialog {
        id: diagnosticsDialog

        title: qsTr("Export diagnostics")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "zip"
        nameFilters: [qsTr("Zip archives (*.zip)")]
        onAccepted: {
            DialogFolders.remember(diagnosticsDialog, "diagnostics")
            DiagnosticsBundle.exportTo(diagnosticsDialog.selectedFile.toString())
        }
    }

    Component {
        id: assistantWindowMaker

        AiWindow {}
    }

    AiCorner {
        id: hubAi

        objectName: "hubAiCorner"
        window: "main"
        context: ({
            page: pageHost.current === helpPage ? "help"
                : pageHost.current === extensionPage ? "extension " + extensionPage.entryId
                : root.pageNames[rail.currentIndex] ?? ""
        })
    }

    TourOverlay {
        id: extensionTour

        property var entry: null

        anchors.left: rail.left
        anchors.right: parent.right
        anchors.top: titleBarItem.bottom
        anchors.bottom: parent.bottom
        objectName: "extensionTour"
        tourKey: extensionTour.entry !== null ? extensionTour.entry.key : ""
        settings: AppSettings
        steps: extensionTour.entry !== null ? extensionTour.entry.steps.map(step => root.tourStep(step)) : []
        onEnded: Qt.callLater(root.playWaitingTour)
    }

    TourScript {
        id: welcomeTourScript
    }

    TourOverlay {
        id: welcomeTour

        anchors.left: rail.left
        anchors.right: parent.right
        anchors.top: titleBarItem.bottom
        anchors.bottom: parent.bottom
        objectName: "welcomeTour"
        wholeApp: true
        tourKey: "welcome"
        settings: AppSettings
        steps: root.welcomeSteps()
        startWhen: AppSettings.welcomeTourDue && AppSettings.disclaimerShown && AppSettings.setupGuideShown
        onPageWanted: index => root.showTourPage(index)
    }

    Connections {
        target: AppSettings

        function onToursQuietChanged() {
            Qt.callLater(root.playWaitingTour)
        }
    }

    Connections {
        target: ModalStack

        function onLayersChanged() {
            root.maybeShowExtensionsNotice()
        }
    }

    Component.onCompleted: {
        chrome.attach()
        const maximized = AppSettings.placeWindow(root)
        if (DeviceManager.startsInTray)
            root.greetingDue = true
        else if (maximized)
            root.showMaximized()
        else
            root.visible = true
        if (!root.greetingDue)
            root.greet()
        if (root.screenId !== "")
            Qt.callLater(root.stageScreen)
    }

    Connections {
        target: DeviceManager
        enabled: root.screenId !== "" && !MirrorRequests.screenAnnounced

        function onMirrorsChanged() {
            Qt.callLater(root.stageScreen)
        }

        function onSetupChanged() {
            Qt.callLater(root.stageScreen)
        }

        function onCountsChanged() {
            Qt.callLater(root.stageScreen)
        }
    }

    Connections {
        target: McpServer
        enabled: root.screenStaged && !MirrorRequests.screenAnnounced

        function onApprovalChanged() {
            Qt.callLater(root.settleScreen)
        }

        function onConfirmationChanged() {
            Qt.callLater(root.settleScreen)
        }
    }

    Connections {
        target: ExtensionHost
        enabled: root.screenStaged && !MirrorRequests.screenAnnounced

        function onExtensionsChanged() {
            Qt.callLater(root.settleScreen)
        }
    }
}
