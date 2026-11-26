import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Window {
    id: root

    width: 1180
    height: 760
    minimumWidth: 880
    minimumHeight: 560
    visible: false
    title: qsTr("GameScrcpy")
    color: Theme.glass.base

    AmbientBackdrop {
        id: ambience

        readonly property Backdrop origin: Backdrops.forWindow(root)

        objectName: "mainAmbience"
        z: -1
        anchors.fill: parent
        kind: origin !== null ? origin.kind : "studio"
        source: origin !== null ? origin.url : ""
        screenRect: origin !== null ? origin.monitor : Qt.rect(0, 0, 0, 0)
        brightest: origin !== null ? origin.brightness : -1
    }

    property bool wasMaximized: false
    property bool extensionsNoticeWanted: false
    property AiWindow assistantWindow: null
    readonly property bool narrow: root.width < Theme.size.narrowWindow
    readonly property int updateCount: Object.values(ExtensionUpdates.states)
                                             .filter(state => (state?.version ?? "") !== "").length
    readonly property var pageNames: ["devices", "profiles", "tasks", "extensions", "settings"]
    readonly property var extensionPages: ExtensionPanels.panels.filter(entry => entry.where === "page")

    onVisibilityChanged: {
        if (visibility === Window.Maximized || visibility === Window.Windowed)
            wasMaximized = visibility === Window.Maximized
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
        const pages = helpPage.parent.children
        for (let i = 0; i < pages.length; ++i) {
            if (pages[i] === helpPage) {
                rail.currentIndex = i
                break
            }
        }
        (helpPage.ensure() as HelpPage).open(topic)
    }

    function showExtensionPage(entry: var) {
        extensionPage.entryId = entry.id
        const pages = extensionPage.parent.children
        for (let i = 0; i < pages.length; ++i) {
            if (pages[i] === extensionPage) {
                rail.currentIndex = i
                break
            }
        }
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
        }
        rail.currentIndex = index
    }

    function tourNames(): var {
        const list = []
        for (let index = 0; index < welcomeTour.chapters.length; ++index)
            list.push({ key: "welcome:" + index, name: welcomeTour.chapters[index].name })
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

        function onTasksPageWanted(task: string) {
            Commands.trigger("hub.tasks")
            if (task !== "")
                (tasksPage.ensure() as TasksPage).chosen = task
        }

        function onExtensionStopped(name: string) {
            root.notify(qsTr("%1 stopped working three times within a minute and was turned off").arg(name), "bad")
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
            SettingsCatalog.enterGlobal()
            const settings = settingsPage.ensure() as SettingsPage
            rail.currentIndex = 4
            settings.open("assistant")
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
            } else {
                const index = root.pageNames.indexOf(page)
                if (index < 0)
                    return
                if (page === "settings") {
                    SettingsCatalog.enterGlobal()
                    const settings = settingsPage.ensure() as SettingsPage
                    rail.currentIndex = index
                    if (section !== "")
                        settings.open(section)
                } else {
                    rail.currentIndex = index
                }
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
                about.open()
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
                Qt.callLater(() => tourMenu.openAt(helpItem))
                break
            case "app.commandPalette":
                commandPalette.open()
                break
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

    Connections {
        target: DeviceManager

        function onRebootRequested(serial: string, name: string, mode: int) {
            rebootDialog.targetSerial = serial
            rebootDialog.targetName = name
            rebootDialog.mode = mode
            rebootDialog.open()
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

            anchors.centerIn: parent
            compact: root.narrow
            opacity: commandPalette.visible ? 0 : 1
            width: compact ? implicitWidth : Math.max(Math.min(Theme.size.titleSearchWidth, parent.width),
                                                      Math.min(Theme.size.titleSearchMin, parent.width))
            onClicked: commandPalette.open()
            Component.onCompleted: chrome.setHitTestVisible(searchField, true)
        }
    }

    NavRail {
        id: rail

        anchors.left: parent.left
        anchors.top: titleBarItem.bottom
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.glass.islandGap
        width: implicitWidth
        compact: root.narrow
        model: [
            { text: qsTr("Devices"), icon: "smartphone" },
            { text: qsTr("Profiles"), icon: "layers" },
            { text: qsTr("Tasks"), icon: "bot", dot: DeviceManager.taskRuns.length > 0 },
            { text: qsTr("Extensions"), icon: "puzzle", badge: root.updateCount > 0 ? String(root.updateCount) : "" },
            { text: qsTr("Settings"), icon: "settings-2", bottom: true }
        ]
        onActivated: index => {
            rail.currentIndex = index
            if (index === 4)
                SettingsCatalog.enterGlobal()
        }

        UiNavSection {
            id: extensionNav

            pages: root.extensionPages
            currentId: extensionPage.entryId
            active: pageHost.current === extensionPage
            maximumHeight: rail.availableHeight - rail.model.length * (Theme.size.navItemHeight + Theme.space.xs)
                           - helpItem.height - Theme.space.xl
            onPicked: entry => root.showExtensionPage(entry)
        }

        NavItem {
            id: helpItem

            text: qsTr("Help")
            iconName: "circle-help"
            compact: root.narrow
            current: pageHost.current === helpPage
            onClicked: helpMenu.open()

            Menu {
                id: helpMenu

                x: helpItem.width + Theme.space.xs
                y: helpItem.height - height

                CommandMenuItem { commandState: helpCommand }
                CommandMenuItem { commandState: guideCommand }
                CommandMenuItem { commandState: aboutCommand }
                CommandMenuItem { commandState: sponsorCommand }
            }

            TourMenu {
                id: tourMenu

                x: helpItem.width + Theme.space.xs
                y: helpItem.height - height
                extensionTours: ExtensionHost.tours
                chapters: root.tourNames()
                seen: {
                    const marks = {}
                    for (const entry of HelpLibrary.tourDirectory)
                        marks[entry.key] = entry.seen === true
                    return marks
                }
                onChosen: key => root.replayTour(key)
            }
        }
    }

    CommandState {
        id: helpCommand

        command: "app.help"
    }

    CommandState {
        id: guideCommand

        command: "app.guide"
    }

    CommandState {
        id: aboutCommand

        command: "app.about"
    }

    CommandState {
        id: sponsorCommand

        command: "app.sponsor"
    }

    ContentPanel {
        id: panel

        anchors.left: rail.right
        anchors.top: titleBarItem.bottom
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: Theme.glass.islandGap
        anchors.bottomMargin: Theme.glass.islandGap

        SettingsSaveBar {
            id: settingsSaveBar

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Theme.space.lg
        }

        BisectBar {
            id: bisectBar

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: settingsSaveBar.visible ? settingsSaveBar.bottom : parent.top
            anchors.margins: Theme.space.lg
        }

        PageHost {
            id: pageHost

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.top: bisectBar.visible ? bisectBar.bottom
                        : settingsSaveBar.visible ? settingsSaveBar.bottom : parent.top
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
                    TasksPage {}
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
            }

            LazyPage {
                id: helpPage

                page: Component {
                    HelpPage {}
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
        enabled: rail.currentIndex !== 0 || devicesPage.filesSerial === ""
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

        Rectangle {
            anchors.fill: parent
            visible: packageDrop.containsDrag
            topLeftRadius: Theme.radius.xl
            color: Theme.colors.bgFrosted
            border.width: Theme.size.focusRing
            border.color: Theme.colors.accentLine

            Column {
                anchors.centerIn: parent
                spacing: Theme.space.lg

                Icon {
                    anchors.horizontalCenter: parent.horizontalCenter
                    name: packageDrop.profiles ? "keyboard" : "puzzle"
                    size: Theme.size.iconHero
                    color: Theme.colors.accentText
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    textFormat: Text.PlainText
                    text: packageDrop.profiles ? qsTr("Drop to import the profile") : qsTr("Drop to install the extension")
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.subtitle.size
                    font.weight: Theme.type.subtitle.weight
                }
            }
        }
    }

    CommandPalette {
        id: commandPalette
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
        iconName: "power"
        title: qsTr("Close the main window")
        subtitle: [DeviceManager.mirroringCount > 0 ? qsTr("%n phone(s) mirroring", "", DeviceManager.mirroringCount) : "",
                   DeviceManager.taskRuns.length > 0 ? qsTr("%n task(s) running", "", DeviceManager.taskRuns.length) : ""]
                  .filter(part => part !== "").join(" · ")
        acceptText: ""
        rejectText: qsTr("Cancel")

        Column {
            width: parent.width
            spacing: Theme.space.md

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

    component CloseChoice: T.AbstractButton {
        id: choice

        property string iconName
        property string note

        implicitHeight: choiceColumn.implicitHeight + 2 * Theme.space.md
        hoverEnabled: true
        Accessible.name: choice.text
        Accessible.description: choice.note

        background: GlassPanel {
            level: GlassPanel.Card
            radius: Theme.radius.lg
            hovered: choice.hovered

            FocusRing {
                visible: choice.visualFocus
                baseRadius: Theme.radius.lg
            }
        }

        contentItem: Item {
            Column {
                id: choiceColumn

                x: Theme.space.md
                y: Theme.space.md
                width: parent.width - 2 * Theme.space.md
                spacing: Theme.space.sm

                Tile {
                    iconName: choice.iconName
                }

                Text {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: choice.text
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.label.size
                    font.weight: Font.DemiBold
                }

                Text {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: choice.note
                    wrapMode: Text.Wrap
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                }
            }
        }
    }

    Dialog {
        id: updateDialog

        readonly property var offer: Notifications.pendingUpdate

        objectName: "appUpdateDialog"
        iconName: "download"
        tone: "orange"
        title: qsTr("GameScrcpy %1 is out").arg(updateDialog.offer.version ?? "")
        subtitle: qsTr("You have %1").arg(AppInfo.version)
        acceptText: qsTr("Download")
        rejectText: qsTr("Later")
        alternativeText: qsTr("Skip this version")
        onAccepted: {
            AppUpdates.download(updateDialog.offer.url ?? "")
            Notifications.dismissUpdate()
        }
        onRejected: Notifications.dismissUpdate()
        onAlternativeChosen: {
            AppUpdates.skip(updateDialog.offer.version ?? "")
            Notifications.dismissUpdate()
        }

        Text {
            width: updateDialog.availableWidth
            visible: text !== ""
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: updateDialog.offer.note ?? ""
            color: Theme.colors.textSecondary
            font.pixelSize: Theme.type.body.size
        }
    }

    Connections {
        target: Notifications

        function onPendingUpdateChanged() {
            if ((Notifications.pendingUpdate.version ?? "") !== "" && !updateDialog.visible)
                updateDialog.open()
        }
    }

    Dialog {
        id: about

        title: qsTr("About GameScrcpy")
        acceptText: qsTr("Close")
        rejectText: ""
        alternativeText: qsTr("Sponsor")
        onAlternativeChosen: Qt.openUrlExternally(AppInfo.sponsorUrl)

        Column {
            width: parent.width
            spacing: Theme.space.sm

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: qsTr("Version %1 · %2").arg(AppInfo.version).arg(AppInfo.revision)
                color: Theme.colors.textPrimary
                font.pixelSize: Theme.type.body.size
            }

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: qsTr("Android mirroring, key mapping and automation for Windows. Open source under the Apache License 2.0.")
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.body.size
                wrapMode: Text.Wrap
            }

            Row {
                spacing: Theme.space.sm

                Button {
                    objectName: "aboutAuthor"
                    tone: "ghost"
                    text: qsTr("Author on Bilibili")
                    onClicked: Qt.openUrlExternally(AppInfo.authorUrl)
                }

                Button {
                    objectName: "aboutTerms"
                    tone: "ghost"
                    text: qsTr("Terms of use")
                    onClicked: {
                        about.close()
                        Commands.trigger("app.help", "disclaimer")
                    }
                }
            }
        }
    }

    DisclaimerDialog {
        id: disclaimerDialog

        store: AppSettings
        onQuitRequested: root.quitGameScrcpy()
        onAccepted: {
            if (!AppSettings.setupGuideShown)
                Qt.callLater(setupGuide.show, 0, "", "")
            else if (AppSettings.sponsorMilestone > 0)
                Qt.callLater(sponsorDialog.ask, AppSettings.sponsorMilestone)
        }
    }

    GuideOverlay {
        id: setupGuide
    }

    SponsorDialog {
        id: sponsorDialog
    }

    Dialog {
        id: rebootDialog

        objectName: "rebootDialog"
        property string targetSerial
        property string targetName
        property int mode: 0
        title: rebootDialog.mode === 0 ? qsTr("Restart %1?").arg(targetName)
               : rebootDialog.mode === 1 ? qsTr("Restart %1 into recovery?").arg(targetName)
                                         : qsTr("Restart %1 into the bootloader?").arg(targetName)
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
            font.pixelSize: Theme.type.body.size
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
    }

    McpPrompts {
        onAttentionWanted: question => root.attend(qsTr("An AI connection is waiting for you"), question)
    }

    HardwarePicker {
        onAttentionWanted: question => root.attend(qsTr("A device permission is waiting for you"), question)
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
        y: parent ? parent.height - height - Theme.space.xxl - (toast.visible ? toast.height + Theme.space.sm : 0) : 0
        tone: "info"
        text: ExtensionLinks.progress >= 0
              ? qsTr("Downloading an extension from %1 · %2%").arg(ExtensionLinks.source)
                                                              .arg(Math.round(ExtensionLinks.progress * 100))
              : qsTr("Downloading an extension from %1…").arg(ExtensionLinks.source)
        actionText: qsTr("Cancel")
        onActionTriggered: ExtensionLinks.cancel()
    }

    Toast {
        id: budgetToast

        property string extensionId

        y: parent ? parent.height - height - Theme.space.xxl - (toast.visible ? toast.height + Theme.space.sm : 0) : 0
        actionText: qsTr("Turn off")
        onActionTriggered: ExtensionHost.enable(budgetToast.extensionId, false)
    }

    Toast {
        id: undoToast

        property string undoId
        property bool acted: false

        objectName: "undoNotice"
        y: parent ? parent.height - height - Theme.space.xxl - (toast.visible ? toast.height + Theme.space.sm : 0) : 0
        tone: "info"
        capsule: true
        iconName: "undo-2"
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
            undoToast.text = latest.text ?? ""
            undoToast.open()
        }
    }

    Toast {
        id: crashToast

        objectName: "crashNotice"
        y: parent ? parent.height - height - Theme.space.xxl - (toast.visible ? toast.height + Theme.space.sm : 0) : 0
        tone: "warn"
        text: qsTr("GameScrcpy closed unexpectedly last time.")
        actionText: qsTr("Export diagnostics…")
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
        target: ExtensionHost

        function onExtensionsChanged() {
            Qt.callLater(root.playWaitingTour)
        }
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
        if (AppSettings.placeWindow(root))
            root.showMaximized()
        else
            root.visible = true
        if (!AppSettings.disclaimerShown)
            Qt.callLater(disclaimerDialog.maybeOpen)
        else if (!AppSettings.setupGuideShown)
            Qt.callLater(setupGuide.show, 0, "", "")
        else if (AppSettings.sponsorMilestone > 0)
            Qt.callLater(sponsorDialog.ask, AppSettings.sponsorMilestone)
        if (CrashReport.pending)
            crashToast.open()
        Qt.callLater(root.playWaitingTour)
    }
}
