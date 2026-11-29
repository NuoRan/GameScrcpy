pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: overlay

    required property string serial
    property real framesPerSecond: -1
    property real latencyMs: -1
    property string transport: ""
    property string statusProblem: ""
    property string extensionNotice: ""
    property bool watchOnly: false
    property string watchOnlyReason: ""
    readonly property string capsuleProblem: statusProblem !== "" ? statusProblem
                                          : watchOnly ? qsTr("Watch only, no control")
                                          : extensionNotice
    property real volume: 1
    property bool fullScreen: false
    property bool mini: false
    property bool noPicture: false
    property int controlTurn: 0
    property bool captureCard: false
    property bool manualCrop: false
    property bool cropEditing: false
    property rect cropBox: Qt.rect(0, 0, 1, 1)
    property bool toolbarPinned: false
    property bool titleFixed: true
    readonly property int fixedTitleHeight: titleBarItem.titleHeight
    property int reservedTop: 0
    readonly property string toolbarMode: AppSettings.values["display.toolbar"]
    readonly property bool cameraGlow: AppSettings.values["display.cameraGlow"]
    readonly property bool toolbarPopupOpen: floatingToolbar.menuOpen || capsuleMenu.visible
    readonly property bool popupOpen: toolbarPopupOpen || pictureMenu.menuOpen || startPanel.visible || aiCorner.open
                                      || scriptPrompt.visible || floatingToolbar.holdsFocus
    property bool closeChosen: false
    readonly property real captionsWidth: fullScreen ? 0 : titleBarItem.captionsWidth
    readonly property real titleStatusWidth: titleBarItem.menuButton.visible
                                             ? titleBarItem.menuButton.width + Theme.space.sm + Theme.space.xxs : 0
    readonly property int pinnedBarHeight: titleBarItem.titleHeight
    readonly property real capsuleRoom: overlay.width * Theme.size.capsuleShare
    readonly property real capsuleDrop: (Theme.size.capsule - Theme.size.capsuleButton) / 2 + Theme.size.capsuleDrop
    property bool keymap: true
    property bool cameraLocked: false
    property bool crosshair: false
    property bool textInput: false
    property string profileName
    property string profileKey
    property string profileId
    property string foregroundApp
    property string startOffer
    property bool desktopHint: false
    readonly property string startGame: internal.startOpened ? foregroundApp : startOffer
    readonly property bool startShown: (internal.startOpened || startOffer !== "") && !editing && !mini && !textInput
    property var keyHints: []
    property var actionWheel: ({})
    property var liveControls: []
    property var aimingControls: []
    property var latencyTest: ({})
    property var phoneStatus: ({})
    readonly property bool phoneStatusOn: phoneStatus.on === true
    property var recording: ({})
    readonly property bool recordingOn: recording.on === true
    property real recordingNow: 0
    readonly property string recordingText: qsTr("Recording %1").arg(overlay.clockText(overlay.recordingNow
                                                                                       - (recording.startedMs ?? 0)))
    readonly property string recordingNote: recording.sound === true ? qsTr("Picture · Sound · Operations")
                                                                     : qsTr("Picture · Operations")
    property ProfileEditor editor: null
    readonly property bool editing: editor !== null
    readonly property bool trying: editor !== null && editor.trying
    readonly property bool playing: !editing || trying
    readonly property int editingRadius: Theme.radius.pictureCard
    readonly property int editingTop: titleBarItem.titleHeight + Theme.size.workbenchBar
                                      + Theme.size.pictureCardInset
    readonly property int editingLeft: Theme.size.workbenchGap + Theme.size.pictureCardInset
                                       + (keymapItem !== null && keymapItem.libraryShown
                                          ? Theme.size.workbenchLeft + Theme.size.workbenchGap : 0)
    readonly property int editingRight: Theme.size.workbenchGap + Theme.size.pictureCardInset
                                        + (trying ? 0 : Theme.size.workbenchRight + Theme.size.workbenchGap)
    readonly property KeymapEditor keymapItem: keymapEditorLoader.item as KeymapEditor
    readonly property int editingBottom: Theme.size.workbenchGap + Theme.size.pictureCardInset
                                         + (keymapItem !== null ? keymapItem.toolsRoom
                                                                : Theme.size.canvasTools)
    readonly property var taskRuns: DeviceManager.taskRuns.filter(run => run.serial === overlay.serial)
    readonly property string taskText: taskRuns.length === 0 ? ""
                                       : taskRuns.length === 1 ? qsTr("Task: %1").arg(taskRuns[0].name)
                                                               : qsTr("%n task(s) running", "", taskRuns.length)
    readonly property int logicWidth: Theme.size.workbenchLeft + Theme.size.workbenchCenter + Theme.size.workbenchRight
                                      + 4 * Theme.size.workbenchGap
    readonly property int logicHeight: titleBarItem.titleHeight + Theme.size.workbenchBar
                                       + Theme.size.workbenchCenterHeight + Theme.size.workbenchBottom
                                       + 3 * Theme.size.workbenchGap
    property rect pictureRect
    property rect cardRect
    property Item pictureItem: null
    property bool firstRun: !AppSettings.mirrorToolbarHintShown
    readonly property string capsuleMode: AppSettings.values["display.statusCapsule"]
    readonly property bool capsuleShown: capsuleMode === "always"
                                         || (capsuleMode === "auto" && (capsuleProblem !== "" || capsuleFlash.running
                                                                        || recordingOn))
    readonly property bool hintsShown: keymap && !textInput && keyHints.length > 0
                                       && (hintsRevealed
                                           || (hintsForced >= 0 ? hintsForced === 1
                                                                : AppSettings.values["keymap.hints"] !== false))
    property int hintsForced: -1
    property real hintOpacityForced: -1
    property bool hintsRevealed: false
    property string syncRole
    property int syncTone: -1
    property int syncCount: 0
    property string syncLeader
    readonly property var syncHues: ["azure", "teal", "rose", "lime", "amber", "orange"].filter(
                                        hue => hue !== Theme.accentTone)
    readonly property string syncHue: syncRole !== "" && syncTone >= 0 && syncHues.length > 0
                                      ? syncHues[syncTone % syncHues.length] : ""
    property var companionQr: ({})
    readonly property var companionHintLook: ({ shown: overlay.hintsShown,
                                                faded: !keyHintLayer.introducing && !keyHintLayer.revealed,
                                                opacity: keyHintLayer.restingOpacity })
    property bool rightClaimed: false
    readonly property var extensionPanels: ExtensionPanels.panels.filter(entry => entry.device === overlay.serial)
    readonly property var sidePanels: overlay.extensionPanels.filter(entry => entry.where === "mirror")
    readonly property var statusWidgets: overlay.extensionPanels.filter(entry => entry.where === "status")
    readonly property string statusWidgetKeys: overlay.statusWidgets.map(entry => entry.key).join(" ")
    readonly property var extensionMenus: ExtensionPanels.menus.filter(group => group.device === overlay.serial
                                                                                && group.where === "menu")
    readonly property var toolbarButtons: overlay.extensionPanels.filter(entry => entry.where === "toolbar")
    readonly property var frameTaps: MediaFrames.taps.filter(entry => entry.device === overlay.serial)

    signal pictureFocusWanted()
    signal editingMetricsChanged()

    onEditingBottomChanged: editingMetricsChanged()
    onEditingLeftChanged: editingMetricsChanged()
    onEditingRightChanged: editingMetricsChanged()
    onEditingTopChanged: editingMetricsChanged()

    function openStart() {
        internal.startOpened = true
        internal.focusStart = true
    }

    function closeStart() {
        if (startOffer !== "" && startPanel.game === startOffer)
            DeviceManager.closeStart(serial, startOffer)
        internal.startOpened = false
    }

    function dismissTransient(): bool {
        if (overlay.toolbarPopupOpen) {
            for (const each of [keymapMenu, rotateMenu, turnMenu, captureTurnMenu, volumePanel, moreMenu, tasksMenu,
                                panelsMenu, widgetLibrary, toolbarPanel, capsuleMenu])
                each.close()
            return true
        }
        if (pictureMenu.menuOpen) {
            pictureMenu.close()
            return true
        }
        if (aiCorner.open) {
            aiCorner.open = false
            return true
        }
        if (scriptPrompt.request !== "") {
            scriptPrompt.dismiss()
            return true
        }
        if (tour.shown) {
            tour.skip()
            return true
        }
        if (startPanel.visible) {
            closeStart()
            return true
        }
        if (floatingToolbar.holdsFocus) {
            overlay.pictureFocusWanted()
            return true
        }
        return false
    }

    function importForStart(game: string, files: var, chosen: string) {
        if (files.length === 1 && Converters.importerFor("profile", files[0], chosen) !== "") {
            internal.convertGame = game
            internal.convertTicket = Converters.importProfiles(files, chosen)
            overlay.toast(qsTr("Converting %n file(s)…", "", files.length), "import")
            return
        }
        overlay.importStart(game, files, false)
    }

    function importStart(game: string, files: var, allowLogic: bool) {
        overlay.importDone(game, ProfileLibrary.importFiles(files, allowLogic))
    }

    function importDone(game: string, result: var) {
        if (result.failed.length > 0) {
            toast(qsTr("Could not import %1: %2").arg(result.failed[0].file).arg(result.failed[0].reason),
                  "triangle-alert")
            return
        }
        if (result.logic.length > 0) {
            logicImport.game = game
            logicImport.ask(result.logic)
            return
        }
        if (result.ids.length !== 1) {
            if (result.imported.length > 0)
                toast(qsTr("Imported %n profile(s)", "", result.imported.length), "check")
            return
        }
        const id = result.ids[0]
        const entry = ProfileLibrary.entries.find(each => each.id === id)
        if (entry !== undefined && entry.app === "" && game !== "")
            ProfileLibrary.setApp(id, game)
        DeviceManager.useProfile(serial, id)
        internal.startOpened = false
    }

    function prompt(request, shown) {
        internal.prompts.push({ request: request, shown: shown })
        overlay.nextPrompt()
    }

    function withdrawPrompt(request) {
        internal.prompts = internal.prompts.filter(waiting => waiting.request !== request)
        if (scriptPrompt.request === request) {
            scriptPrompt.request = ""
            scriptPrompt.close()
            overlay.nextPrompt()
        }
    }

    function nextPrompt() {
        if (scriptPrompt.request !== "" || internal.prompts.length === 0) {
            DeviceManager.setPrompting(overlay.serial, scriptPrompt.request !== "" || extensionSide.typing)
            return
        }
        const waiting = internal.prompts.shift()
        scriptPrompt.show(waiting.request, waiting.shown)
        DeviceManager.setPrompting(overlay.serial, true)
    }

    function draw(id, shown) {
        scriptDrawings.draw(id, shown)
    }

    function erase(id) {
        scriptDrawings.erase(id)
    }

    function clearDrawings() {
        scriptDrawings.clear()
    }

    function setOverlay(group, shapes) {
        scriptDrawings.setOverlay(group, shapes)
    }

    function setProgress(source, title, value) {
        scriptDrawings.setProgress(source, title, value)
    }

    function clearProgress(source) {
        scriptDrawings.clearProgress(source)
    }

    function toast(text, icon, action, secondAction) {
        if (notice.visible)
            notice.close()
        notice.iconName = icon ?? ""
        notice.keys = []
        notice.actionText = action ?? ""
        notice.secondActionText = secondAction ?? ""
        notice.show(text, "info")
    }

    function showRecording(info) {
        recordingDialog.show(info)
    }

    function clockText(milliseconds: real): string {
        const seconds = Math.max(0, Math.floor(milliseconds / 1000))
        const hours = Math.floor(seconds / 3600)
        const pad = value => (value < 10 ? "0" : "") + value
        return (hours > 0 ? hours + ":" : "") + pad(Math.floor(seconds / 60) % 60) + ":" + pad(seconds % 60)
    }

    readonly property var tierOf: ({
        pin: "tight"
    })
    readonly property var widgetSeparators: [widgetSeparatorA, widgetSeparatorB, widgetSeparatorC, widgetSeparatorD]
    readonly property var widgetButtons: [notificationsWidget, quickSettingsWidget, powerWidget, wakeWidget, muteWidget,
                                          screenshotWidget, screenshotCopyWidget, pixelPerfectWidget, miniWidget,
                                          latencyWidget, editKeymapWidget, hintsWidget, cameraLockWidget, appsWidget,
                                          filesWidget]
    readonly property var widgetCatalog: [
        { key: "notifications", group: "phone", icon: "shade", text: qsTr("Notifications") },
        { key: "quickSettings", group: "phone", icon: "quick", text: qsTr("Quick settings") },
        { key: "power", group: "phone", icon: "power", text: qsTr("Power") },
        { key: "screen", group: "phone", icon: "moon", text: qsTr("Screen off") },
        { key: "wake", group: "phone", icon: "sun", text: qsTr("Wake") },
        { key: "rotate", group: "phone", icon: "rotate", text: qsTr("Rotate") },
        { key: "mute", group: "phone", icon: "volx", text: qsTr("Mute") },
        { key: "back", group: "phone", icon: "back", text: qsTr("Back") },
        { key: "home", group: "phone", icon: "home", text: qsTr("Home") },
        { key: "appSwitch", group: "phone", icon: "recents", text: qsTr("Recent apps") },
        { key: "volume", group: "phone", icon: "vol", text: qsTr("Volume") },
        { key: "screenshot", group: "picture", icon: "camera", text: qsTr("Screenshot") },
        { key: "screenshotCopy", group: "picture", icon: "copy", text: qsTr("Copy screenshot") },
        { key: "record", group: "picture", icon: "record", text: qsTr("Record") },
        { key: "recordings", group: "picture", icon: "history", text: qsTr("Recordings") },
        { key: "pixelPerfect", group: "picture", icon: "max", text: qsTr("1:1 pixels") },
        { key: "fullScreen", group: "picture", icon: "full", text: qsTr("Full screen") },
        { key: "mini", group: "picture", icon: "pip", text: qsTr("Mini window") },
        { key: "diagnostics", group: "picture", icon: "activity", text: qsTr("Diagnostics") },
        { key: "latency", group: "picture", icon: "gauge", text: qsTr("Latency test") },
        { key: "profile", group: "tools", icon: "layers", text: qsTr("Profile switch") },
        { key: "editKeymap", group: "tools", icon: "pencil", text: qsTr("Edit keys") },
        { key: "keymap", group: "tools", icon: "eyeoff", text: qsTr("Turn keys off") },
        { key: "hints", group: "tools", icon: "keyboard", text: qsTr("Key hints") },
        { key: "cameraLock", group: "tools", icon: "lock", text: qsTr("Camera lock") },
        { key: "tasks", group: "tools", icon: "bot", text: qsTr("Tasks") },
        { key: "sync", group: "tools", icon: "sync", text: qsTr("Sync") },
        { key: "apps", group: "tools", icon: "apps", text: qsTr("Apps") },
        { key: "files", group: "tools", icon: "folder", text: qsTr("Files") },
        { key: "vision", group: "extensions", icon: "scan", text: qsTr("Image recognition") },
        { key: "assistant", group: "extensions", icon: "sparkles", text: qsTr("AI assistant") },
        { key: "panels", group: "extensions", icon: "puzzle", text: qsTr("Extension panels") }
    ]
    readonly property var widgetGroups: [
        { key: "phone", text: qsTr("Phone") },
        { key: "picture", text: qsTr("Picture") },
        { key: "tools", text: qsTr("Keys and tools") },
        { key: "extensions", text: qsTr("Extensions") }
    ]
    readonly property var defaultWidgets: ["profile", "back", "home", "appSwitch", "screenshot", "record", "volume",
                                           "cameraLock", "hints"]
    readonly property var keptOut: ["profile", "back", "home"]
    readonly property var widgets: {
        const stored = String(AppSettings.values["display.widgets"] ?? "").trim()
        if (stored === "")
            return overlay.defaultWidgets
        const known = overlay.widgetCatalog.map(entry => entry.key)
        const chosen = []
        for (const key of stored.split(" ")) {
            if (known.includes(key) && !chosen.includes(key))
                chosen.push(key)
        }
        return chosen
    }
    readonly property var collapsed: {
        const gap = floatingToolbar.gap
        const divider = moreSeparator.implicitWidth + gap
        let room = overlay.capsuleRoom - floatingToolbar.fixedWidth
        let previous = -1
        for (const key of overlay.widgets) {
            if (!overlay.keptOut.includes(key))
                continue
            const band = overlay.widgetBands[key] ?? 3
            room -= overlay.widgetWidth(key) + gap + (previous >= 0 && band !== previous ? divider : 0)
            previous = band
        }
        const out = []
        for (const key of overlay.widgets) {
            if (overlay.keptOut.includes(key))
                continue
            const band = overlay.widgetBands[key] ?? 3
            const need = overlay.widgetWidth(key) + gap + (previous >= 0 && band !== previous ? divider : 0)
            if (out.length > 0 || need > room) {
                out.push(key)
            } else {
                room -= need
                previous = band
            }
        }
        return out
    }
    readonly property real keptOutWidth: {
        const gap = floatingToolbar.gap
        const divider = moreSeparator.implicitWidth + gap
        let total = floatingToolbar.fixedWidth
        let previous = -1
        for (const key of overlay.widgets) {
            if (!overlay.keptOut.includes(key))
                continue
            const band = overlay.widgetBands[key] ?? 3
            for (const item of overlay.widgetItems(key))
                total += item.fullWidth !== undefined ? item.fullWidth : item.implicitWidth > 0 ? item.implicitWidth : item.width
            total += gap + (previous >= 0 && band !== previous ? divider : 0)
            previous = band
        }
        return total
    }

    function widgetItems(key: string): var {
        switch (key) {
        case "profile": return [keymapMenuButton]
        case "back": return [backButton]
        case "keymap": return [keymapButton]
        case "home": return [homeButton]
        case "appSwitch": return [appSwitchButton]
        case "rotate": return [rotateButton]
        case "screen": return [screenButton]
        case "volume": return [volumeButton]
        case "tasks": return [tasksButton]
        case "record": return [recordButton]
        case "recordings": return [recordingsButton]
        case "diagnostics": return [diagnosticsButton]
        case "fullScreen": return [fullScreenButton]
        case "sync": return [syncButton]
        case "vision": return [visionButton]
        case "assistant": return [assistantButton]
        case "panels": {
            const made = [extensionPanelsButton]
            for (let at = 0; at < extensionButtons.count; ++at) {
                const button = extensionButtons.itemAt(at)
                if (button !== null)
                    made.push(button)
            }
            return made
        }
        }
        const simple = widgetButtons.find(button => button.key === key)
        return simple !== undefined ? [simple] : []
    }

    function widgetWidth(key: string): real {
        let total = 0
        for (const item of overlay.widgetItems(key))
            total += item.implicitWidth > 0 ? item.implicitWidth : item.width
        return total
    }

    function widgetEntry(key: string): var {
        return overlay.widgetCatalog.find(entry => entry.key === key) ?? null
    }

    function widgetCollapsed(key: string): bool {
        return overlay.collapsed.includes(key)
    }

    function hiddenByTier(action: string, compact: bool, tight: bool): bool {
        if (overlay.widgetEntry(action) !== null)
            return !overlay.widgets.includes(action) || overlay.widgetCollapsed(action)
        const tier = overlay.tierOf[action] ?? "always"
        return (tier === "compact" && compact) || (tier === "tight" && tight)
    }

    function shownAt(action: string, compact: bool, tight: bool): bool {
        return !overlay.hiddenByTier(action, compact, tight)
    }

    function saveWidgets(keys: var) {
        const same = keys.length === overlay.defaultWidgets.length
                     && keys.every((key, at) => overlay.defaultWidgets[at] === key)
        AppSettings.setValue("display.widgets", same ? "" : keys.join(" "))
    }

    function addWidget(key: string) {
        if (!overlay.widgets.includes(key))
            overlay.saveWidgets(overlay.widgets.concat([key]))
    }

    function removeWidget(key: string) {
        overlay.saveWidgets(overlay.widgets.filter(each => each !== key))
    }

    function moveWidget(key: string, to: int) {
        const rest = overlay.widgets.filter(each => each !== key)
        rest.splice(Math.max(0, Math.min(to, rest.length)), 0, key)
        overlay.saveWidgets(rest)
    }

    function runWidget(key: string) {
        const simple = widgetButtons.find(button => button.key === key)
        if (simple !== undefined) {
            simple.commandState.trigger()
            return
        }
        const command = ({ keymap: keymapCommand, back: backCommand, home: homeCommand, appSwitch: appSwitchCommand,
                           screen: screenCommand, diagnostics: diagnosticsCommand, fullScreen: fullScreenCommand,
                           record: recordCommand })[key]
        if (command !== undefined)
            command.trigger()
        else if (key === "profile")
            keymapMenu.open()
        else if (key === "recordings")
            recordingsDialog.show(overlay.serial)
        else if (key === "sync")
            syncDialog.show()
        else if (key === "vision")
            visionButton.click()
        else if (key === "assistant")
            DeviceManager.showAssistant(overlay.serial)
        else
            moreMenu.open()
    }

    readonly property var widgetBands: ({
        profile: 0, back: 1, home: 1, appSwitch: 1, notifications: 1, quickSettings: 1, power: 1, screen: 1, wake: 1,
        rotate: 1, screenshot: 2, screenshotCopy: 2, record: 2, recordings: 2, pixelPerfect: 2, fullScreen: 2, mini: 2,
        diagnostics: 2, latency: 2
    })

    function arrangeWidgets() {
        const order = [syncCapsule, syncSeparator]
        let previous = -1
        let used = 0
        for (const key of overlay.widgets) {
            const band = overlay.widgetBands[key] ?? 3
            if (previous >= 0 && band !== previous && used < widgetSeparators.length) {
                widgetSeparators[used].before = key
                order.push(widgetSeparators[used])
                ++used
            }
            previous = band
            for (const item of overlay.widgetItems(key))
                order.push(item)
        }
        for (let at = used; at < widgetSeparators.length; ++at)
            widgetSeparators[at].before = ""
        order.push(moreSeparator)
        if (overlay.fullScreen && !overlay.widgets.includes("fullScreen"))
            order.push(fullScreenButton)
        if (!overlay.toolbarPinned)
            order.push(pinButton)
        order.push(moreButton)
        floatingToolbar.arrange(order)
    }

    onWidgetsChanged: Qt.callLater(overlay.arrangeWidgets)

    Connections {
        target: MirrorRequests

        function onWidgetLibraryWanted(serial: string) {
            if (serial !== overlay.serial || overlay.Window.window === null)
                return
            if (overlay.Window.window.visibility === Window.Minimized)
                overlay.Window.window.showNormal()
            overlay.Window.window.raise()
            overlay.Window.window.requestActivate()
            if (overlay.editing || overlay.mini)
                return
            floatingToolbar.reveal()
            widgetLibrary.open()
        }
    }

    property bool screenStaged: false
    readonly property bool screenWanted: !overlay.screenStaged && overlay.serial !== ""
                                         && MirrorRequests.screenSerial === overlay.serial
                                         && (overlay.pictureRect.width > 0 || overlay.noPicture)

    onScreenWantedChanged: {
        if (overlay.screenWanted)
            Qt.callLater(overlay.stageScreen)
    }

    function stageScreen() {
        if (overlay.screenStaged || MirrorRequests.screenAnnounced)
            return
        overlay.screenStaged = true
        const screen = MirrorRequests.screen
        floatingToolbar.reveal()
        if (screen === "M1.2") {
            widgetLibrary.open()
        } else if (screen === "M1.7") {
            volumePanel.openWithoutKeyboard()
        } else if (screen === "M1.8") {
            if (!hintsCommand.checked)
                hintsCommand.trigger()
            recordCommand.trigger()
            latencyCommand.trigger()
            if (MirrorRequests.words !== "")
                scriptPrompt.show("0", { kind: "confirm", question: MirrorRequests.words })
        } else if (screen === "M1.9") {
            keymapMenu.open()
        } else if (screen === "DL1.2") {
            recordingDialog.show(Recordings.describe(Recordings.location + "/" + MirrorRequests.words,
                                                     overlay.serial))
        } else if (screen === "DL1.3") {
            recordingsDialog.show(overlay.serial)
        }
        MirrorRequests.announceScreen(overlay, screen)
    }

    readonly property bool unsavedWanted: MirrorRequests.screen === "DL1.12" && overlay.keymapItem !== null
                                          && !MirrorRequests.screenAnnounced

    onUnsavedWantedChanged: {
        if (!overlay.unsavedWanted)
            return
        const rows = overlay.editor.keys
        if (rows.length > 0) {
            overlay.editor.select([rows[0].id])
            overlay.editor.moveSelection(0.03, 0)
        }
        overlay.confirmClose()
        MirrorRequests.announceScreen(overlay, "DL1.12")
    }

    function revealToolbar() {
        if (!editing)
            floatingToolbar.reveal()
    }

    function revealFromTitle() {
        if (!editing && !mini && !cameraLocked && !toolbarPinned && toolbarMode === "dwell")
            floatingToolbar.reveal()
    }

    function confirmClose() {
        closeEditing.open()
    }

    function closeRequested() {
        const choice = String(AppSettings.values["display.closeWhileEditing"])
        if (choice === "exitEditing") {
            DeviceManager.finishEditing(overlay.serial, true)
        } else if (choice === "closeWindow") {
            overlay.closeAnyway()
        } else {
            rememberClose.checkState = Qt.Unchecked
            closeChoice.closeWindowChosen = false
            closeChoice.open()
        }
    }

    function closeAnyway() {
        if (overlay.editor !== null && overlay.editor.dirty) {
            closeEditing.open()
            return
        }
        overlay.closeChosen = true
        overlay.closeWindow()
    }

    function closeWindow() {
        Window.window.close()
    }

    function toggleToolbar() {
        if (floatingToolbar.shown)
            floatingToolbar.conceal()
        else
            floatingToolbar.reveal()
    }

    function focusToolbar() {
        if (overlay.mini || overlay.editing)
            return
        if (!floatingToolbar.shown)
            floatingToolbar.reveal()
        if (!floatingToolbar.shown)
            return
        floatingToolbar.focusFirst(Qt.TabFocusReason)
    }

    onToolbarPinnedChanged: {
        if (toolbarPinned)
            floatingToolbar.reveal()
        Qt.callLater(overlay.arrangeWidgets)
    }

    onEditingChanged: {
        overlay.closeChosen = false
        if (overlay.editing)
            tour.cancel()
    }
    onFullScreenChanged: {
        if (fullScreen) {
            toast(qsTr("Exit full screen"), "")
            notice.keys = ["Esc"]
        }
        Qt.callLater(overlay.arrangeWidgets)
    }

    Shortcut {
        sequence: "Esc"
        context: Qt.WindowShortcut
        enabled: overlay.fullScreen && !overlay.editing && !overlay.textInput && !floatingToolbar.menuOpen
                 && !ModalStack.anyOpenIn(overlay.Window.window)
        onActivated: fullScreenCommand.trigger()
    }
    onForegroundAppChanged: internal.startOpened = false
    onStartShownChanged: {
        if (overlay.startShown)
            startPanel.open()
        else
            startPanel.close()
    }
    onTransportChanged: capsuleFlash.restart()
    onProfileNameChanged: capsuleFlash.restart()
    onCameraLockedChanged: capsuleFlash.restart()
    onStatusProblemChanged: capsuleFlash.restart()
    onStatusWidgetKeysChanged: capsuleFlash.restart()
    onExtensionNoticeChanged: capsuleFlash.restart()
    onFirstRunChanged: internal.hintFirstRun()
    onMiniChanged: {
        if (overlay.mini)
            tour.cancel()
    }
    Window.onWindowChanged: internal.attachChrome()
    Window.onVisibilityChanged: internal.hintFirstRun()
    Component.onCompleted: {
        internal.attachChrome()
        internal.hintFirstRun()
        overlay.arrangeWidgets()
        if (toolbarPinned)
            floatingToolbar.reveal()
        if (overlay.screenWanted)
            Qt.callLater(overlay.stageScreen)
    }

    QtObject {
        id: internal

        property bool hinted: false
        property bool chromeAttached: false
        property var prompts: []
        property bool startOpened: false
        property bool focusStart: false
        property int convertTicket: 0
        property string convertGame

        function hintFirstRun() {
            if (!overlay.firstRun || hinted || overlay.Window.visibility === Window.Hidden
                    || overlay.toolbarMode !== "dwell")
                return
            hinted = true
            overlay.toast(qsTr("Rest the pointer at the top to show the toolbar"), "info")
            AppSettings.markMirrorToolbarHintShown()
        }

        function attachChrome() {
            if (chromeAttached || overlay.Window.window === null)
                return
            chrome.window = overlay.Window.window
            chromeAttached = chrome.attach()
            if (chromeAttached) {
                chrome.setHitTestVisible(floatingToolbar, true)
                chrome.setHitTestVisible(titleBarItem.menuButton, true)
            }
        }
    }

    WindowChrome {
        id: chrome

        titleBar: titleBarItem
        minimizeButton: titleBarItem.minimizeButton
        maximizeButton: titleBarItem.maximizeButton
        closeButton: titleBarItem.closeButton
        darkMode: Theme.dark
    }

    Binding {
        target: overlay.Window.window
        property: "color"
        value: overlay.noPicture || overlay.editing ? Theme.glass.base : Theme.colors.videoBackdrop
        when: overlay.Window.window !== null
    }

    AmbientBackdrop {
        objectName: "mirrorAmbience"
        parent: overlay.Window.contentItem
        z: -1
        width: parent ? parent.width : 0
        height: parent ? parent.height : 0
        visible: overlay.editing || overlay.noPicture
        frostSource: true
    }

    FrostSource {
        item: overlay.pictureItem
    }

    Timer {
        id: capsuleFlash

        interval: Theme.motion.capsuleStay
    }

    Timer {
        objectName: "recordingClock"
        interval: 1000
        repeat: true // source-rule-allow R9: the recording clock shows the elapsed time
        triggeredOnStart: true
        running: overlay.recordingOn
        onTriggered: overlay.recordingNow = Date.now()
    }

    component DeviceCommand: CommandState {
        target: overlay.serial
    }

    component CapsuleChoice: MenuItem {
        required property string mode

        choice: true
        chosen: overlay.capsuleMode === mode
        onTriggered: AppSettings.setValue("display.statusCapsule", mode)
    }

    component CapsuleMenu: Menu {
        MenuLabel { text: qsTr("Status capsule") }
        CapsuleChoice { mode: "auto"; text: qsTr("Automatic") }
        CapsuleChoice { mode: "always"; text: qsTr("Always shown") }
        CapsuleChoice { mode: "hidden"; text: qsTr("Hidden") }
        MenuSeparator {}
        CommandMenuItem { commandState: diagnosticsCommand }
        CommandMenuItem { commandState: latencyCommand }
    }

    component TurnChoice: MenuItem {
        required property int turn

        objectName: "turnChoice"
        choice: true
        chosen: overlay.controlTurn === turn
        onTriggered: DeviceManager.setControlOrientation(overlay.serial, turn)
    }

    component WidgetButton: CommandButton {
        required property string key

        fallbackIcon: overlay.widgetEntry(key)?.icon ?? ""
        visible: overlay.shownAt(key, false, false)
    }

    component WidgetSeparator: ToolbarSeparator {
        property string before

        visible: before !== "" && overlay.shownAt(before, false, false)
    }

    component CommandButton: ToolbarButton {
        required property CommandState commandState
        property string fallbackIcon
        property string checkedIcon

        capsule: true
        iconName: {
            if (commandState.checked && checkedIcon !== "")
                return checkedIcon
            return fallbackIcon !== "" ? fallbackIcon : commandState.icon
        }
        text: commandState.title
        shortcut: commandState.shortcut
        enabled: commandState.enabled
        selected: commandState.checked
        onClicked: commandState.trigger()
    }

    component ProfileStep: T.AbstractButton {
        id: step

        required property CommandState commandState
        property string iconName

        anchors.verticalCenter: parent ? parent.verticalCenter : undefined
        implicitWidth: Theme.size.profileStep
        implicitHeight: Theme.size.profileStepHeight
        enabled: commandState.enabled
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        text: commandState.title
        Accessible.name: text
        onClicked: commandState.trigger()

        background: Rectangle {
            id: stepFace

            radius: Theme.radius.md
            color: "transparent"

            StateLayer {
                anchors.fill: parent
                radius: stepFace.radius
                hovered: step.hovered
                pressed: step.down
            }

            FocusRing {
                visible: step.visualFocus
                baseRadius: stepFace.radius
            }
        }

        contentItem: Item {
            Icon {
                anchors.centerIn: parent
                name: step.iconName
                color: step.enabled ? Theme.colors.textSecondary : Theme.colors.textDisabled
            }
        }

        Tooltip {
            y: step.height + Theme.space.sm
            text: step.commandState.title
            shortcut: step.commandState.shortcut
            wanted: step.hovered
        }
    }

    DeviceCommand { id: keymapCommand; command: "device.keymap" }
    DeviceCommand { id: hintsCommand; command: "device.keyHints" }
    DeviceCommand { id: backCommand; command: "device.back" }
    DeviceCommand { id: homeCommand; command: "device.home" }
    DeviceCommand { id: appSwitchCommand; command: "device.appSwitch" }
    DeviceCommand { id: followCommand; command: "device.orientation.follow" }
    DeviceCommand { id: portraitCommand; command: "device.orientation.portrait" }
    DeviceCommand { id: landscapeCommand; command: "device.orientation.landscape" }
    DeviceCommand { id: screenCommand; command: "device.screenOff" }
    DeviceCommand { id: muteState; command: "device.mute" }
    DeviceCommand { id: diagnosticsCommand; command: "device.diagnostics" }
    DeviceCommand { id: fullScreenCommand; command: "device.fullscreen" }
    DeviceCommand { id: miniCommand; command: "device.mini" }
    DeviceCommand { id: pixelPerfectCommand; command: "mirror.pixelPerfect" }
    DeviceCommand { id: latencyCommand; command: "device.measureLatency" }
    DeviceCommand { id: recordCommand; command: "mirror.record" }
    DeviceCommand { id: editKeymapCommand; command: "device.editKeymap" }
    DeviceCommand { id: settingsCommand; command: "device.settings" }
    DeviceCommand { id: disconnectCommand; command: "device.disconnect" }
    DeviceCommand { id: filesCommand; command: "device.files" }
    DeviceCommand { id: screenshotCommand; command: "device.screenshot" }
    DeviceCommand { id: screenshotCopyCommand; command: "device.screenshotCopy" }
    DeviceCommand { id: notificationsCommand; command: "device.notifications" }
    DeviceCommand { id: quickSettingsCommand; command: "device.quickSettings" }
    DeviceCommand { id: collapsePanelsCommand; command: "device.collapsePanels" }
    DeviceCommand { id: wakeCommand; command: "device.wake" }
    DeviceCommand { id: powerCommand; command: "device.power" }
    DeviceCommand { id: profilePreviousCommand; command: "device.profile.previous" }
    DeviceCommand { id: profileNextCommand; command: "device.profile.next" }
    DeviceCommand { id: cameraLockCommand; command: "device.cameraLock" }
    DeviceCommand { id: appsCommand; command: "device.apps" }
    CommandState { id: profilesCommand; command: "hub.profiles" }
    CommandState { id: tasksPageCommand; command: "hub.tasks" }

    Rectangle {
        objectName: "noPictureCanvas"
        visible: overlay.noPicture && overlay.pictureRect.width > 0 && overlay.pictureRect.height > 0
                 && !overlay.editing
        x: overlay.pictureRect.x
        y: overlay.pictureRect.y
        width: overlay.pictureRect.width
        height: overlay.pictureRect.height
        color: Theme.glass.noPicture

        Rectangle {
            id: noPictureCard

            anchors.centerIn: parent
            visible: !overlay.mini
            width: Math.min(Theme.size.noPictureWidth, parent.width - 2 * Theme.space.xl)
            height: Math.max(Theme.size.noPictureHeight, noPictureBody.implicitHeight + 2 * Theme.space.xl)
            radius: Theme.radius.noPicture
            color: Theme.glass.noPictureCard
            border.width: Theme.size.stroke
            border.color: Theme.glass.noPictureEdge

            Column {
                id: noPictureBody

                anchors.centerIn: parent
                width: parent.width - 2 * Theme.space.xl
                spacing: Theme.space.sm

                Icon {
                    anchors.horizontalCenter: parent.horizontalCenter
                    name: "phone"
                    color: Theme.colors.textSecondary
                }

                Text {
                    objectName: "noPictureTitle"
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(implicitWidth, parent.width)
                    horizontalAlignment: Text.AlignHCenter
                    textFormat: Text.PlainText
                    text: qsTr("No picture")
                    color: Theme.colors.textPrimary
                    font: Theme.type.label.font
                    wrapMode: Text.Wrap
                }

                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: Theme.space.xs

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("Some features are unavailable")
                        color: Theme.colors.textSecondary
                        font: Theme.type.cap.font
                    }

                    InfoButton {
                        id: noPictureInfo

                        objectName: "noPictureInfo"
                        anchors.verticalCenter: parent.verticalCenter
                        title: qsTr("No picture")
                        info: qsTr("Not available without a picture: %1")
                              .arg(DeviceManager.noPictureLimits(overlay.serial).join(qsTr(", ")))
                    }
                }

                Item {
                    visible: companionQrBlock.shown
                    width: parent.width
                    height: Theme.space.md
                }

                CompanionQrBlock {
                    id: companionQrBlock

                    width: parent.width
                    qr: overlay.companionQr
                }
            }
        }
    }

    Rectangle {
        id: desktopHintCard

        objectName: "desktopHint"
        visible: overlay.desktopHint && !overlay.mini && !overlay.editing
        x: Math.round(overlay.pictureRect.x + (overlay.pictureRect.width - width) / 2)
        y: Math.round(overlay.pictureRect.y + (overlay.pictureRect.height - height) / 2)
        width: Math.min(Theme.size.toastMaxWidth, overlay.width - 2 * Theme.space.xl)
        height: content.implicitHeight + 2 * Theme.space.lg
        radius: Theme.radius.xl
        color: Theme.glass.thick
        Accessible.role: Accessible.AlertMessage

        Shadows {
            z: -1
            anchors.fill: parent
            radius: desktopHintCard.radius
            specs: Theme.glass.floatShadow
        }

        Column {
            id: content

            anchors.centerIn: parent
            width: parent.width - 2 * Theme.space.lg
            spacing: Theme.space.md

            Text {
                objectName: "desktopHintText"
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                textFormat: Text.PlainText
                text: qsTr("This phone shows no desktop on an independent display. Start apps from the Apps page.")
                color: Theme.colors.textPrimary
                font: Theme.type.body.font
                wrapMode: Text.Wrap
            }

            Button {
                objectName: "desktopHintApps"
                anchors.horizontalCenter: parent.horizontalCenter
                small: true
                tone: "primary"
                text: qsTr("Open the Apps page")
                onClicked: Commands.trigger("device.appsHere", overlay.serial)
            }
        }
    }

    ScriptDrawings {
        id: scriptDrawings

        objectName: "scriptDrawings"
        anchors.fill: parent
        picture: overlay.pictureRect
        progressTop: floatingToolbar.y + floatingToolbar.height + Theme.size.toastBelowCapsule
        visible: !overlay.editing && !overlay.mini
    }

    KeyHintLayer {
        id: keyHintLayer

        anchors.fill: parent
        hints: overlay.keyHints
        live: overlay.liveControls
        aiming: overlay.aimingControls
        picture: overlay.pictureRect
        shown: overlay.hintsShown && !overlay.mini && overlay.playing && !floatingToolbar.menuOpen
        restingOpacity: overlay.hintOpacityForced >= 0 ? overlay.hintOpacityForced
                                                        : AppSettings.values["keymap.hintOpacity"] / 100
        revealed: overlay.hintsRevealed
        intro: AppSettings.values["keymap.hintIntro"] !== false
        introDuration: AppSettings.values["keymap.hintIntroMs"]
        introKey: overlay.profileKey
    }

    ActionWheelView {
        wheel: overlay.actionWheel
        picture: overlay.pictureRect
        enabled: false
    }

    EdgeGlow {
        anchors.fill: parent
        active: overlay.keymap && overlay.cameraLocked && !overlay.textInput && !overlay.mini && overlay.playing
                && overlay.cameraGlow
    }

    UiContextMenu {
        id: pictureMenu

        x: overlay.pictureRect.x
        y: overlay.pictureRect.y
        width: overlay.pictureRect.width
        height: overlay.pictureRect.height
        groups: overlay.extensionMenus
        enabled: overlay.extensionMenus.length > 0 && !overlay.rightClaimed && !overlay.cameraLocked
                 && !overlay.editing && !overlay.mini && !overlay.noPicture && !overlay.cropEditing
    }

    CaptureCropEditor {
        objectName: "captureCropEditor"
        anchors.fill: parent
        visible: overlay.cropEditing && !overlay.mini
        picture: overlay.pictureRect
        box: overlay.cropBox
        onApplied: area => DeviceManager.finishCaptureCrop(overlay.serial, true, area.x, area.y, area.width,
                                                           area.height)
        onCancelled: DeviceManager.finishCaptureCrop(overlay.serial, false, 0, 0, 0, 0)
        onAutomatic: DeviceManager.autoCaptureCrop(overlay.serial)
    }

    Item {
        id: crosshair

        objectName: "crosshair"
        readonly property int gap: Theme.space.xs
        readonly property int arm: Theme.space.sm
        readonly property int thickness: Theme.size.focusRing + 2 * Theme.size.stroke

        visible: overlay.crosshair && overlay.keymap && overlay.cameraLocked && !overlay.textInput && !overlay.mini
                 && overlay.playing
        width: 2 * (gap + arm) + thickness
        height: width
        x: Math.round(overlay.pictureRect.x + (overlay.pictureRect.width - width) / 2)
        y: Math.round(overlay.pictureRect.y + (overlay.pictureRect.height - height) / 2)

        Repeater {
            model: 4

            Rectangle {
                required property int index
                readonly property bool horizontal: index < 2

                width: horizontal ? crosshair.arm : crosshair.thickness
                height: horizontal ? crosshair.thickness : crosshair.arm
                x: horizontal ? (index === 0 ? 0 : crosshair.width - width) : (crosshair.width - width) / 2
                y: horizontal ? (crosshair.height - height) / 2 : (index === 2 ? 0 : crosshair.height - height)
                radius: Theme.size.stroke
                color: Theme.colors.keyHintText
                border.width: Theme.size.stroke
                border.color: Theme.colors.keyHintFill
            }
        }

        Rectangle {
            anchors.centerIn: parent
            width: crosshair.thickness
            height: width
            radius: width / 2
            color: Theme.colors.keyHintText
            border.width: Theme.size.stroke
            border.color: Theme.colors.keyHintFill
        }
    }

    Rectangle {
        id: phoneStatusLine

        objectName: "phoneStatus"
        readonly property string text: overlay.phoneStatus.text ?? ""

        visible: overlay.phoneStatusOn && overlay.phoneStatus.available === true && text !== "" && !overlay.mini
                 && !overlay.editing && !overlay.noPicture
        x: Math.round(overlay.pictureRect.x + overlay.pictureRect.width - width - Theme.space.sm)
        y: Math.round(overlay.pictureRect.y + Theme.space.sm)
        implicitWidth: phoneStatusText.implicitWidth + 2 * Theme.space.sm
        implicitHeight: Theme.size.pill
        radius: height / 2
        color: Theme.glass.thick

        Accessible.role: Accessible.StaticText
        Accessible.name: phoneStatusLine.text

        Text {
            id: phoneStatusText

            objectName: "phoneStatusText"
            anchors.centerIn: parent
            textFormat: Text.PlainText
            text: phoneStatusLine.text
            color: Theme.colors.textPrimary
            font: Theme.type.capMedium.figures
        }
    }

    Rectangle {
        objectName: "pictureDim"
        x: overlay.pictureRect.x
        y: overlay.pictureRect.y
        width: overlay.pictureRect.width
        height: overlay.pictureRect.height
        color: Theme.glass.popoverDim
        opacity: floatingToolbar.menuOpen && floatingToolbar.visible && !overlay.noPicture ? 1 : 0
        visible: opacity > 0

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motion.snappy
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }
    }

    UiSidePanel {
        id: extensionSide

        serial: overlay.serial
        panels: overlay.sidePanels
        topInset: overlay.reservedTop
        allowed: !overlay.editing && !overlay.mini && !overlay.cropEditing
        onTypingChanged: overlay.nextPrompt()
        onFocusReleased: overlay.pictureFocusWanted()
    }

    ToolbarRevealArea {
        anchors.fill: parent
        toolbar: floatingToolbar
        zoneTop: titleBarItem.fixedRow ? titleBarItem.height : 0
        active: !overlay.cameraLocked && !overlay.toolbarPinned && overlay.toolbarMode === "dwell" && !overlay.mini
                && !overlay.editing
    }

    MirrorTitleBar {
        id: titleBarItem

        readonly property bool fixedRow: overlay.titleFixed && !overlay.toolbarPinned && !overlay.editing
                                         && !overlay.fullScreen
        readonly property bool statusRow: false

        objectName: "mirrorTitleBar"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        serial: overlay.serial
        shown: !overlay.mini && (overlay.editing || (!overlay.fullScreen && (overlay.toolbarPinned
                                                                             || floatingToolbar.shown
                                                                             || overlay.titleFixed)))
        fullScreen: overlay.fullScreen
        menuShown: !overlay.editing && !overlay.captureCard
        iconName: overlay.captureCard ? "monplay" : "phone"
        name: {
            const title = overlay.Window.window !== null ? overlay.Window.window.title : ""
            if (overlay.editor !== null && overlay.editor.preview)
                return qsTr("%1 — %2's draft").arg(title).arg(overlay.editor.previewClient)
            return title
        }
        detail: {
            if (overlay.editing)
                return qsTr("Editing keys")
            if (overlay.noPicture)
                return [overlay.transport, qsTr("No picture")].filter(part => part !== "").join(" · ")
            return overlay.keymap ? overlay.profileName : ""
        }
        onCloseWanted: overlay.Window.window.close()
    }

    FloatingToolbar {
        id: floatingToolbar

        readonly property int buttons: overlay.toolbarButtons.length
        readonly property real gap: Theme.space.xxs
        readonly property real fixedWidth: (syncCapsule.available ? syncCapsule.implicitWidth + syncSeparator.implicitWidth
                                                                     + 2 * gap : 0)
                                           + moreSeparator.implicitWidth + moreButton.implicitWidth + 2 * gap
                                           + 2 * Theme.space.xs
        readonly property bool compact: widthOf("full") > overlay.capsuleRoom
        readonly property bool tight: compact && overlay.keptOutWidth > overlay.capsuleRoom

        visible: !overlay.mini && !overlay.editing && (floatingToolbar.shown || opacity > 0)

        x: Math.max(Theme.space.xs, (overlay.width - width) / 2)
        y: (overlay.fullScreen ? 0 : titleBarItem.height) + Theme.size.capsuleTop
        flat: false
        readonly property bool menuOpen: keymapMenu.visible || rotateMenu.visible || turnMenu.visible
                                         || captureTurnMenu.visible || volumePanel.visible || moreMenu.visible
                                         || tasksMenu.visible || panelsMenu.visible || widgetLibrary.visible
                                         || toolbarPanel.visible
        pinned: overlay.toolbarPinned || menuOpen || tour.running

        onFocusDropped: overlay.pictureFocusWanted()

        T.AbstractButton {
            id: syncCapsule

            objectName: "syncCapsule"
            anchors.verticalCenter: parent.verticalCenter
            readonly property bool available: overlay.syncRole === "master"
            property bool placed: true
            visible: available
            implicitWidth: syncRow.implicitWidth + 2 * Theme.space.sm
            implicitHeight: Theme.size.capsuleButton
            hoverEnabled: true
            focusPolicy: Qt.TabFocus
            text: qsTr("Syncing · %n", "", overlay.syncCount)
            Accessible.name: text
            onClicked: syncDialog.show()

            Tooltip {
                y: syncCapsule.height + Theme.space.xs
                text: qsTr("Change or stop syncing")
                wanted: syncCapsule.hovered && !syncCapsule.down
            }

            contentItem: Item {
                Row {
                    id: syncRow

                    anchors.centerIn: parent
                    spacing: Theme.space.xs + Theme.space.xxs

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: "sync"
                        size: Theme.size.iconCapsule
                        color: Theme.toneInk(overlay.syncHue)
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: syncCapsule.text
                        color: Theme.colors.textPrimary
                        font: Theme.type.smallMedium.font
                    }
                }
            }

            background: Rectangle {
                id: syncFace

                radius: height / 2
                color: Theme.toneFill(overlay.syncHue)

                StateLayer {
                    anchors.fill: parent
                    radius: syncFace.radius
                    hovered: syncCapsule.hovered
                    pressed: syncCapsule.down
                }

                FocusRing {
                    visible: syncCapsule.visualFocus
                    baseRadius: syncFace.radius
                }
            }
        }

        ToolbarSeparator {
            id: syncSeparator

            objectName: "syncSeparator"
            available: syncCapsule.available
            visible: available
        }

        CommandButton {
            id: keymapButton

            objectName: "tourKeymap"
            commandState: keymapCommand
            fallbackIcon: "keyboard"
            visible: overlay.shownAt("keymap", false, false)
        }

        T.AbstractButton {
            id: keymapMenuButton

            readonly property bool iconOnly: floatingToolbar.tight
            readonly property real fullWidth: profileRow.implicitWidth + 2 * Theme.size.profileWidgetPadding
            readonly property real tightWidth: Theme.size.capsuleButton
            property bool placed: true

            objectName: "profileWidget"
            anchors.verticalCenter: parent.verticalCenter
            visible: overlay.shownAt("profile", false, false)
            implicitWidth: iconOnly ? tightWidth : fullWidth
            implicitHeight: Theme.size.capsuleButton
            hoverEnabled: true
            focusPolicy: Qt.TabFocus
            enabled: backCommand.enabled
            text: overlay.profileName !== "" ? qsTr("Profile: %1").arg(overlay.profileName) : qsTr("Key mapping options")
            Accessible.name: text
            onClicked: keymapMenu.open()

            background: Rectangle {
                id: profileFace

                radius: height / 2
                color: keymapMenuButton.iconOnly ? "transparent" : Theme.glass.well

                StateLayer {
                    anchors.fill: parent
                    radius: profileFace.radius
                    hovered: keymapMenuButton.hovered || keymapMenu.visible
                    pressed: keymapMenuButton.down
                }

                FocusRing {
                    visible: keymapMenuButton.visualFocus
                    baseRadius: profileFace.radius
                }
            }

            contentItem: Item {
                Icon {
                    anchors.centerIn: parent
                    visible: keymapMenuButton.iconOnly
                    name: "layers"
                    size: Theme.size.iconCapsule
                    color: Theme.colors.textSecondary
                }

                Row {
                    id: profileRow

                    anchors.centerIn: parent
                    visible: !keymapMenuButton.iconOnly
                    spacing: Theme.space.sm

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: "layers"
                        color: Theme.colors.textSecondary
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, Theme.size.profileWidgetName)
                        textFormat: Text.PlainText
                        text: overlay.profileName !== "" ? overlay.profileName : qsTr("No profile")
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font: Theme.type.capStrong.font
                    }

                    ProfileStep {
                        id: profilePrevious

                        objectName: "profilePrevious"
                        commandState: profilePreviousCommand
                        iconName: "cl"
                    }

                    ProfileStep {
                        id: profileNext

                        objectName: "profileNext"
                        commandState: profileNextCommand
                        iconName: "cr"
                    }
                }
            }

            Menu {
                id: keymapMenu

                objectName: "profileMenu"
                width: Theme.size.profileMenu
                x: -Theme.size.capsulePadding
                y: keymapMenuButton.height + overlay.capsuleDrop
                onClosed: {
                    if (!internal.focusStart)
                        return
                    internal.focusStart = false
                    if (startPanel.visible)
                        startPanel.contentItem.forceActiveFocus(Qt.PopupFocusReason)
                }

                MenuLabel {
                    text: overlay.foregroundApp !== "" ? qsTr("Profile · %1").arg(overlay.foregroundApp)
                                                       : qsTr("Profile")
                }

                MenuItem {
                    objectName: "keymapOnItem"
                    enabled: keymapCommand.enabled
                    toggle: true
                    chosen: keymapCommand.checked
                    text: qsTr("Key mapping on")
                    onTriggered: keymapCommand.trigger()
                }

                MenuSeparator {
                    id: profileAnchor
                }

                Instantiator {
                    model: {
                        const usable = ProfileLibrary.entries.filter(entry => entry.error === "")
                        const app = overlay.foregroundApp
                        if (app === "")
                            return usable
                        return usable.filter(entry => entry.app === app)
                                     .concat(usable.filter(entry => entry.app !== app))
                    }

                    delegate: MenuItem {
                        required property var modelData

                        objectName: "profileChoice"
                        choice: true
                        chosen: modelData.id === overlay.profileId
                        text: modelData.name
                        shortcut: overlay.foregroundApp !== "" && modelData.app === overlay.foregroundApp
                                  ? qsTr("This game") : ""
                        onTriggered: DeviceManager.useProfile(overlay.serial, modelData.id)
                    }

                    onObjectAdded: (index, object) => {
                        for (let at = 0; at < keymapMenu.count; ++at) {
                            if (keymapMenu.itemAt(at) === profileAnchor) {
                                keymapMenu.insertItem(at + 1 + index, object as Item)
                                return
                            }
                        }
                        keymapMenu.addItem(object as Item)
                    }
                    onObjectRemoved: (index, object) => keymapMenu.removeItem(object as Item)
                }

                MenuSeparator {}

                CommandMenuItem {
                    iconName: "pencil"
                    commandState: editKeymapCommand
                }

                MenuItem {
                    objectName: "newProfile"
                    iconName: "plus"
                    text: qsTr("New profile…")
                    enabled: !overlay.editing && !overlay.mini
                    onTriggered: overlay.openStart()
                }

                MenuItem {
                    objectName: "manageProfiles"
                    iconName: "layers"
                    text: qsTr("Manage profiles…")
                    onTriggered: profilesCommand.trigger()
                }
            }

            NewProfileDialog {
                id: newProfileDialog

                objectName: "newProfileDialog"
                serial: overlay.serial
                onCreated: internal.startOpened = false
            }
        }

        CommandButton {
            id: backButton

            commandState: backCommand
            fallbackIcon: "back"
            visible: overlay.shownAt("back", false, false)
        }
        CommandButton {
            id: homeButton

            commandState: homeCommand
            fallbackIcon: "home"
            visible: overlay.shownAt("home", false, false)
        }
        CommandButton {
            id: appSwitchButton

            commandState: appSwitchCommand
            fallbackIcon: "recents"
            visible: overlay.shownAt("appSwitch", false, false)
        }

        ToolbarButton {
            id: rotateButton

            objectName: "rotateButton"
            tier: "tight"
            capsule: true
            visible: overlay.shownAt("rotate", floatingToolbar.compact, floatingToolbar.tight)
            iconName: "rotate"
            text: overlay.noPicture ? qsTr("How the phone is held")
                                    : overlay.captureCard ? qsTr("Which way the phone turns") : qsTr("Orientation")
            enabled: overlay.noPicture || overlay.captureCard || followCommand.enabled || portraitCommand.enabled
                     || landscapeCommand.enabled
            onClicked: {
                if (overlay.noPicture)
                    turnMenu.open()
                else if (overlay.captureCard)
                    captureTurnMenu.open()
                else
                    rotateMenu.open()
            }

            Menu {
                id: rotateMenu

                x: (rotateButton.width - width) / 2
                y: rotateButton.height + Theme.space.xs

                CommandMenuItem { commandState: followCommand; choice: true }
                CommandMenuItem { commandState: portraitCommand; choice: true }
                CommandMenuItem { commandState: landscapeCommand; choice: true }
            }

            Menu {
                id: turnMenu

                objectName: "turnMenu"
                x: (rotateButton.width - width) / 2
                y: rotateButton.height + Theme.space.xs

                MenuLabel { text: qsTr("Without adb, tell how the phone is held") }
                TurnChoice { turn: 0; text: qsTr("Portrait") }
                TurnChoice { turn: 1; text: qsTr("Landscape (turned left)") }
                TurnChoice { turn: 2; text: qsTr("Landscape (turned right)") }
            }

            Menu {
                id: captureTurnMenu

                objectName: "captureTurnMenu"
                x: (rotateButton.width - width) / 2
                y: rotateButton.height + Theme.space.xs

                MenuLabel { text: qsTr("When the picture is landscape, the phone is") }
                TurnChoice { turn: 1; text: qsTr("Landscape (turned left)") }
                TurnChoice { turn: 2; text: qsTr("Landscape (turned right)") }
            }
        }

        CommandButton {
            id: screenButton

            tier: "compact"
            commandState: screenCommand
            fallbackIcon: "moon"
            visible: overlay.shownAt("screen", floatingToolbar.compact, floatingToolbar.tight)
        }

        ToolbarButton {
            id: volumeButton

            tier: "tight"
            capsule: true
            visible: overlay.shownAt("volume", floatingToolbar.compact, floatingToolbar.tight)
            iconName: muteState.checked ? "volx" : "vol"
            text: qsTr("Volume")
            enabled: muteState.enabled
            selected: volumePanel.visible
            onClicked: {
                if (volumePanel.visible)
                    volumePanel.close()
                else
                    volumePanel.open()
            }

            VolumePanel {
                id: volumePanel

                objectName: "volumePanel"
                x: (volumeButton.width - width) / 2
                y: volumeButton.height + overlay.capsuleDrop
                muteCommand: muteState
                volume: overlay.volume
                onVolumeEdited: value => DeviceManager.setVolume(overlay.serial, value)
            }
        }

        ToolbarButton {
            id: tasksButton

            objectName: "tasksButton"
            tier: "tight"
            capsule: true
            visible: overlay.shownAt("tasks", floatingToolbar.compact, floatingToolbar.tight)
            iconName: "bot"
            text: overlay.taskRuns.length > 0 ? qsTr("Tasks: %n running", "", overlay.taskRuns.length) : qsTr("Tasks")
            selected: tasksMenu.visible || overlay.taskRuns.length > 0
            onClicked: tasksMenu.open()

            Menu {
                id: tasksMenu

                x: (tasksButton.width - width) / 2
                y: tasksButton.height + Theme.space.xs

                MenuLabel { text: qsTr("Tasks on this phone") }

                Instantiator {
                    model: TaskLibrary.tasks

                    delegate: MenuItem {
                        id: taskItem

                        required property var modelData
                        readonly property var run: overlay.taskRuns.find(each => each.task === taskItem.modelData.id)
                                                   ?? null

                        objectName: "taskItem"
                        iconName: taskItem.run !== null ? "square" : "play"
                        text: taskItem.run === null ? taskItem.modelData.name
                              : [taskItem.modelData.name, taskItem.run.progress, qsTr("running")]
                                .filter(part => part !== "").join(" · ")
                        onTriggered: {
                            if (taskItem.run !== null) {
                                DeviceManager.stopTask(taskItem.modelData.id, overlay.serial)
                                return
                            }
                            const problem = DeviceManager.startTask(taskItem.modelData.id, overlay.serial)
                            if (problem !== "")
                                overlay.toast(problem, "triangle-alert")
                        }
                    }

                    onObjectAdded: (index, object) => tasksMenu.insertItem(index + 1, object as Item)
                    onObjectRemoved: (index, object) => tasksMenu.removeItem(object as Item)
                }

                MenuItem {
                    visible: TaskLibrary.tasks.length === 0
                    enabled: false
                    text: qsTr("No tasks yet")
                }

                MenuSeparator {}

                MenuItem {
                    objectName: "openTasksPage"
                    iconName: "bot"
                    text: qsTr("Open the Tasks page")
                    onTriggered: tasksPageCommand.trigger()
                }
            }
        }

        ToolbarButton {
            id: recordButton

            objectName: "recordButton"
            tier: "tight"
            capsule: true
            visible: overlay.shownAt("record", floatingToolbar.compact, floatingToolbar.tight)
            iconName: "record"
            alert: true
            text: recordCommand.title
            shortcut: recordCommand.shortcut
            enabled: recordCommand.enabled
            selected: recordCommand.checked
            onClicked: recordCommand.trigger()
        }

        ToolbarButton {
            id: recordingsButton

            objectName: "recordingsButton"
            capsule: true
            visible: overlay.shownAt("recordings", floatingToolbar.compact, floatingToolbar.tight)
            iconName: "history"
            text: qsTr("Recordings")
            enabled: !overlay.noPicture
            onClicked: recordingsDialog.show(overlay.serial)
        }

        ToolbarButton {
            id: syncButton

            objectName: "syncButton"
            capsule: true
            visible: overlay.shownAt("sync", floatingToolbar.compact, floatingToolbar.tight)
            iconName: "sync"
            text: qsTr("Sync…")
            selected: overlay.syncRole === "master"
            onClicked: syncDialog.show()
        }

        ToolbarButton {
            id: visionButton

            objectName: "visionButton"
            capsule: true
            visible: overlay.shownAt("vision", floatingToolbar.compact, floatingToolbar.tight)
            iconName: "scan"
            text: qsTr("Image recognition")
            enabled: overlay.profileId !== "" && !overlay.noPicture
            onClicked: {
                const problem = DeviceManager.openVisionWorkbench(overlay.serial, overlay.profileId)
                if (problem !== "")
                    overlay.toast(problem, "alert")
            }
        }

        ToolbarButton {
            id: assistantButton

            objectName: "assistantButton"
            capsule: true
            visible: overlay.shownAt("assistant", floatingToolbar.compact, floatingToolbar.tight)
            iconName: "sparkles"
            text: qsTr("AI assistant")
            onClicked: DeviceManager.showAssistant(overlay.serial)
        }

        ToolbarButton {
            id: extensionPanelsButton

            objectName: "extensionPanelsButton"
            tier: "tight"
            available: overlay.sidePanels.length > 0
            visible: overlay.shownAt("panels", floatingToolbar.compact, floatingToolbar.tight) && available
            iconName: "puzzle"
            text: qsTr("Extension panels")
            selected: extensionSide.shown || panelsMenu.visible
            onClicked: panelsMenu.open()

            Menu {
                id: panelsMenu

                objectName: "extensionPanelsMenu"
                x: (extensionPanelsButton.width - width) / 2
                y: extensionPanelsButton.height + Theme.space.xs

                MenuLabel { text: qsTr("Extension panels") }

                Instantiator {
                    model: overlay.sidePanels

                    delegate: MenuItem {
                        required property var modelData

                        objectName: "extensionPanelItem"
                        choice: true
                        chosen: extensionSide.shown && extensionSide.current === modelData.id
                        text: modelData.title
                        shortcut: modelData.extensionName
                        onTriggered: extensionSide.show(modelData.id)
                    }

                    onObjectAdded: (index, object) => panelsMenu.insertItem(index + 1, object as Item)
                    onObjectRemoved: (index, object) => panelsMenu.removeItem(object as Item)
                }

                MenuSeparator {}

                MenuItem {
                    objectName: "extensionPanelCloseItem"
                    iconName: "x"
                    text: qsTr("Close the panel")
                    enabled: extensionSide.shown
                    onTriggered: extensionSide.close()
                }
            }
        }

        Repeater {
            id: extensionButtons

            model: overlay.toolbarButtons.length
            onItemAdded: Qt.callLater(overlay.arrangeWidgets)

            delegate: UiToolbarButton {
                id: extensionButton

                required property int index

                tier: "tight"
                visible: overlay.shownAt("panels", floatingToolbar.compact, floatingToolbar.tight)
                entry: overlay.toolbarButtons[extensionButton.index] ?? null
                windowWidth: overlay.width
                windowHeight: overlay.height
            }
        }

        WidgetSeparator { id: widgetSeparatorA }
        WidgetSeparator { id: widgetSeparatorB }
        WidgetSeparator { id: widgetSeparatorC }
        WidgetSeparator { id: widgetSeparatorD }
        WidgetButton { id: notificationsWidget; key: "notifications"; commandState: notificationsCommand }
        WidgetButton { id: quickSettingsWidget; key: "quickSettings"; commandState: quickSettingsCommand }
        WidgetButton { id: powerWidget; key: "power"; commandState: powerCommand }
        WidgetButton { id: wakeWidget; key: "wake"; commandState: wakeCommand }
        WidgetButton { id: muteWidget; key: "mute"; commandState: muteState }
        WidgetButton { id: screenshotWidget; key: "screenshot"; commandState: screenshotCommand }
        WidgetButton { id: screenshotCopyWidget; key: "screenshotCopy"; commandState: screenshotCopyCommand }
        WidgetButton { id: pixelPerfectWidget; key: "pixelPerfect"; commandState: pixelPerfectCommand }
        WidgetButton { id: miniWidget; key: "mini"; commandState: miniCommand }
        WidgetButton { id: latencyWidget; key: "latency"; commandState: latencyCommand }
        WidgetButton { id: editKeymapWidget; key: "editKeymap"; commandState: editKeymapCommand }
        WidgetButton { id: hintsWidget; key: "hints"; commandState: hintsCommand }
        WidgetButton { id: cameraLockWidget; key: "cameraLock"; commandState: cameraLockCommand }
        WidgetButton { id: appsWidget; key: "apps"; commandState: appsCommand }
        WidgetButton { id: filesWidget; key: "files"; commandState: filesCommand }

        CommandButton {
            id: diagnosticsButton

            tier: "compact"
            commandState: diagnosticsCommand
            fallbackIcon: "activity"
            visible: overlay.shownAt("diagnostics", floatingToolbar.compact, floatingToolbar.tight)
        }
        CommandButton {
            id: fullScreenButton

            tier: "tight"
            visible: overlay.shownAt("fullScreen", floatingToolbar.compact, floatingToolbar.tight) || overlay.fullScreen
            commandState: fullScreenCommand
            fallbackIcon: "full"
            checkedIcon: "min2"
            showText: overlay.fullScreen
        }

        ToolbarSeparator {
            id: moreSeparator

            objectName: "moreSeparator"
        }

        ToolbarButton {
            id: moreButton

            objectName: "moreButton"
            capsule: true
            iconName: "dots"
            text: overlay.collapsed.length > 0 ? qsTr("More · %n tucked away", "", overlay.collapsed.length) : qsTr("More")
            badge: overlay.collapsed.length > 0 ? String(overlay.collapsed.length) : ""
            selected: widgetLibrary.visible
            onClicked: widgetLibrary.open()

            WidgetLibrary {
                id: widgetLibrary

                readonly property MappedRect anchorSpot: MappedRect {
                    item: moreButton
                    to: floatingToolbar
                }

                x: widgetLibrary.placedLeft - floatingToolbar.x - widgetLibrary.anchorSpot.rect.x
                y: moreButton.height + overlay.capsuleDrop
                windowWidth: overlay.width
                wantedLeft: floatingToolbar.x + Theme.size.capsulePadding
                most: overlay.height - floatingToolbar.y - widgetLibrary.anchorSpot.rect.y - moreButton.height
                      - overlay.capsuleDrop - Theme.space.lg
                catalog: overlay.widgetCatalog
                groups: overlay.widgetGroups
                chosen: overlay.widgets
                tucked: overlay.collapsed
                fixedKeys: overlay.keptOut
                pinned: overlay.toolbarPinned
                capsuleMode: overlay.capsuleMode
                onAddWanted: key => overlay.addWidget(key)
                onRemoveWanted: key => overlay.removeWidget(key)
                onMoveWanted: (key, to) => overlay.moveWidget(key, to)
                onResetWanted: AppSettings.setValue("display.widgets", "")
                onPinWanted: on => AppSettings.setValue("display.toolbar", on ? "pinned" : "dwell")
                onCapsuleWanted: mode => AppSettings.setValue("display.statusCapsule", mode)
                onRunWanted: key => overlay.runWidget(key)
                onMoreWanted: moreMenu.open()
            }

            UiToolbarPanel {
                id: toolbarPanel

                readonly property MappedRect anchorSpot: MappedRect {
                    item: moreButton
                }

                x: toolbarPanel.placedLeft - toolbarPanel.anchorSpot.rect.x
                y: moreButton.height + Theme.space.xs
                windowWidth: overlay.width
                wantedLeft: toolbarPanel.anchorSpot.rect.x + moreButton.width - toolbarPanel.width
                windowHeight: overlay.height
                wantedTop: toolbarPanel.anchorSpot.rect.y + moreButton.height + Theme.space.xs
            }

            Menu {
                id: moreMenu

                x: moreButton.width - width
                y: moreButton.height + Theme.space.xs

                CommandMenuItem {
                    commandState: screenCommand
                    visible: overlay.hiddenByTier("screen", floatingToolbar.compact, floatingToolbar.tight) && commandState.enabled
                }
                CommandMenuItem {
                    commandState: diagnosticsCommand
                    visible: overlay.hiddenByTier("diagnostics", floatingToolbar.compact, floatingToolbar.tight)
                             && commandState.enabled
                }
                CommandMenuItem {
                    commandState: fullScreenCommand
                    visible: overlay.hiddenByTier("fullScreen", floatingToolbar.compact, floatingToolbar.tight)
                             && commandState.enabled
                }
                CommandMenuItem {
                    commandState: muteState
                    visible: overlay.hiddenByTier("mute", floatingToolbar.compact, floatingToolbar.tight) && commandState.enabled
                }
                MenuItem {
                    visible: overlay.hiddenByTier("pin", floatingToolbar.compact, floatingToolbar.tight)
                    iconName: "pin"
                    text: overlay.toolbarPinned ? qsTr("Unpin the toolbar") : qsTr("Pin the toolbar above the picture")
                    onTriggered: AppSettings.setValue("display.toolbar", overlay.toolbarPinned ? "dwell" : "pinned")
                }
                MenuLabel {
                    text: qsTr("Orientation")
                    visible: overlay.hiddenByTier("rotate", floatingToolbar.compact, floatingToolbar.tight)
                             && rotateButton.enabled && !overlay.noPicture
                }
                CommandMenuItem {
                    commandState: followCommand
                    choice: true
                    visible: overlay.hiddenByTier("rotate", floatingToolbar.compact, floatingToolbar.tight)
                             && commandState.enabled
                }
                CommandMenuItem {
                    commandState: portraitCommand
                    choice: true
                    visible: overlay.hiddenByTier("rotate", floatingToolbar.compact, floatingToolbar.tight)
                             && commandState.enabled
                }
                CommandMenuItem {
                    commandState: landscapeCommand
                    choice: true
                    visible: overlay.hiddenByTier("rotate", floatingToolbar.compact, floatingToolbar.tight)
                             && commandState.enabled
                }
                MenuLabel {
                    text: qsTr("How the phone is held")
                    visible: overlay.hiddenByTier("rotate", floatingToolbar.compact, floatingToolbar.tight) && overlay.noPicture
                }
                TurnChoice {
                    turn: 0
                    text: qsTr("Portrait")
                    visible: overlay.hiddenByTier("rotate", floatingToolbar.compact, floatingToolbar.tight) && overlay.noPicture
                }
                TurnChoice {
                    turn: 1
                    text: qsTr("Landscape (turned left)")
                    visible: overlay.hiddenByTier("rotate", floatingToolbar.compact, floatingToolbar.tight) && overlay.noPicture
                }
                TurnChoice {
                    turn: 2
                    text: qsTr("Landscape (turned right)")
                    visible: overlay.hiddenByTier("rotate", floatingToolbar.compact, floatingToolbar.tight)
                             && overlay.noPicture
                }
                MenuLabel {
                    text: qsTr("When the picture is landscape, the phone is")
                    visible: overlay.hiddenByTier("rotate", floatingToolbar.compact, floatingToolbar.tight) && overlay.captureCard
                }
                TurnChoice {
                    turn: 1
                    text: qsTr("Landscape (turned left)")
                    visible: overlay.hiddenByTier("rotate", floatingToolbar.compact, floatingToolbar.tight) && overlay.captureCard
                }
                TurnChoice {
                    turn: 2
                    text: qsTr("Landscape (turned right)")
                    visible: overlay.hiddenByTier("rotate", floatingToolbar.compact, floatingToolbar.tight)
                             && overlay.captureCard
                }
                MenuLabel { text: qsTr("Status capsule") }
                CapsuleChoice { mode: "auto"; text: qsTr("Automatic") }
                CapsuleChoice { mode: "always"; text: qsTr("Always shown") }
                CapsuleChoice { mode: "hidden"; text: qsTr("Hidden") }
                MenuSeparator {}
                CommandMenuItem { objectName: "notificationsInMore"; commandState: notificationsCommand }
                CommandMenuItem { objectName: "quickSettingsInMore"; commandState: quickSettingsCommand }
                CommandMenuItem { objectName: "collapsePanelsInMore"; commandState: collapsePanelsCommand }
                MenuSeparator {
                    visible: notificationsCommand.enabled
                }
                MenuItem {
                    objectName: "phoneStatusItem"
                    choice: true
                    chosen: overlay.phoneStatusOn
                    enabled: overlay.phoneStatus.available === true
                    text: qsTr("Phone status")
                    onTriggered: DeviceManager.setPhoneStatus(overlay.serial, !overlay.phoneStatusOn)
                }
                MenuItem {
                    objectName: "tasksInMore"
                    visible: overlay.hiddenByTier("tasks", floatingToolbar.compact, floatingToolbar.tight)
                    iconName: "bot"
                    text: qsTr("Tasks…")
                    onTriggered: tasksPageCommand.trigger()
                }
                CommandMenuItem {
                    objectName: "recordInMore"
                    commandState: recordCommand
                    visible: overlay.hiddenByTier("record", floatingToolbar.compact, floatingToolbar.tight)
                             && commandState.enabled
                }
                CommandMenuItem {
                    objectName: "screenshotInMore"
                    commandState: screenshotCommand
                }
                CommandMenuItem {
                    objectName: "screenshotCopyInMore"
                    commandState: screenshotCopyCommand
                }
                MenuItem {
                    objectName: "recordingsInMore"
                    visible: !overlay.noPicture
                    iconName: "history"
                    text: qsTr("Recordings…")
                    onTriggered: recordingsDialog.show(overlay.serial)
                }
                MenuItem {
                    id: panelsInMore

                    objectName: "extensionPanelsInMore"
                    visible: overlay.hiddenByTier("panels", floatingToolbar.compact, floatingToolbar.tight)
                             && overlay.sidePanels.length > 0
                    iconName: "puzzle"
                    text: extensionSide.shown ? qsTr("Close the extension panel") : qsTr("Extension panel")
                    onTriggered: {
                        if (extensionSide.shown)
                            extensionSide.close()
                        else
                            extensionSide.reopen()
                    }
                }
                Instantiator {
                    model: overlay.hiddenByTier("panels", floatingToolbar.compact, floatingToolbar.tight)
                           ? overlay.toolbarButtons.length : 0

                    delegate: MenuItem {
                        id: toolbarItem

                        required property int index
                        readonly property var buttonEntry: overlay.toolbarButtons[toolbarItem.index] ?? null
                        readonly property var look: toolbarItem.buttonEntry !== null
                                                    ? toolbarItem.buttonEntry.toolbar ?? ({}) : ({})

                        objectName: "extensionToolbarInMore"
                        text: (toolbarItem.look.title ?? "") !== "" ? toolbarItem.look.title
                              : toolbarItem.buttonEntry !== null ? toolbarItem.buttonEntry.title : ""
                        shortcut: toolbarItem.buttonEntry !== null ? toolbarItem.buttonEntry.extensionName : ""
                        iconName: toolbarItem.buttonEntry !== null && toolbarItem.buttonEntry.icon !== ""
                                  ? toolbarItem.buttonEntry.icon : "puzzle"
                        choice: toolbarItem.look.checked === true
                        chosen: true
                        enabled: toolbarItem.look.enabled !== false
                        onTriggered: {
                            const wanted = toolbarItem.buttonEntry
                            if (wanted === null)
                                return
                            ExtensionPanels.send(wanted.logic, wanted.name, "click", "", null)
                            toolbarPanel.openFor(wanted)
                        }
                    }

                    onObjectAdded: (index, object) => {
                        for (let at = 0; at < moreMenu.count; ++at) {
                            if (moreMenu.itemAt(at) === panelsInMore) {
                                moreMenu.insertItem(at + 1 + index, object)
                                return
                            }
                        }
                        moreMenu.addItem(object)
                    }
                    onObjectRemoved: (index, object) => moreMenu.removeItem(object as Item)
                }
                MenuSeparator {
                    visible: overlay.frameTaps.length > 0
                }
                MenuLabel {
                    id: frameTapsLabel

                    objectName: "frameTapsLabel"
                    text: qsTr("Extensions reading the picture")
                    visible: overlay.frameTaps.length > 0
                }
                Instantiator {
                    model: overlay.frameTaps.length

                    delegate: MenuItem {
                        id: frameTapItem

                        required property int index
                        readonly property var tapEntry: overlay.frameTaps[frameTapItem.index] ?? null

                        objectName: "frameTapInMore"
                        text: frameTapItem.tapEntry !== null ? frameTapItem.tapEntry.title : ""
                        shortcut: frameTapItem.tapEntry !== null ? frameTapItem.tapEntry.extensionName : ""
                        choice: true
                        chosen: frameTapItem.tapEntry !== null && frameTapItem.tapEntry.on === true
                        onTriggered: {
                            const wanted = frameTapItem.tapEntry
                            if (wanted !== null)
                                MediaFrames.setTapOn(overlay.serial, wanted.key, wanted.on !== true)
                        }
                    }

                    onObjectAdded: (index, object) => {
                        for (let at = 0; at < moreMenu.count; ++at) {
                            if (moreMenu.itemAt(at) === frameTapsLabel) {
                                moreMenu.insertItem(at + 1 + index, object)
                                return
                            }
                        }
                        moreMenu.addItem(object)
                    }
                    onObjectRemoved: (index, object) => moreMenu.removeItem(object as Item)
                }
                MenuItem {
                    objectName: "editLogic"
                    iconName: "workflow"
                    text: qsTr("Edit logic")
                    onTriggered: {
                        const problem = DeviceManager.openLogicFor(overlay.serial)
                        if (problem !== "")
                            overlay.toast(problem, "triangle-alert")
                    }
                }
                MenuItem {
                    objectName: "visionWorkbench"
                    iconName: "target"
                    text: qsTr("Vision workbench")
                    enabled: overlay.profileId !== "" && !overlay.noPicture
                    shortcut: overlay.noPicture ? qsTr("No picture") : ""
                    hint: overlay.profileId === "" ? qsTr("Apply a profile first") : ""
                    onTriggered: {
                        const problem = DeviceManager.openVisionWorkbench(overlay.serial, overlay.profileId)
                        if (problem !== "")
                            overlay.toast(problem, "triangle-alert")
                    }
                }
                MenuItem {
                    objectName: "assistantInMore"
                    choice: true
                    chosen: AppSettings.values["assistant.mirrorBubble"] === true
                    text: qsTr("AI assistant bubble")
                    onTriggered: AppSettings.setValue("assistant.mirrorBubble",
                                                      AppSettings.values["assistant.mirrorBubble"] !== true)
                }
                CommandMenuItem {
                    objectName: "filesInMore"
                    commandState: filesCommand
                }
                MenuItem {
                    objectName: "adjustPictureArea"
                    visible: overlay.captureCard
                    iconName: "expand"
                    text: qsTr("Adjust the picture area…")
                    onTriggered: DeviceManager.beginCaptureCrop(overlay.serial)
                }
                MenuItem {
                    objectName: "automaticPictureArea"
                    visible: overlay.captureCard && overlay.manualCrop
                    iconName: "refresh-cw"
                    text: qsTr("Back to automatic")
                    onTriggered: DeviceManager.autoCaptureCrop(overlay.serial)
                }
                CommandMenuItem { commandState: latencyCommand }
                CommandMenuItem { commandState: miniCommand }
                CommandMenuItem { objectName: "pixelPerfectInMore"; commandState: pixelPerfectCommand }
                MenuItem {
                    id: syncInMore

                    objectName: "syncPhones"
                    iconName: "link"
                    text: qsTr("Sync…")
                    enabled: overlay.syncRole !== "follower"
                    shortcut: overlay.syncRole === "follower" ? qsTr("Following %1").arg(overlay.syncLeader)
                              : overlay.syncRole === "master" ? qsTr("%n phone(s)", "", overlay.syncCount) : ""
                    onTriggered: syncDialog.show()
                }
                Instantiator {
                    model: MediaSinks.sinks

                    delegate: MenuItem {
                        id: sinkItem

                        required property var modelData
                        readonly property string sinkKey: sinkItem.modelData.key ?? ""

                        objectName: "mediaSinkInMore"
                        text: qsTr("Send to %1").arg(sinkItem.modelData.title ?? "")
                        shortcut: sinkItem.modelData.extensionName ?? ""
                        choice: true
                        chosen: MediaSinks.running.some(run => run.serial === overlay.serial
                                                               && run.key === sinkItem.sinkKey)
                        enabled: !overlay.noPicture || sinkItem.modelData.picture !== true
                        onTriggered: {
                            const problem = MediaSinks.toggle(overlay.serial, sinkItem.sinkKey)
                            if (problem !== "")
                                overlay.toast(problem, "triangle-alert")
                        }
                    }

                    onObjectAdded: (index, object) => {
                        for (let at = 0; at < moreMenu.count; ++at) {
                            if (moreMenu.itemAt(at) === syncInMore) {
                                moreMenu.insertItem(at + 1 + index, object)
                                return
                            }
                        }
                        moreMenu.addItem(object)
                    }
                    onObjectRemoved: (index, object) => moreMenu.removeItem(object as Item)
                }
                CommandMenuItem { commandState: settingsCommand }
                CommandMenuItem { commandState: disconnectCommand }
            }
        }

        ToolbarButton {
            id: pinButton

            objectName: "pinButton"
            capsule: true
            tier: "tight"
            visible: !overlay.toolbarPinned && overlay.shownAt("pin", floatingToolbar.compact, floatingToolbar.tight)
            iconName: "pin"
            text: qsTr("Pin the toolbar above the picture")
            onClicked: AppSettings.setValue("display.toolbar", "pinned")
        }
    }

    Item {
        anchors.fill: parent
        opacity: overlay.capsuleShown && !overlay.mini && !overlay.editing && !titleBarItem.statusRow ? 1 : 0
        visible: opacity > 0

        Behavior on opacity {
            id: capsuleFade

            NumberAnimation {
                duration: capsuleFade.targetValue > 0 ? Theme.motion.fast : Theme.motion.base
                easing.type: Easing.BezierSpline
                easing.bezierCurve: capsuleFade.targetValue > 0 ? Theme.motion.standard : Theme.motion.exit
            }
        }

        StatusCapsule {
            id: capsule

            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Theme.size.statusCapsuleBottom
            anchors.rightMargin: Theme.size.statusCapsuleRight + (extensionSide.shown ? extensionSide.width + Theme.space.sm : 0)
            framesPerSecond: overlay.framesPerSecond
            latencyMs: overlay.latencyMs
            transport: overlay.transport
            profileName: overlay.keymap ? overlay.profileName : ""
            task: overlay.taskText
            cameraLocked: overlay.keymap && overlay.cameraLocked
            problem: overlay.capsuleProblem

            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                acceptedButtons: Qt.RightButton
                gesturePolicy: TapHandler.ReleaseWithinBounds
                onTapped: capsuleMenu.open()
            }

            CapsuleMenu {
                id: capsuleMenu

                x: capsule.width - width
                y: -height - Theme.space.xs
            }

            T.AbstractButton {
                id: capsuleButton

                objectName: "capsuleButton"
                anchors.fill: parent
                focusPolicy: Qt.TabFocus
                hoverEnabled: false
                Accessible.name: qsTr("Diagnostics overlay")
                background: FocusRing {
                    visible: capsuleButton.visualFocus
                    baseRadius: capsule.height / 2
                }
                onClicked: diagnosticsCommand.trigger()
            }
        }

        RecordingCapsule {
            objectName: "recordingCapsule"
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            anchors.leftMargin: Theme.size.statusCapsuleRight
            anchors.bottomMargin: Theme.size.statusCapsuleBottom
            visible: overlay.recordingOn
            time: overlay.clockText(overlay.recordingNow - (overlay.recording.startedMs ?? 0))
            label: overlay.recordingText
            note: overlay.recordingNote
        }

        InfoButton {
            id: capsuleWatchInfo

            objectName: "capsuleWatchInfo"
            anchors.right: capsule.left
            anchors.rightMargin: Theme.space.xs
            anchors.verticalCenter: capsule.verticalCenter
            visible: overlay.watchOnly && capsule.hasContent
            title: qsTr("Watch only, no control")
            info: overlay.watchOnlyReason
        }

        UiStatusRow {
            objectName: "capsuleStatusWidgets"
            anchors.right: overlay.watchOnly && capsule.hasContent ? capsuleWatchInfo.left
                                                    : capsule.hasContent ? capsule.left : parent.right
            anchors.rightMargin: capsule.hasContent ? Theme.space.sm : capsule.anchors.rightMargin
            anchors.verticalCenter: capsule.verticalCenter
            visible: overlay.statusWidgets.length > 0
            widgets: overlay.statusWidgets
        }
    }

    StartPanel {
        id: startPanel

        objectName: "startPanel"
        x: Math.round(overlay.pictureRect.x + (overlay.pictureRect.width - width) / 2)
        y: Math.round(Math.max(overlay.pictureRect.y + Math.max(Theme.space.lg, (overlay.pictureRect.height - height) / 2),
                               !overlay.mini && !overlay.editing
                               ? floatingToolbar.y + floatingToolbar.height + Theme.space.sm : 0))
        width: Math.min(implicitWidth, overlay.width - 2 * Theme.space.lg)
        height: implicitHeight
        serial: overlay.serial
        game: overlay.startGame
        offered: overlay.startOffer !== "" && overlay.startGame === overlay.startOffer
        portrait: overlay.pictureRect.height > overlay.pictureRect.width
        Component.onCompleted: {
            if (overlay.startShown)
                startPanel.open()
        }
        onClosed: {
            if (overlay.startShown)
                overlay.closeStart()
        }
        onVisibleChanged: {
            if (visible)
                ModalStack.hold(startPanel)
            else
                ModalStack.release(startPanel)
        }
        onTemplateRequested: newProfileDialog.start(startPanel.game)
        onDraftRequested: newProfileDialog.startDraft(startPanel.game)
        onCommunityRequested: id => {
            DeviceManager.useProfile(overlay.serial, id)
            internal.startOpened = false
        }
        onImportRequested: {
            startImport.nameFilters = Converters.importFilters("profile",
                                                               qsTr("Key mapping profiles (*.json *.gsprofile)"))
            DialogFolders.open(startImport, "profiles")
        }
        onCreated: internal.startOpened = false
    }

    FileDialog {
        id: startImport

        title: qsTr("Import a profile")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Key mapping profiles (*.json *.gsprofile)")]
        onAccepted: {
            DialogFolders.remember(startImport, "profiles")
            overlay.importForStart(startPanel.game, [startImport.selectedFile],
                                   Converters.filterConverter("profile",
                                                              startImport.selectedNameFilter.index))
        }
    }

    Connections {
        target: Converters

        function onImported(ticket: int, result: var) {
            if (ticket !== internal.convertTicket)
                return
            internal.convertTicket = 0
            if (result.failed.length > 0) {
                overlay.toast(qsTr("Could not import %1: %2").arg(result.failed[0].file).arg(result.failed[0].reason),
                              "triangle-alert")
                return
            }
            if (result.ids.length !== 1)
                return
            const id = result.ids[0]
            const entry = ProfileLibrary.entries.find(each => each.id === id)
            if (entry !== undefined && entry.app === "" && internal.convertGame !== "")
                ProfileLibrary.setApp(id, internal.convertGame)
            DeviceManager.useProfile(overlay.serial, id)
            internal.startOpened = false
        }
    }

    ScriptPrompt {
        id: scriptPrompt

        objectName: "scriptPrompt"
        x: Math.round((parent.width - width) / 2)
        y: floatingToolbar.y + floatingToolbar.height + Theme.size.toastBelowCapsule
        onAnswered: (request, json) => {
            DeviceManager.answerPrompt(overlay.serial, Number(request), json)
            overlay.nextPrompt()
        }
        onVisibleChanged: {
            if (visible)
                ModalStack.hold(scriptPrompt)
            else
                ModalStack.release(scriptPrompt)
        }
    }

    LatencyTestCard {
        id: latencyCard

        objectName: "latencyCard"
        x: overlay.pictureRect.x + Theme.size.overlayCardEdge
        y: floatingToolbar.y + floatingToolbar.height + Theme.size.toastBelowCapsule
        progress: overlay.latencyTest
        visible: shown && !overlay.mini && !overlay.editing
        onStopRequested: latencyCommand.trigger()
        onAgainRequested: latencyCommand.trigger()
        onDismissed: DeviceManager.dismissLatencyTest(overlay.serial)
    }

    Loader {
        id: keymapEditorLoader

        anchors.fill: parent
        active: overlay.editing
        sourceComponent: keymapEditorComponent
    }

    Component {
        id: keymapEditorComponent

        KeymapEditor {
            id: keymapEditor

            objectName: "keymapEditor"
            serial: overlay.serial
            editor: overlay.editor
            picture: overlay.pictureRect
            card: overlay.cardRect
            noPicture: overlay.noPicture
            barTop: titleBarItem.titleHeight
            onNotify: (message, icon) => overlay.toast(message, icon)
        }
    }

    LogicImportDialog {
        id: logicImport

        property string game

        objectName: "logicImportDialog"
        onConfirmed: urls => overlay.importStart(logicImport.game, urls, true)
        onKeysChosen: urls => overlay.importDone(logicImport.game, ProfileLibrary.importKeysOnly(urls))
    }

    RecordingDialog {
        id: recordingDialog

        objectName: "recordingDialog"
        onNotified: (message, icon) => overlay.toast(message, icon)
    }

    RecordingsDialog {
        id: recordingsDialog

        onChosen: (folder, serial) => {
            const info = Recordings.describe(folder, serial)
            if (info.folder === undefined)
                overlay.toast(qsTr("The recording is no longer there"), "triangle-alert")
            else
                recordingDialog.show(info)
        }
        onNotified: (message, icon) => overlay.toast(message, icon)
    }

    SyncDialog {
        id: syncDialog

        serial: overlay.serial
        syncing: overlay.syncRole === "master"
        onNotified: message => overlay.toast(message, "triangle-alert")
    }

    Dialog {
        id: closeEditing

        property var summary: ({})

        objectName: "closeEditing"
        iconName: "save"
        tone: "slate"
        implicitWidth: Theme.size.unsavedDialog
        title: qsTr("Save the changes to “%1”?").arg(overlay.editor !== null ? overlay.editor.profileName : "")
        readonly property UnsavedChanges changes: UnsavedChanges {
            summary: closeEditing.summary
        }
        subtitle: closeEditing.changes.text
        acceptText: qsTr("Save")
        rejectText: qsTr("Keep editing")
        alternativeText: qsTr("Don't save")
        onAboutToShow: closeEditing.summary = overlay.editor !== null ? overlay.editor.unsavedChanges() : ({})

        onAccepted: {
            DeviceManager.finishEditing(overlay.serial, true)
            if (!overlay.editing) {
                overlay.closeChosen = true
                overlay.closeWindow()
            }
        }
        onAlternativeChosen: {
            DeviceManager.finishEditing(overlay.serial, false)
            overlay.closeChosen = true
            overlay.closeWindow()
        }
        onRejected: DeviceManager.cancelPendingQuit()
    }

    Dialog {
        id: closeChoice

        objectName: "closeChoice"
        title: qsTr("Close while editing keys")

        Column {
            width: parent.width
            spacing: Theme.space.lg

            Column {
                width: parent.width
                spacing: Theme.space.md

                RadioButton {
                    id: leaveEditing

                    objectName: "leaveEditing"
                    checked: !closeChoice.closeWindowChosen
                    text: overlay.editor !== null && overlay.editor.dirty ? qsTr("Save and leave editing")
                                                                           : qsTr("Leave editing")
                    onToggled: on => closeChoice.closeWindowChosen = !on
                }

                RadioButton {
                    objectName: "closeMirrorWindow"
                    checked: closeChoice.closeWindowChosen
                    text: qsTr("Close the mirror window")
                    onToggled: on => closeChoice.closeWindowChosen = on
                }
            }

            Checkbox {
                id: rememberClose

                objectName: "rememberClose"
                text: qsTr("Don't ask again")
                onToggled: on => checkState = on ? Qt.Checked : Qt.Unchecked
            }
        }

        property bool closeWindowChosen: false

        onAccepted: {
            const leave = !closeChoice.closeWindowChosen
            if (rememberClose.checked)
                AppSettings.setValue("display.closeWhileEditing", leave ? "exitEditing" : "closeWindow")
            if (leave)
                DeviceManager.finishEditing(overlay.serial, true)
            else
                overlay.closeAnyway()
        }
    }

    Item {
        objectName: "miniLayer"
        anchors.fill: parent
        visible: overlay.mini

        HoverHandler {
            id: miniHover
        }

        MouseArea {
            property point pressedAt
            property bool moving: false

            anchors.fill: parent
            acceptedButtons: Qt.LeftButton
            onPressed: mouse => {
                pressedAt = Qt.point(mouse.x, mouse.y)
                moving = false
            }
            onPositionChanged: mouse => {
                if (!pressed || moving)
                    return
                if (Math.hypot(mouse.x - pressedAt.x, mouse.y - pressedAt.y) >= Application.styleHints.startDragDistance) {
                    moving = true
                    overlay.Window.window.startSystemMove()
                }
            }
            onDoubleClicked: miniCommand.trigger()
        }

        Rectangle {
            id: miniActions

            objectName: "miniActions"
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Theme.space.sm
            width: miniRow.implicitWidth + 2 * Theme.space.xs
            height: Theme.size.capsuleButton
            radius: height / 2
            color: Theme.glass.capsule
            border.width: Theme.size.stroke
            border.color: Theme.colors.strokeDefault
            activeFocusOnTab: true
            readonly property bool shown: miniHover.hovered || miniActions.activeFocus || miniRestore.activeFocus
                                          || miniClose.activeFocus
            opacity: shown ? 1 : 0

            Behavior on opacity {
                NumberAnimation {
                    duration: Theme.motion.fast
                }
            }

            FocusRing {
                visible: miniActions.activeFocus
                baseRadius: miniActions.radius
            }

            Shadows {
                z: -1
                anchors.fill: parent
                radius: parent.radius
                specs: Theme.glass.floatShadow
            }

            Row {
                id: miniRow

                anchors.centerIn: parent

                ToolbarButton {
                    id: miniRestore

                    objectName: "miniRestore"
                    capsule: true
                    showText: true
                    iconName: "max"
                    text: qsTr("Restore")
                    enabled: miniActions.shown
                    onClicked: miniCommand.trigger()
                }

                ToolbarButton {
                    id: miniClose

                    objectName: "miniClose"
                    capsule: true
                    iconName: "x"
                    text: qsTr("Close")
                    enabled: miniActions.shown
                    onClicked: overlay.Window.window.close()
                }
            }
        }
    }

    DropArea {
        id: fileDrop

        property int apks: 0
        property int others: 0

        objectName: "fileDrop"
        anchors.fill: parent
        enabled: !overlay.editing && !overlay.mini
        onEntered: drag => {
            let apkCount = 0
            let otherCount = 0
            for (let i = 0; i < drag.urls.length; ++i) {
                const url = drag.urls[i].toString()
                if (!url.startsWith("file:"))
                    continue
                if (url.toLowerCase().endsWith(".apk"))
                    ++apkCount
                else
                    ++otherCount
            }
            fileDrop.apks = apkCount
            fileDrop.others = otherCount
            if (apkCount + otherCount === 0)
                drag.accepted = false
            else
                drag.accept(Qt.CopyAction)
        }
        onDropped: drop => {
            drop.accept(Qt.CopyAction)
            DeviceManager.dropOnMirror(overlay.serial, drop.urls)
        }

        Rectangle {
            anchors.fill: parent
            visible: fileDrop.containsDrag
            color: Theme.glass.thick
            border.width: Theme.size.focusRing
            border.color: Theme.colors.accentLine

            Column {
                anchors.centerIn: parent
                width: parent.width - 2 * Theme.space.xl
                spacing: Theme.space.md

                Icon {
                    anchors.horizontalCenter: parent.horizontalCenter
                    name: fileDrop.others === 0 ? "phone" : "up"
                    size: Theme.size.iconHero
                    color: Theme.colors.accentText
                }

                Text {
                    objectName: "fileDropText"
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    text: fileDrop.others === 0 ? qsTr("Drop to install on the phone")
                          : fileDrop.apks === 0 ? qsTr("Drop to copy to the phone's Download folder")
                                                : qsTr("Drop to install the APKs and copy the other files to Download")
                    color: Theme.colors.textPrimary
                    font: Theme.type.sub.font
                }
            }
        }
    }

    Rectangle {
        objectName: "syncFrame"
        anchors.fill: parent
        visible: overlay.syncHue !== ""
        color: "transparent"
        border.width: overlay.syncRole === "master" ? Theme.size.syncFrame : Theme.size.syncFrameFollower
        border.color: Theme.toneInk(overlay.syncHue)
        opacity: overlay.syncRole === "master" ? 1 : Theme.fadedOpacity
    }

    Item {
        id: toastArea

        x: overlay.editing && overlay.keymapItem !== null ? overlay.keymapItem.view.x : 0
        y: overlay.editing && overlay.keymapItem !== null ? overlay.keymapItem.view.y : 0
        width: overlay.editing && overlay.keymapItem !== null ? overlay.keymapItem.view.width : overlay.width
        height: overlay.editing && overlay.keymapItem !== null ? overlay.keymapItem.view.height : overlay.height
    }

    Toast {
        id: notice

        parent: toastArea
        capsule: true
        y: overlay.editing ? Theme.space.sm
                           : floatingToolbar.y + floatingToolbar.height + Theme.size.toastBelowCapsule
        onActionTriggered: DeviceManager.toastAction(overlay.serial, 0)
        onSecondActionTriggered: DeviceManager.toastAction(overlay.serial, 1)
    }

    AiCorner {
        id: aiCorner

        objectName: "mirrorAiCorner"
        window: !overlay.editing ? "mirror"
                : overlay.keymapItem !== null && overlay.keymapItem.visionShown ? "vision"
                : overlay.keymapItem !== null && overlay.keymapItem.logicShown ? "logic"
                : "editor"
        allowed: !overlay.mini && (overlay.editing || AppSettings.values["assistant.mirrorBubble"] === true)
        editorUnsaved: overlay.keymapItem !== null && overlay.keymapItem.unsaved
        context: {
            const mirror = DeviceManager.mirrors.find(each => each.serial === overlay.serial) ?? {}
            const editing = mirror.editingId ?? ""
            const previewing = mirror.previewId ?? ""
            const profile = overlay.editing
                            ? (editing !== "" ? editing : (previewing !== "" ? previewing : overlay.profileId))
                            : overlay.profileId
            const entry = ProfileLibrary.entries.find(each => each.id === profile) ?? {}
            return {
                serial: overlay.serial,
                phone: mirror.name ?? "",
                app: overlay.foregroundApp,
                profile: profile,
                profileName: entry.name ?? overlay.profileName,
                selection: overlay.editing && overlay.keymapItem !== null ? overlay.keymapItem.selectionText : "",
                blueprint: overlay.keymapItem !== null && overlay.keymapItem.logicShown
                           && overlay.keymapItem.logicView !== null
                           && overlay.keymapItem.logicView.blueprintDocument !== null
                           ? overlay.keymapItem.logicView.blueprintDocument.path : ""
            }
        }
    }

    Connections {
        target: DeviceManager

        function onAssistantWanted(serial: string) {
            if (serial === overlay.serial)
                Qt.callLater(aiCorner.show)
        }
    }

    Connections {
        target: MediaSinks

        function onStopped(serial: string, text: string) {
            if (serial === overlay.serial)
                overlay.toast(text, "triangle-alert")
        }
    }

    TourOverlay {
        id: tour

        anchors.fill: parent
        objectName: "mirrorTour"
        tourKey: "mirror"
        title: qsTr("The mirror window")
        settings: AppSettings
        startWhen: overlay.Window.visibility !== Window.Hidden && overlay.Window.visibility !== Window.Minimized
                   && !overlay.mini && !overlay.editing && !overlay.startShown && floatingToolbar.visible
                   && !AppSettings.toursQuiet
        property int keymapFlips: 0
        onStarted: tour.keymapFlips = 0
        steps: [
            {
                target: keymapButton,
                optional: true,
                title: qsTr("Key mapping"),
                text: qsTr("With key mapping on, the keyboard and mouse tap the screen the way the profile says, "
                           + "which is how you play games. Turn it off to type into the phone. Try it: click it "
                           + "twice."),
                keys: keymapCommand.shortcut
            },
            {
                target: keymapMenuButton,
                title: qsTr("Key mapping options"),
                text: qsTr("Switch profiles, show or hide the key hints, and open the editor where you place the "
                           + "keys on the picture.")
            },
            {
                target: homeButton,
                title: qsTr("Back, Home and Recent apps"),
                text: qsTr("The same as the three navigation keys at the bottom of the phone."),
                keys: [backCommand.shortcut, homeCommand.shortcut, appSwitchCommand.shortcut].filter(key => key !== "")
            },
            {
                target: rotateButton,
                optional: true,
                title: qsTr("Rotate"),
                text: qsTr("Turn the picture, or let the phone rotate by itself; the window changes shape with it.")
            },
            {
                target: screenButton,
                optional: true,
                title: qsTr("Turn the phone's screen off"),
                text: qsTr("The phone's own screen goes dark while you keep mirroring and working it here. It saves "
                           + "power and keeps the screen private."),
                keys: screenCommand.shortcut
            },
            {
                target: volumeButton,
                optional: true,
                title: qsTr("Volume"),
                text: qsTr("The phone's sound plays on this computer. Change how loud it is here or mute it; the "
                           + "phone's own volume stays as it is.")
            },
            {
                target: tasksButton,
                optional: true,
                title: qsTr("Tasks"),
                text: qsTr("Run a task on this phone, such as a script that plays for you, and see or stop the "
                           + "ones that are running.")
            },
            {
                target: recordButton,
                optional: true,
                title: qsTr("Record"),
                text: qsTr("Record the picture and sound to a video. A recording also lets you test logic later "
                           + "without the phone."),
                keys: recordCommand.shortcut
            },
            {
                target: extensionPanelsButton,
                optional: true,
                title: qsTr("Extension panels"),
                text: qsTr("Extensions that come with a panel open it beside the picture from here.")
            },
            {
                target: diagnosticsButton,
                optional: true,
                title: qsTr("Diagnostics"),
                text: qsTr("Shows the frame rate, the delay and how the picture is decoded. When things stutter, "
                           + "look here first."),
                keys: diagnosticsCommand.shortcut
            },
            {
                target: fullScreenButton,
                optional: true,
                title: qsTr("Full screen"),
                text: qsTr("The picture fills the whole screen; do it again to come back."),
                keys: fullScreenCommand.shortcut !== "" ? fullScreenCommand.shortcut : "F11"
            },
            {
                target: moreButton,
                title: qsTr("More"),
                text: qsTr("The notification shade, quick settings, recordings, editing logic, the vision "
                           + "workbench, files, the small window, syncing phones and this phone's settings are in "
                           + "here. When the window is narrow, the buttons that do not fit are in here too.")
            },
            {
                target: pinButton,
                optional: true,
                title: qsTr("Pin the toolbar"),
                text: qsTr("Pinned, the toolbar stays above the picture instead of hiding until the mouse comes up.")
            },
            {
                centered: true,
                title: qsTr("Ready to play"),
                text: qsTr("To have keys tap the buttons of a game, open Edit key mapping under Key mapping options "
                           + "and drag keys onto the picture. Help can replay this tour.")
            }
        ]
        advance: {
            switch (tour.step) {
            case 1:
                return tour.keymapFlips >= 2
            }
            return false
        }

        Connections {
            target: overlay

            function onKeymapChanged() {
                if (tour.running && tour.step === 1)
                    ++tour.keymapFlips
            }
        }
    }
}
