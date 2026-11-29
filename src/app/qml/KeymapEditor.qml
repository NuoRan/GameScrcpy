pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import QtQuick.Dialogs
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls
import GameScrcpy.App

Item {
    id: keymapEditor

    required property string serial
    property ProfileEditor editor
    property ProfileEditSession alone: null

    signal leaveAlone()
    property rect picture
    property rect card
    property int barTop
    property bool frozen: false
    property bool snapping: true
    property bool showingNames: false
    property int ratioIndex: 0
    property real zoom: 1
    property real wheelTurn: 0
    property int browsePage: 0
    property bool noPicture: false
    property int tourBaseControls: 0
    property int tourBaseBound: 0
    readonly property int tourControls: keymapEditor.keyRows.length
    readonly property int tourBound: keymapEditor.keyRows.filter(row => row.keys !== "").length

    onLogicShownChanged: {
        if (keymapEditor.logicShown)
            tour.cancel()
    }
    onVisionShownChanged: {
        if (keymapEditor.visionShown)
            tour.cancel()
    }
    readonly property var backdropFacts: DeviceManager.backdropOf(serial)
    readonly property string backdropUrl: noPicture && backdropFacts !== null
                                          ? backdropFacts.url.toString() : ""
    readonly property bool backdropCanShoot: noPicture && backdropFacts !== null && backdropFacts.canShoot
    readonly property bool backdropShooting: noPicture && backdropFacts !== null && backdropFacts.shooting

    readonly property bool trying: editor !== null && editor.trying
    readonly property bool readOnly: editor !== null && editor.preview
    readonly property bool logicShown: editor !== null && editor.logicShown
    readonly property bool visionShown: editor !== null && editor.visionShown
    readonly property bool libraryShown: !trying && !readOnly && !logicShown && !visionShown
    readonly property var profileEntry: {
        const mirror = DeviceManager.mirrors.find(each => each.serial === keymapEditor.serial)
        const id = keymapEditor.alone !== null ? keymapEditor.alone.profileId
                                               : mirror !== undefined ? mirror.editingId ?? "" : ""
        return id === "" ? null : ProfileLibrary.entries.find(each => each.id === id) ?? null
    }
    readonly property ScriptWorkbench logicBench: editor !== null ? editor.shownLogic as ScriptWorkbench : null
    readonly property ScriptWorkbench profileLogicBench: editor !== null ? editor.logic as ScriptWorkbench : null
    readonly property LogicView logicView: logicLoader.item as LogicView
    readonly property VisionWorkbench visionBench: editor !== null ? editor.vision as VisionWorkbench : null
    readonly property VisionStage visionStage: visionLoader.item as VisionStage
    readonly property string selectionText: keymapEditor.visionShown
                                            ? (keymapEditor.visionBench !== null && keymapEditor.visionBench.selectedKind !== ""
                                               ? keymapEditor.visionBench.selectedKind + " " + keymapEditor.visionBench.selectedName
                                               : "")
                                            : keymapEditor.logicShown && keymapEditor.logicView !== null
                                            ? keymapEditor.logicView.selectionText
                                            : keymapEditor.keyRows.filter(row => keymapEditor.selectionSet[row.id] === true)
                                                  .map(row => row.name + (row.keys !== "" ? " (" + row.keys + ")" : "")
                                                       + " [" + row.id + "]").join(", ")
    readonly property bool unsaved: editor !== null && (editor.dirty || (profileLogicBench !== null
                                                                          && profileLogicBench.dirtyCount > 0))
    readonly property bool previewing: ratioIndex > 0 && !trying
    readonly property bool arranging: !trying && !previewing && !readOnly
    readonly property int toolsRoom: bench.toolsRoom
    readonly property rect view: Qt.rect(bench.canvasRect.x, bench.y + bench.canvasRect.y, bench.canvasRect.width,
                                         bench.canvasRect.height)
    readonly property rect zoomView: card.width > 0 && card.height > 0 ? card : view
    readonly property point viewCenter: Qt.point(view.x + view.width / 2, view.y + view.height / 2)
    readonly property rect shown: Qt.rect(picture.x - zoomView.x, picture.y - zoomView.y, picture.width,
                                          picture.height)
    readonly property bool pictureFillsCard: picture.width >= zoomView.width - 1
                                             && picture.height >= zoomView.height - 1
    readonly property rect dimRect: card.width > 0 && card.height > 0 && pictureFillsCard ? card : picture
    readonly property bool dimRounded: card.width <= 0 ? !noPicture : pictureFillsCard
    readonly property real dimRadius: dimRounded ? Theme.radius.pictureCard : 0
    readonly property bool scrollable: picture.width > zoomView.width + 1 || picture.height > zoomView.height + 1
    readonly property bool portrait: picture.height > picture.width
    readonly property var ratios: {
        const stretch = picture.width > 0 && picture.height > 0
                ? 9 * Math.max(picture.width, picture.height) / Math.min(picture.width, picture.height) : 16
        const named = side => portrait ? "9:" + side : side + ":9"
        return [{ text: qsTr("Phone (%1)").arg(named(Math.round(2 * stretch) / 2)), side: stretch }]
                .concat([16, 18, 19.5, 20, 21].map(side => ({ text: named(side), side: side })))
    }
    readonly property rect stage: previewing ? fitted(ratios[ratioIndex].side, shown) : shown
    readonly property var markerData: {
        if (editor === null || stage.width <= 0)
            return ({ revision: -1, markers: [] })
        const all = previewing ? editor.previewMarkers(stage.width, stage.height)
                               : editor.markers(stage.width, stage.height)
        return ({ revision: editor.contentRevision,
                  markers: trying ? all.map(marker => Object.assign({}, marker, { selected: false })) : all })
    }
    readonly property var markers: markerData.markers
    readonly property var selectionSet: {
        const set = {}
        for (const id of editor !== null ? editor.selection : [])
            set[id] = true
        return set
    }
    function selectedOf(marker: var): bool {
        return keymapEditor.selectionSet[marker.id] === true
    }
    readonly property var zoomSteps: [0.5, 0.75, 1, 1.25, 1.5, 2]
    readonly property var keyRows: editor !== null ? editor.keys : []
    readonly property var diffRows: keymapEditor.markers.filter(marker => (marker.diff ?? "") !== "")
    readonly property int selectedCount: editor !== null ? editor.selection.length : 0
    readonly property var current: {
        const chosen = markers.filter(marker => keymapEditor.selectedOf(marker))
        return chosen.length === 1 ? chosen[0] : null
    }
    readonly property var placedPoints: current !== null && ((current.component ?? "") !== "" || current.modulePoints === true
                                                             || current.type === "multiPress"
                                                             || current.type === "actionWheel")
                                        ? current.points ?? [] : []
    readonly property var currentRow: selectedCount === 1
                                     ? keyRows.find(row => keymapEditor.selectionSet[row.id] === true) ?? null : null
    readonly property real snapDistance: Theme.space.sm
    readonly property real handleMinimum: Theme.size.keyCap / 2
    readonly property real tileGap: Theme.space.xs + Theme.space.xxs
    readonly property var library: [
        { title: qsTr("Basics"), items: [
            { kind: "tap", icon: "tap", text: qsTr("Tap"), hint: qsTr("Taps quickly once"),
              tip: qsTr("Each key press taps the screen once, however long the key is held. For buttons you only touch, like jump or pick up.") },
            { kind: "hold", icon: "pointer", text: qsTr("Hold"), hint: qsTr("Held as long as the key"),
              tip: qsTr("The screen stays pressed as long as the key is held. For buttons you keep pressed, like fire, scope or crouch.") },
            { kind: "longPress", icon: "timer", text: qsTr("Long press"), hint: qsTr("Holds for a set time"),
              tip: qsTr("Each key press holds the screen for the time you set, even if the key is let go sooner. For buttons that need a long press.") },
            { kind: "turbo", icon: "zap", text: qsTr("Turbo"), hint: qsTr("Taps again and again while held"),
              tip: qsTr("While the key is held, taps the screen again and again at the rate you set. For single-shot weapons or repeated pickups.") },
            { kind: "swipe", icon: "swipe", text: qsTr("Swipe"), hint: qsTr("Swipes along a path once"),
              tip: qsTr("Each key press swipes along the path you draw on the picture.") },
            { kind: "pinch", icon: "pinch", text: qsTr("Pinch"), hint: qsTr("Zooms in or out"),
              tip: qsTr("Two keys spread or pinch two fingers, for zooming a map or a scope.") },
            { kind: "multiPress", icon: "multi", text: qsTr("Multi-press"), hint: qsTr("Holds several places at once"),
              tip: qsTr("While the key is held, several places on the screen stay pressed together, like peek and fire. Drag the dots to place them.") }
        ] },
        { title: qsTr("Movement"), items: [
            { kind: "wasd", icon: "move", text: qsTr("WASD stick"), hint: qsTr("Walk with the keyboard"),
              tip: qsTr("W A S D push the stick on the screen; the walk and sprint keys push it less or more.") },
            { kind: "rightWalk", icon: "mouse", text: qsTr("Right-click walk"), hint: qsTr("Right-click to walk there"),
              tip: qsTr("A click walks the hero toward that spot, as in MOBA games on a computer.") },
            { kind: "padStick", icon: "gamepad", text: qsTr("Gamepad stick"), hint: qsTr("Left stick pushes the stick"),
              tip: qsTr("A gamepad's stick pushes the stick on the screen.") }
        ] },
        { title: qsTr("Wheels"), items: [
            { kind: "dial", icon: "dial", text: qsTr("Direction wheel"), hint: qsTr("Slides to a wheel cell"),
              tip: qsTr("Holding the key presses the middle of the game's weapon, item or emote wheel; move the mouse toward a cell and let go to pick it.") },
            { kind: "actionWheel", icon: "wheel", text: qsTr("Action wheel"), hint: qsTr("Runs the cell you point at"),
              tip: qsTr("Holding the key opens a wheel in the middle of the picture; move the mouse toward a cell and let go to press a component, tap a spot or tell the logic.") }
        ] },
        { title: qsTr("View"), items: [
            { kind: "camera", icon: "cross", text: qsTr("View"), hint: qsTr("Mouse turns after locking"),
              tip: qsTr("After the lock key, moving the mouse turns the view. For shooters.") },
            { kind: "padCamera", icon: "gamepad", text: qsTr("Gamepad view"), hint: qsTr("Right stick turns the view"),
              tip: qsTr("A gamepad's right stick turns the view.") },
            { kind: "freeLook", icon: "eye", text: qsTr("Free look"), hint: qsTr("Hold to look around"),
              tip: qsTr("While the key is held, the mouse looks around without turning the character.") },
            { kind: "tempCursor", icon: "pointer", text: qsTr("Temporary cursor"), hint: qsTr("Shows the cursor while held"),
              tip: qsTr("While the view is locked, holding the key brings out the cursor to click on the picture; letting go locks the view again.") }
        ] },
        { title: qsTr("MOBA"), items: [
            { kind: "skill", icon: "target", text: qsTr("Skill cast"), hint: qsTr("Casts toward the pointer"),
              tip: qsTr("Press to aim toward the pointer, release or click to cast; a cancel key can call it off.") }
        ] }
    ]
    readonly property var customLibrary: {
        const tileOf = entry => ({ kind: "component:" + entry.ref, ref: entry.ref,
                                   icon: entry.icon !== "" ? entry.icon : "workflow", text: entry.name,
                                   hint: entry.description !== "" ? entry.description : qsTr("Made with logic"),
                                   tip: (entry.extensionId ?? "") !== ""
                                        ? qsTr("Comes with the extension %1. Click to copy it to your components, then place your copy. Double-click to see how it is made.").arg(entry.extension ?? "")
                                        : entry.example ? qsTr("Drag it onto the picture. Double-click to see how it is made.")
                                                        : qsTr("Drag it onto the picture. Double-click to change it."),
                                   badge: (entry.extensionId ?? "") !== "" ? "puzzle" : "",
                                   extensionId: entry.extensionId ?? "" })
        const fresh = { kind: "new", icon: "plus", text: qsTr("New component"), hint: "",
                        tip: qsTr("Make your own component. It starts with one key that taps where you place it."),
                        badge: "" }
        return [{ title: qsTr("Example components"), items: ComponentLibrary.examples.map(tileOf) },
                { title: qsTr("My components"), items: ComponentLibrary.mine.map(tileOf).concat([fresh]) }]
    }
    readonly property var extensionLibrary: [{
        title: qsTr("Extensions"),
        items: ExtensionHost.nativeBehaviors.map(entry => ({
            kind: "behavior:" + entry.module, icon: "puzzle", text: entry.title,
            hint: entry.description !== "" ? entry.description : entry.extension,
            tip: qsTr("A component from %1. Drag it onto the picture, then press the key for it.").arg(entry.extension),
            badge: "" }))
    }]
    readonly property var shownLibrary: {
        const all = library.concat(customLibrary).concat(extensionLibrary).filter(group => group.items.length > 0)
        const query = componentSearch.text.trim().toLowerCase()
        if (query === "")
            return all
        return all.map(group => ({
                                     title: group.title,
                                     items: group.items.filter(item => item.kind !== "new"
                                                               && (item.text.toLowerCase().indexOf(query) >= 0
                                                                   || item.hint.toLowerCase().indexOf(query) >= 0
                                                                   || item.kind.toLowerCase().indexOf(query) >= 0))
                                 })).filter(group => group.items.length > 0)
    }

    signal notify(string message, string icon)

    function libraryItem(type: string): var {
        for (const group of library) {
            const found = group.items.find(item => item.kind === type)
            if (found !== undefined)
                return found
        }
        return null
    }

    function customOf(ref: string): var {
        return ComponentLibrary.examples.concat(ComponentLibrary.mine).find(entry => entry.ref === ref) ?? null
    }

    function rowInfo(row: var): var {
        if ((row.component ?? "") !== "") {
            const entry = customOf(row.component ?? "")
            if (entry === null)
                return { icon: "triangle-alert", text: qsTr("Missing component"),
                         hint: qsTr("This component is no longer there") }
            return { icon: entry.icon !== "" ? entry.icon : "sparkles", text: entry.name,
                     hint: entry.description !== "" ? entry.description
                                                    : entry.example ? qsTr("Example component") : qsTr("My component") }
        }
        if (row.type === "behavior") {
            const behavior = ExtensionHost.nativeBehaviors.find(each => each.module === (row.behavior ?? ""))
            if (behavior === undefined)
                return { icon: "triangle-alert", text: qsTr("Missing extension component"),
                         hint: qsTr("Its extension is not installed or is off") }
            return { icon: "puzzle", text: behavior.title,
                     hint: behavior.description !== "" ? behavior.description : behavior.extension }
        }
        const item = libraryItem(row.type)
        return item !== null ? { icon: item.icon, text: item.text, hint: "" }
                             : { icon: "square", text: kindOfRow(row), hint: "" }
    }

    function iconOfRow(row: var): string {
        return rowInfo(row).icon
    }

    function openComponent(ref: string) {
        const problem = DeviceManager.openComponent(ref)
        if (problem !== "")
            keymapEditor.notify(problem, "triangle-alert")
    }

    function openKeyLogic(id: string) {
        if (keymapEditor.logicBench === null)
            return
        const index = keymapEditor.logicBench.openKeyFile(id)
        if (index < 0)
            return
        keymapEditor.logicBench.current = index
        keymapEditor.showView(true)
    }

    function newComponent() {
        newComponentDialog.start()
    }

    function kindOfRow(row: var): string {
        switch (row.type) {
        case "tap":
            return qsTr("Tap component")
        case "hold":
            return qsTr("Hold component")
        case "longPress":
            return qsTr("Long press component")
        case "turbo":
            return qsTr("Turbo component")
        case "wasd":
            return qsTr("WASD stick component")
        case "rightWalk":
            return qsTr("Right-click walk component")
        case "padStick":
            return qsTr("Gamepad stick component")
        case "camera":
            return qsTr("View component")
        case "padCamera":
            return qsTr("Gamepad view component")
        case "freeLook":
            return qsTr("Free look component")
        case "skill":
            return qsTr("Skill cast component")
        case "swipe":
            return qsTr("Swipe component")
        case "pinch":
            return qsTr("Pinch component")
        case "dial":
            return qsTr("Direction wheel component")
        case "multiPress":
            return qsTr("Multi-press component")
        case "tempCursor":
            return qsTr("Temporary cursor component")
        case "actionWheel":
            return qsTr("Action wheel component")
        case "behavior":
            return qsTr("Extension component")
        }
        return ""
    }

    function isStick(type: string): bool {
        return type === "wasd" || type === "rightWalk" || type === "padStick"
    }

    function isRing(type: string): bool {
        return isStick(type) || type === "skill" || type === "dial"
    }

    function fitted(side: real, area: rect): rect {
        const aspect = portrait ? 9 / side : side / 9
        const width = Math.min(area.width, area.height * aspect)
        const height = width / aspect
        return Qt.rect(area.x + (area.width - width) / 2, area.y + (area.height - height) / 2, width, height)
    }

    function insideCanvas(at: point): bool {
        return canvas.insideSurface(at.x, at.y)
    }

    function visibleCenter(): point {
        return Qt.point(canvas.surface.x + canvas.surface.width / 2,
                        canvas.surface.y + canvas.surface.height / 2)
    }

    function focusCanvas() {
        if (trying)
            DeviceManager.focusPicture(serial)
        else
            canvas.forceActiveFocus()
    }

    function stopTrying() {
        if (keymapEditor.editor !== null && keymapEditor.trying)
            keymapEditor.editor.setTrying(false)
    }

    function showView(logic: bool) {
        if (keymapEditor.editor === null)
            return
        if (!logic)
            keymapEditor.editor.showVision(false)
        if (!keymapEditor.editor.showLogic(logic))
            return
        if (logic) {
            keymapEditor.stopTrying()
            return
        }
        keymapEditor.focusCanvas()
    }

    function saveAll() {
        if (keymapEditor.alone !== null)
            keymapEditor.alone.save()
        else
            DeviceManager.saveEditing(keymapEditor.serial)
    }

    property bool screenStaged: false
    readonly property bool screenWanted: !keymapEditor.screenStaged && keymapEditor.editor !== null
                                         && /^(E1\.[2-7]|L1\.([2-9]|1[0-2]))$/.test(MirrorRequests.screen)

    function stageScreen() {
        if (keymapEditor.screenStaged || MirrorRequests.screenAnnounced || keymapEditor.editor === null)
            return
        keymapEditor.screenStaged = true
        const screen = MirrorRequests.screen
        const editor = keymapEditor.editor
        const rows = keymapEditor.keyRows
        const bound = rows.filter(row => row.keys !== "")
        if (screen.startsWith("L1.")) {
            if (screen === "L1.12") {
                const own = keymapEditor.customLibrary[0] ?? null
                if (own !== null)
                    keymapEditor.openComponent(own.ref)
                MirrorRequests.announceScreen(keymapEditor, screen)
                return
            }
            keymapEditor.showView(true)
            if (screen === "L1.2" && bound.length > 0)
                keymapEditor.openKeyLogic(bound[0].id)
            return
        }
        switch (screen) {
        case "E1.2":
            if (bound.length > 0)
                editor.select([bound[0].id])
            break
        case "E1.3":
            if (editor.conflictCount > 0)
                editor.selectConflicts()
            else
                editor.select(rows.slice(0, 3).map(row => row.id))
            break
        case "E1.4": {
            const turbo = keymapEditor.library[0].items.find(item => item.kind === "turbo")
            keymapEditor.dropComponent(turbo, Qt.point(canvas.width * 0.61, canvas.height * 0.38))
            break
        }
        case "E1.5":
            editor.setTrying(true)
            break
        case "E1.7":
            keymapEditor.browsePage = 1
            moreMenu.open()
            break
        }
        MirrorRequests.announceScreen(keymapEditor, screen)
    }

    onScreenWantedChanged: {
        if (keymapEditor.screenWanted)
            Qt.callLater(keymapEditor.stageScreen)
    }

    Component.onCompleted: {
        if (keymapEditor.screenWanted)
            Qt.callLater(keymapEditor.stageScreen)
    }

    function pasteKeys() {
        if (keymapEditor.editor === null || !keymapEditor.editor.canPaste())
            return
        const pointer = canvasMouse.containsMouse && canvas.width > 0 && canvas.height > 0
        const x = pointer ? canvasMouse.mouseX / canvas.width : 0.5
        const y = pointer ? canvasMouse.mouseY / canvas.height : 0.5
        keymapEditor.editor.pasteAt(x, y)
    }

    function setFrozen(on: bool) {
        frozen = on
        DeviceManager.setPictureFrozen(serial, on)
    }

    function zoomTo(next: real, at: point) {
        const clamped = Math.max(zoomSteps[0], Math.min(next, zoomSteps[zoomSteps.length - 1]))
        if (clamped === zoom)
            return
        zoom = clamped
        DeviceManager.zoomPicture(serial, clamped, at.x, at.y)
    }

    function zoomStep(direction: int, at: point) {
        const next = direction > 0 ? zoomSteps.find(step => step > zoom)
                                   : zoomSteps.slice().reverse().find(step => step < zoom)
        if (next !== undefined)
            zoomTo(next, at)
    }

    function copyComponent(item: var) {
        copyToMine.ask("component", item.ref, item.text)
    }

    function dropComponent(item: var, at: point) {
        if (!arranging || item.kind === "new" || (item.extensionId ?? "") !== "" || !insideCanvas(at))
            return
        editor.beginGesture()
        const added = editor.addComponent(item.kind, at.x / canvas.width, at.y / canvas.height)
        if (added.id === undefined) {
            editor.endGesture()
            return
        }
        if (added.slot !== undefined && added.slot !== "") {
            capture.beginControl(added.id, added.slot, item.text, at)
            return
        }
        editor.endGesture()
        canvas.forceActiveFocus()
    }

    onVisibleChanged: {
        if (visible) {
            canvas.forceActiveFocus()
        } else {
            capture.end()
            ghost.item = null
            saveAsDialog.close()
            restoreDialog.close()
            newComponentDialog.close()
        }
    }

    onEditorChanged: {
        frozen = false
        snapping = true
        showingNames = false
        ratioIndex = 0
        zoom = 1
        wheelTurn = 0
        if (keymapEditor.editor === null)
            tour.cancel()
    }

    onTryingChanged: {
        if (trying) {
            capture.end()
            ghost.item = null
            frozen = false
            ratioIndex = 0
            tour.cancel()
        } else {
            canvas.forceActiveFocus()
        }
    }

    Shortcut {
        sequence: "Esc"
        enabled: keymapEditor.trying && keymapEditor.visible
        onActivated: keymapEditor.stopTrying()
    }

    NewComponentDialog {
        id: newComponentDialog

        bases: keymapEditor.library.reduce((all, group) => all.concat(group.items), [])
        onCreated: ref => keymapEditor.openComponent(ref)
    }

    ExportPackageDialog {
        id: exportPackageDialog

        onFinished: (ok, message) => keymapEditor.notify(message, ok ? "puzzle" : "triangle-alert")
    }

    CopyToMineDialog {
        id: copyToMine

        onConfirmed: (kind, source, sourceName) => {
            if (ComponentLibrary.copyToMine(source) !== "")
                keymapEditor.notify(qsTr("Copied %1 to your components").arg(sourceName), "copy")
            else
                keymapEditor.notify(qsTr("%1 could not be copied").arg(sourceName), "triangle-alert")
        }
    }

    Connections {
        target: keymapEditor.editor
        enabled: keymapEditor.editor !== null

        function onDeleteAsked(uses) {
            deleteDialog.uses = uses
            deleteDialog.open()
        }
    }

    Dialog {
        id: deleteDialog

        objectName: "deleteUsedDialog"
        property int uses: 0
        title: deleteDialog.uses === 1 ? qsTr("Logic uses it in 1 place") : qsTr("Logic uses it in %1 places").arg(deleteDialog.uses)
        acceptText: qsTr("Delete those blocks too")
        alternativeText: qsTr("Delete only the component")
        rejectText: qsTr("Cancel")
        danger: true
        onAccepted: {
            if (keymapEditor.editor !== null)
                keymapEditor.editor.deleteSelection(true)
        }
        onAlternativeChosen: {
            if (keymapEditor.editor !== null)
                keymapEditor.editor.deleteSelection(false)
        }

        Text {
            width: parent.width
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: qsTr("The blocks that use it stop working. Deleting them takes the whole statements out of the logic.")
            color: Theme.colors.textSecondary
            font: Theme.type.body.font
        }
    }

    component SettingField: Column {
        id: field

        required property string label
        property string info

        width: parent ? parent.width : implicitWidth
        spacing: Theme.space.xs + Theme.space.xxs

        Row {
            spacing: Theme.space.xs + Theme.space.xxs

            Text {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.max(0, Math.min(implicitWidth, field.width - (fieldInfo.visible ? fieldInfo.width
                                                                                             + parent.spacing : 0)))
                textFormat: Text.PlainText
                text: field.label
                elide: Text.ElideRight
                color: Theme.colors.textSecondary
                font: Theme.type.capMedium.font
            }

            InfoButton {
                id: fieldInfo

                anchors.verticalCenter: parent.verticalCenter
                visible: field.info !== ""
                title: field.label
                info: field.info
            }
        }
    }

    component ComponentTile: Rectangle {
        id: tile

        required property var modelData
        readonly property bool fresh: modelData.kind === "new"
        readonly property bool copyOnly: (modelData.extensionId ?? "") !== ""
        readonly property bool hot: tileMouse.containsMouse || tileMouse.pressed || activeFocus

        function activate() {
            if (tile.fresh)
                keymapEditor.newComponent()
            else if (tile.copyOnly)
                keymapEditor.copyComponent(tile.modelData)
            else
                keymapEditor.dropComponent(tile.modelData, keymapEditor.visibleCenter())
        }

        objectName: "componentTile"
        width: (componentList.width - keymapEditor.tileGap) / 2
        height: Theme.size.componentRow
        radius: Theme.radius.componentTile
        color: tile.fresh ? (tile.hot ? Theme.colors.stateHover : "transparent")
                          : tile.hot ? Theme.glass.cardHover : Theme.glass.card
        border.width: tile.fresh ? Theme.size.stroke : 0
        border.color: Theme.colors.strokeDefault
        enabled: keymapEditor.arranging
        opacity: enabled ? 1 : Theme.disabledOpacity
        activeFocusOnTab: true

        Accessible.role: Accessible.Button
        Accessible.name: modelData.text
        Accessible.description: modelData.hint !== "" ? modelData.hint : modelData.tip
        Accessible.onPressAction: tile.activate()

        Keys.onReturnPressed: tile.activate()
        Keys.onSpacePressed: tile.activate()

        Shadows {
            z: -1
            anchors.fill: parent
            visible: !tile.fresh
            radius: tile.radius
            specs: tile.hot ? Theme.glass.cardHoverShadow : Theme.glass.cardShadow
        }

        FocusRing {
            visible: tile.activeFocus
            baseRadius: tile.radius
        }

        Row {
            x: tile.fresh ? (tile.width - width) / 2 : Theme.space.sm + Theme.space.xxs
            width: tile.fresh ? implicitWidth : tile.width - x - Theme.space.sm
            anchors.verticalCenter: parent.verticalCenter
            spacing: tile.fresh ? Theme.space.xs + Theme.space.xxs : Theme.space.sm + Theme.size.stroke

            Icon {
                id: tileIcon

                anchors.verticalCenter: parent.verticalCenter
                name: tile.modelData.icon
                size: tile.fresh ? Theme.size.icon : Theme.size.iconTile
                color: Theme.colors.textSecondary
            }

            Text {
                objectName: tile.fresh ? "newComponent" : "componentName"
                anchors.verticalCenter: parent.verticalCenter
                width: tile.fresh ? implicitWidth : parent.width - tileIcon.width - parent.spacing
                textFormat: Text.PlainText
                text: tile.modelData.text
                elide: Text.ElideRight
                color: tile.fresh ? Theme.colors.textSecondary : Theme.colors.textPrimary
                font: Theme.type.small.font
            }
        }

        Icon {
            objectName: "componentBadge"
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: Theme.space.xs
            visible: (tile.modelData.badge ?? "") !== ""
            name: tile.modelData.badge ?? ""
            size: Theme.size.iconTiny
            color: Theme.toneInk("teal")
        }

        Tooltip {
            objectName: "componentTip"
            text: tile.modelData.text
            detail: (tile.modelData.tip ?? "") !== "" ? tile.modelData.tip : (tile.modelData.hint ?? "")
            wanted: tileMouse.containsMouse && !tileMouse.pressed && detail !== ""
        }

        MouseArea {
            id: tileMouse

            property point pressAt
            property bool dragging: false

            anchors.fill: parent
            hoverEnabled: true
            preventStealing: true
            cursorShape: tile.fresh || tile.copyOnly ? Qt.PointingHandCursor
                                                     : dragging ? Qt.ClosedHandCursor : Qt.OpenHandCursor

            onWheel: wheel => wheel.accepted = false

            onPressed: mouse => {
                capture.end()
                pressAt = Qt.point(mouse.x, mouse.y)
                dragging = false
            }
            onPositionChanged: mouse => {
                if (!pressed || tile.fresh || tile.copyOnly)
                    return
                if (!dragging && Math.hypot(mouse.x - pressAt.x, mouse.y - pressAt.y)
                        < Application.styleHints.startDragDistance)
                    return
                dragging = true
                ghost.item = tile.modelData
                ghost.at = mapToItem(keymapEditor, mouse.x, mouse.y)
            }
            onReleased: mouse => {
                const at = mapToItem(canvas, mouse.x, mouse.y)
                const wasDragging = dragging
                dragging = false
                ghost.item = null
                if (wasDragging)
                    keymapEditor.dropComponent(tile.modelData, at)
                else if (tile.fresh && containsMouse)
                    keymapEditor.newComponent()
            }
            onCanceled: {
                dragging = false
                ghost.item = null
            }

            TapHandler {
                onSingleTapped: {
                    if (tile.copyOnly)
                        keymapEditor.copyComponent(tile.modelData)
                }
                onDoubleTapped: {
                    if ((tile.modelData.ref ?? "") !== "")
                        keymapEditor.openComponent(tile.modelData.ref)
                    else if (!tile.fresh)
                        keymapEditor.notify(qsTr("This component is built in. Drag it onto the picture, or make a "
                                                 + "component of your own to change how it works."), "info")
                }
            }

            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: {
                    if ((tile.modelData.ref ?? "").startsWith("mine/") || tile.copyOnly)
                        tileMenu.openAt(tile, 0, tile.height + Theme.space.xs)
                }
            }
        }

        Menu {
            id: tileMenu

            objectName: "componentTileMenu"
            MenuItem {
                objectName: "copyComponentToMine"
                visible: tile.copyOnly
                iconName: "copy"
                text: qsTr("Copy to my components")
                onTriggered: keymapEditor.copyComponent(tile.modelData)
            }

            MenuItem {
                objectName: "exportComponentPackage"
                visible: !tile.copyOnly
                iconName: "puzzle"
                text: qsTr("Export as extension package…")
                onTriggered: exportPackageDialog.start("component", tile.modelData.ref, tile.modelData.text)
            }
        }
    }

    component Handle: Rectangle {
        id: handle

        property real atX
        property real atY
        property int cursor: Qt.SizeAllCursor

        readonly property bool onSurface: {
            const half = width / 2 + Theme.space.xs
            const left = Math.max(atX - half, canvas.surface.x)
            const top = Math.max(atY - half, canvas.surface.y)
            const right = Math.min(atX + half, canvas.surface.x + canvas.surface.width)
            const bottom = Math.min(atY + half, canvas.surface.y + canvas.surface.height)
            return right > left && bottom > top
        }

        signal dragged(point at)

        x: canvas.x + atX - width / 2
        y: canvas.y + atY - height / 2
        width: Theme.size.handle
        height: width
        radius: width / 2
        color: Theme.colors.knob
        border.width: Theme.size.focusRing
        border.color: Theme.colors.accent

        MouseArea {
            anchors.fill: parent
            anchors.margins: -Theme.space.xs
            enabled: handle.visible && handle.onSurface
            cursorShape: handle.cursor
            preventStealing: true
            onPressed: keymapEditor.editor.beginGesture()
            onPositionChanged: mouse => {
                if (!pressed)
                    return
                const at = mapToItem(canvas, mouse.x, mouse.y)
                handle.dragged(canvas.fitToSurface(at.x, at.y))
            }
            onReleased: keymapEditor.editor.endGesture()
            onCanceled: keymapEditor.editor.endGesture()
        }
    }

    Item {
        id: viewport

        objectName: "viewport"
        visible: !keymapEditor.logicShown && !keymapEditor.visionShown
        x: keymapEditor.zoomView.x
        y: keymapEditor.zoomView.y
        width: keymapEditor.zoomView.width
        height: keymapEditor.zoomView.height
        clip: true

        MouseArea {
            objectName: "wheelArea"
            anchors.fill: parent
            enabled: !keymapEditor.trying
            acceptedButtons: Qt.NoButton
            onWheel: wheel => {
                if (wheel.modifiers & Qt.ControlModifier) {
                    keymapEditor.wheelTurn += wheel.angleDelta.y
                    const turns = Math.trunc(keymapEditor.wheelTurn / 120)
                    if (turns !== 0) {
                        keymapEditor.wheelTurn -= 120 * turns
                        keymapEditor.zoomStep(turns, mapToItem(keymapEditor, wheel.x, wheel.y))
                    }
                    return
                }
                if (!keymapEditor.scrollable) {
                    wheel.accepted = false
                    return
                }
                const precise = wheel.pixelDelta.x !== 0 || wheel.pixelDelta.y !== 0
                const across = precise ? wheel.pixelDelta.x : wheel.angleDelta.x * Theme.size.wheelStep / 120
                const down = precise ? wheel.pixelDelta.y : wheel.angleDelta.y * Theme.size.wheelStep / 120
                const sideways = (wheel.modifiers & Qt.ShiftModifier) !== 0 && across === 0
                DeviceManager.scrollPicture(keymapEditor.serial, sideways ? -down : -across, sideways ? 0 : -down)
            }
        }

        Rectangle {
            objectName: "noPictureStage"
            visible: keymapEditor.noPicture
            x: keymapEditor.shown.x
            y: keymapEditor.shown.y
            width: keymapEditor.shown.width
            height: keymapEditor.shown.height
            color: Theme.glass.well
            border.width: Theme.size.stroke
            border.color: Theme.colors.strokeDefault

            Image {
                id: backdropImage

                objectName: "keymapBackground"
                anchors.fill: parent
                anchors.margins: Theme.size.stroke
                visible: keymapEditor.backdropUrl !== ""
                source: keymapEditor.backdropUrl
                cache: false
                asynchronous: true
                fillMode: Image.Stretch
            }

            Text {
                objectName: "noBackground"
                anchors.centerIn: parent
                width: parent.width - 2 * Theme.space.xl
                visible: keymapEditor.backdropUrl === "" || backdropImage.status === Image.Error
                horizontalAlignment: Text.AlignHCenter
                textFormat: Text.PlainText
                text: qsTr("No picture")
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
                wrapMode: Text.Wrap
            }
        }

        Rectangle {
            objectName: "canvasDim"
            visible: !keymapEditor.trying
            x: keymapEditor.dimRect.x - keymapEditor.zoomView.x
            y: keymapEditor.dimRect.y - keymapEditor.zoomView.y
            width: keymapEditor.dimRect.width
            height: keymapEditor.dimRect.height
            radius: keymapEditor.dimRadius
            color: Theme.colors.canvasDim
        }

        Rectangle {
            objectName: "previewFrame"
            visible: keymapEditor.previewing
            x: keymapEditor.stage.x - border.width
            y: keymapEditor.stage.y - border.width
            width: keymapEditor.stage.width + 2 * border.width
            height: keymapEditor.stage.height + 2 * border.width
            color: "transparent"
            border.width: Theme.size.focusRing
            border.color: Theme.colors.accent
        }

        Shape {
            id: swipePath

            readonly property var points: keymapEditor.current !== null && keymapEditor.current.path !== undefined
                                          ? keymapEditor.current.path : []
            readonly property var arrow: {
                if (points.length < 2)
                    return []
                const end = points[points.length - 1]
                const before = points[points.length - 2]
                const angle = Math.atan2(end.y - before.y, end.x - before.x)
                const back = Theme.space.md / 2 + Theme.space.xxs
                const tipX = end.x - back * Math.cos(angle)
                const tipY = end.y - back * Math.sin(angle)
                const wing = Theme.space.sm
                return [Qt.point(tipX - wing * Math.cos(angle - Math.PI / 6), tipY - wing * Math.sin(angle - Math.PI / 6)),
                        Qt.point(tipX, tipY),
                        Qt.point(tipX - wing * Math.cos(angle + Math.PI / 6), tipY - wing * Math.sin(angle + Math.PI / 6))]
            }

            objectName: "swipePath"
            visible: points.length >= 2 && !keymapEditor.trying
            x: keymapEditor.stage.x
            y: keymapEditor.stage.y

            ShapePath {
                strokeColor: Theme.colors.accent
                strokeWidth: Theme.size.focusRing
                fillColor: "transparent"

                PathPolyline {
                    path: swipePath.points.map(point => Qt.point(point.x, point.y))
                }
            }

            ShapePath {
                strokeColor: Theme.colors.accent
                strokeWidth: Theme.size.focusRing
                fillColor: "transparent"

                PathPolyline {
                    path: swipePath.arrow
                }
            }
        }

        KeyHintLayer {
            id: keyHints

            anchors.fill: parent
            hints: keymapEditor.markers
            chosen: keymapEditor.editor !== null ? keymapEditor.editor.selection : []
            picture: keymapEditor.stage
            shown: !keymapEditor.trying || AppSettings.values["keymap.hints"] !== false
            marks: !keymapEditor.trying
            names: keymapEditor.showingNames
            restingOpacity: keymapEditor.trying ? AppSettings.values["keymap.hintOpacity"] / 100 : 1
            intro: false
        }

        Rectangle {
            id: selectionFrame

            readonly property rect area: {
                if (!keymapEditor.arranging || keymapEditor.selectedCount < 2)
                    return Qt.rect(0, 0, 0, 0)
                let left = Infinity
                let top = Infinity
                let right = -Infinity
                let bottom = -Infinity
                keymapEditor.markers.forEach((marker, index) => {
                    if (!keymapEditor.selectedOf(marker))
                        return
                    const frame = keyHints.frameOf(index)
                    if (frame.width <= 0 || frame.height <= 0)
                        return
                    left = Math.min(left, frame.x)
                    top = Math.min(top, frame.y)
                    right = Math.max(right, frame.x + frame.width)
                    bottom = Math.max(bottom, frame.y + frame.height)
                })
                return right > left ? Qt.rect(left, top, right - left, bottom - top) : Qt.rect(0, 0, 0, 0)
            }

            objectName: "selectionFrame"
            visible: area.width > 0
            x: area.x - Theme.space.sm
            y: area.y - Theme.space.sm
            width: area.width + 2 * Theme.space.sm
            height: area.height + 2 * Theme.space.sm
            radius: Theme.radius.sm
            color: "transparent"
            border.width: Theme.size.stroke
            border.color: Theme.colors.accent
        }

        Shape {
            id: cameraArea

            readonly property var marker: keymapEditor.current !== null && keymapEditor.current.type === "camera"
                                          ? keymapEditor.current : null

            objectName: "cameraArea"
            visible: marker !== null
            x: keymapEditor.stage.x + (marker !== null ? marker.x - marker.rx : 0)
            y: keymapEditor.stage.y + (marker !== null ? marker.y - marker.ry : 0)
            width: marker !== null ? 2 * marker.rx : 0
            height: marker !== null ? 2 * marker.ry : 0

            ShapePath {
                strokeColor: Theme.colors.accent
                strokeWidth: Theme.size.stroke
                strokeStyle: ShapePath.DashLine
                fillColor: "transparent"
                startX: 0
                startY: 0

                PathLine { x: cameraArea.width; y: 0 }
                PathLine { x: cameraArea.width; y: cameraArea.height }
                PathLine { x: 0; y: cameraArea.height }
                PathLine { x: 0; y: 0 }
            }
        }

        Item {
            id: canvas

            property point pressAt
            property point startCenter
            property point applied
            property string pressedId
            property bool dragging: false
            property bool banding: false
            property bool adding: false
            property real guideX: -1
            property real guideY: -1
            property rect band
            property bool blocked: false
            readonly property rect surface: {
                const left = Math.max(0, -x)
                const top = Math.max(0, -y)
                const right = Math.min(width, keymapEditor.zoomView.width - x)
                const bottom = Math.min(height, keymapEditor.zoomView.height - y)
                return Qt.rect(left, top, Math.max(0, right - left), Math.max(0, bottom - top))
            }

            function insideSurface(px: real, py: real): bool {
                return px >= surface.x && px <= surface.x + surface.width
                       && py >= surface.y && py <= surface.y + surface.height
            }

            function fitToSurface(px: real, py: real): point {
                return Qt.point(Math.max(surface.x, Math.min(px, surface.x + surface.width)),
                                Math.max(surface.y, Math.min(py, surface.y + surface.height)))
            }

            function markerAt(px, py) {
                const margin = Theme.space.xs
                let wide = null
                for (let i = keymapEditor.markers.length - 1; i >= 0; --i) {
                    const marker = keymapEditor.markers[i]
                    if (keymapEditor.isRing(marker.type)) {
                        const distance = Math.hypot(px - marker.x, py - marker.y)
                        if (distance <= Theme.size.keyCap / 2 + margin)
                            return marker
                        if (wide === null && distance <= Math.max(marker.rx, Theme.size.keyCap / 2) + margin)
                            wide = marker
                        continue
                    }
                    const frame = keyHints.frameOf(i)
                    const fx = px + keymapEditor.stage.x
                    const fy = py + keymapEditor.stage.y
                    if (fx >= frame.x - margin && fx <= frame.x + frame.width + margin
                            && fy >= frame.y - margin && fy <= frame.y + frame.height + margin)
                        return marker
                }
                return wide
            }

            function replaceKeyAt(px: real, py: real): bool {
                const key = keyHints.keyAt(px + keymapEditor.stage.x, py + keymapEditor.stage.y)
                if (key === null || key.slot === "")
                    return false
                const marker = keymapEditor.markers[key.index]
                capture.beginReplace(marker.id, key.slot, key.text, marker.name, Qt.point(px, py))
                return true
            }

            function snapped(value, others) {
                let best = -1
                for (const candidate of others) {
                    if (Math.abs(candidate - value) <= keymapEditor.snapDistance
                            && (best < 0 || Math.abs(candidate - value) < Math.abs(best - value)))
                        best = candidate
                }
                return best
            }

            function drag(px, py, free) {
                let targetX = startCenter.x + px - pressAt.x
                let targetY = startCenter.y + py - pressAt.y
                guideX = -1
                guideY = -1
                if (!free && keymapEditor.snapping) {
                    const chosen = keymapEditor.editor.selection
                    const others = keymapEditor.markers.filter(marker => !keymapEditor.selectedOf(marker)
                                                               && chosen.indexOf(marker.parent ?? "") < 0)
                    const snapX = snapped(targetX, others.map(marker => marker.x).concat([width / 2]))
                    const snapY = snapped(targetY, others.map(marker => marker.y).concat([height / 2]))
                    if (snapX >= 0) {
                        targetX = snapX
                        guideX = snapX
                    }
                    if (snapY >= 0) {
                        targetY = snapY
                        guideY = snapY
                    }
                }
                const moveX = targetX - startCenter.x - applied.x
                const moveY = targetY - startCenter.y - applied.y
                if (moveX !== 0 || moveY !== 0) {
                    keymapEditor.editor.moveSelection(moveX / width, moveY / height)
                    applied = Qt.point(applied.x + moveX, applied.y + moveY)
                }
            }

            function finishBand() {
                const inside = keymapEditor.markers.filter(marker => marker.x >= band.x && marker.x <= band.x + band.width
                                                                 && marker.y >= band.y && marker.y <= band.y + band.height)
                                              .map(marker => marker.id)
                const chosen = adding ? Array.from(keymapEditor.editor.selection).concat(inside) : inside
                keymapEditor.editor.select(chosen)
            }

            objectName: "canvas"
            x: keymapEditor.stage.x
            y: keymapEditor.stage.y
            width: keymapEditor.stage.width
            height: keymapEditor.stage.height
            enabled: keymapEditor.arranging
            focus: true

            Keys.onPressed: event => {
                if (event.matches(StandardKey.Copy)) {
                    keymapEditor.editor.copySelection()
                    event.accepted = true
                    return
                }
                if (event.matches(StandardKey.Paste)) {
                    keymapEditor.pasteKeys()
                    event.accepted = true
                    return
                }
                const step = (event.modifiers & Qt.ShiftModifier) ? 10 : 1
                let dx = 0
                let dy = 0
                if (event.key === Qt.Key_Left)
                    dx = -step
                else if (event.key === Qt.Key_Right)
                    dx = step
                else if (event.key === Qt.Key_Up)
                    dy = -step
                else if (event.key === Qt.Key_Down)
                    dy = step
                else if (event.key === Qt.Key_Escape) {
                    keymapEditor.editor.select([])
                    event.accepted = true
                    return
                } else {
                    return
                }
                keymapEditor.editor.moveSelection(dx / width, dy / height)
                event.accepted = true
            }

            MouseArea {
                id: canvasMouse
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton
                hoverEnabled: true
                preventStealing: true
                cursorShape: canvas.dragging ? Qt.ClosedHandCursor
                           : containsMouse && canvas.insideSurface(mouseX, mouseY)
                             && canvas.markerAt(mouseX, mouseY) !== null ? Qt.OpenHandCursor
                           : Qt.ArrowCursor

                onPressed: mouse => {
                    canvas.forceActiveFocus()
                    canvas.blocked = !canvas.insideSurface(mouse.x, mouse.y)
                    if (canvas.blocked)
                        return
                    const hit = canvas.markerAt(mouse.x, mouse.y)
                    canvas.pressAt = Qt.point(mouse.x, mouse.y)
                    canvas.applied = Qt.point(0, 0)
                    canvas.dragging = false
                    canvas.banding = false
                    canvas.adding = (mouse.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)) !== 0
                    if (hit === null) {
                        canvas.pressedId = ""
                        canvas.band = Qt.rect(mouse.x, mouse.y, 0, 0)
                        return
                    }
                    if (canvas.adding) {
                        keymapEditor.editor.toggleSelected(hit.id)
                        canvas.pressedId = ""
                        canvas.band = Qt.rect(mouse.x, mouse.y, 0, 0)
                        return
                    }
                    if (!keymapEditor.selectedOf(hit))
                        keymapEditor.editor.select([hit.id])
                    canvas.pressedId = hit.id
                    canvas.startCenter = Qt.point(hit.x, hit.y)
                }

                onPositionChanged: mouse => {
                    if (canvas.blocked || !pressed)
                        return
                    const at = canvas.fitToSurface(mouse.x, mouse.y)
                    const far = Math.hypot(at.x - canvas.pressAt.x, at.y - canvas.pressAt.y)
                                >= Application.styleHints.startDragDistance
                    if (canvas.pressedId !== "") {
                        if (!canvas.dragging && !far)
                            return
                        if (!canvas.dragging) {
                            canvas.dragging = true
                            keymapEditor.editor.beginGesture()
                        }
                        canvas.drag(at.x, at.y, (mouse.modifiers & Qt.AltModifier) !== 0)
                        return
                    }
                    if (!canvas.banding && !far)
                        return
                    canvas.banding = true
                    canvas.band = Qt.rect(Math.min(canvas.pressAt.x, at.x), Math.min(canvas.pressAt.y, at.y),
                                          Math.abs(at.x - canvas.pressAt.x), Math.abs(at.y - canvas.pressAt.y))
                }

                onReleased: {
                    if (canvas.blocked) {
                        canvas.blocked = false
                        return
                    }
                    if (canvas.dragging)
                        keymapEditor.editor.endGesture()
                    else if (canvas.banding)
                        canvas.finishBand()
                    else if (canvas.pressedId === "" && !canvas.adding)
                        keymapEditor.editor.select([])
                    canvas.dragging = false
                    canvas.banding = false
                    canvas.pressedId = ""
                    canvas.guideX = -1
                    canvas.guideY = -1
                }

                onCanceled: {
                    canvas.blocked = false
                    if (canvas.dragging)
                        keymapEditor.editor.endGesture()
                    canvas.dragging = false
                    canvas.banding = false
                    canvas.pressedId = ""
                    canvas.guideX = -1
                    canvas.guideY = -1
                }

                TapHandler {
                    acceptedButtons: Qt.LeftButton
                    onDoubleTapped: eventPoint => {
                        if (canvas.insideSurface(eventPoint.position.x, eventPoint.position.y))
                            canvas.replaceKeyAt(eventPoint.position.x, eventPoint.position.y)
                    }
                }
            }

            Rectangle {
                objectName: "guideX"
                visible: canvas.guideX >= 0
                x: canvas.guideX
                width: Theme.size.stroke
                height: parent.height
                color: Theme.colors.accent
            }

            Rectangle {
                objectName: "guideY"
                visible: canvas.guideY >= 0
                y: canvas.guideY
                width: parent.width
                height: Theme.size.stroke
                color: Theme.colors.accent
            }

            Rectangle {
                objectName: "band"
                visible: canvas.banding
                x: canvas.band.x
                y: canvas.band.y
                width: canvas.band.width
                height: canvas.band.height
                color: Theme.colors.accentSubtle
                border.width: Theme.size.stroke
                border.color: Theme.colors.accent
            }
        }

        Handle {
            objectName: "radiusHandle"
            visible: keymapEditor.arranging && keymapEditor.current !== null
                     && keymapEditor.isRing(keymapEditor.current.type)
            atX: visible ? keymapEditor.current.x + Math.max(keymapEditor.current.rx, keymapEditor.handleMinimum) * Math.SQRT1_2 : 0
            atY: visible ? keymapEditor.current.y + Math.max(keymapEditor.current.ry, keymapEditor.handleMinimum) * Math.SQRT1_2 : 0
            cursor: Qt.SizeFDiagCursor
            onDragged: at => {
                const marker = keymapEditor.current
                const radius = Math.max(keymapEditor.handleMinimum, Math.hypot(at.x - marker.x, at.y - marker.y))
                keymapEditor.editor.setLength(marker.id, "radius", radius / canvas.width)
            }
        }

        Repeater {
            model: [{ side: 1, horizontal: true }, { side: -1, horizontal: true },
                    { side: 1, horizontal: false }, { side: -1, horizontal: false }]

            delegate: Handle {
                required property var modelData

                objectName: "areaHandle"
                visible: keymapEditor.arranging && keymapEditor.current !== null && keymapEditor.current.type === "camera"
                atX: visible ? keymapEditor.current.x + (modelData.horizontal ? modelData.side * keymapEditor.current.rx : 0) : 0
                atY: visible ? keymapEditor.current.y + (modelData.horizontal ? 0 : modelData.side * keymapEditor.current.ry) : 0
                cursor: modelData.horizontal ? Qt.SizeHorCursor : Qt.SizeVerCursor
                onDragged: at => {
                    const marker = keymapEditor.current
                    const halfWidth = modelData.horizontal ? Math.max(keymapEditor.handleMinimum, Math.abs(at.x - marker.x))
                                                           : marker.rx
                    const halfHeight = modelData.horizontal ? marker.ry
                                                            : Math.max(keymapEditor.handleMinimum, Math.abs(at.y - marker.y))
                    keymapEditor.editor.setArea(marker.id, "size", 2 * halfWidth / canvas.width, 2 * halfHeight / canvas.height)
                }
            }
        }

        Handle {
            objectName: "castHandle"
            visible: keymapEditor.arranging && keymapEditor.current !== null && keymapEditor.current.castRx !== undefined
            atX: visible ? keymapEditor.current.castX + keymapEditor.current.castRx * Math.SQRT1_2 : 0
            atY: visible ? keymapEditor.current.castY + keymapEditor.current.castRy * Math.SQRT1_2 : 0
            cursor: Qt.SizeFDiagCursor
            onDragged: at => {
                const marker = keymapEditor.current
                const radius = Math.max(keymapEditor.handleMinimum, Math.hypot(at.x - marker.castX, at.y - marker.castY))
                keymapEditor.editor.setLength(marker.id, "castRadius", radius / canvas.width)
            }
        }

        Handle {
            objectName: "sprintHandle"
            visible: keymapEditor.arranging && keymapEditor.current !== null && keymapEditor.current.sprint !== undefined
                     && keymapEditor.current.rx > 0
            atX: visible ? keymapEditor.current.x : 0
            atY: visible ? keymapEditor.current.y - keymapEditor.current.ry * keymapEditor.current.sprint : 0
            cursor: Qt.SizeVerCursor
            onDragged: at => {
                const marker = keymapEditor.current
                const reach = Math.hypot((at.x - marker.x) / marker.rx, (at.y - marker.y) / marker.ry)
                keymapEditor.editor.setValue(marker.id, "sprintScale",
                                             Math.round(Math.min(3, Math.max(1, reach)) * 20) / 20)
            }
        }

        Handle {
            objectName: "heroHandle"
            visible: keymapEditor.arranging && keymapEditor.current !== null && keymapEditor.current.castRx !== undefined
            atX: visible ? keymapEditor.current.castX : 0
            atY: visible ? keymapEditor.current.castY : 0
            onDragged: at => keymapEditor.editor.setPoint(keymapEditor.current.id, "hero", at.x / canvas.width,
                                                         at.y / canvas.height)
        }

        Repeater {
            model: swipePath.points.length

            delegate: Handle {
                required property int index
                readonly property var point: index < swipePath.points.length ? swipePath.points[index] : null

                objectName: "pathHandle"
                visible: keymapEditor.arranging && point !== null && keymapEditor.current !== null
                         && Math.hypot(point.x - keymapEditor.current.x, point.y - keymapEditor.current.y)
                            > Theme.size.keyCap / 2
                atX: point !== null ? point.x : 0
                atY: point !== null ? point.y : 0
                onDragged: at => keymapEditor.editor.setPathPoint(keymapEditor.current.id, index, at.x / canvas.width,
                                                                 at.y / canvas.height)
            }
        }

        Repeater {
            model: keymapEditor.placedPoints.length

            delegate: Handle {
                required property int index
                readonly property var point: index < keymapEditor.placedPoints.length ? keymapEditor.placedPoints[index]
                                                                                      : null

                objectName: "pointHandle"
                visible: keymapEditor.arranging && point !== null && keymapEditor.current !== null
                atX: point !== null ? point.x : 0
                atY: point !== null ? point.y : 0
                onDragged: at => keymapEditor.editor.setPlacedPoint(keymapEditor.current.id, point.name,
                                                                   at.x / canvas.width, at.y / canvas.height)
            }
        }

        KeymapDraftLayer {
            anchors.fill: parent
            editor: keymapEditor.editor
            stage: keymapEditor.stage
            active: keymapEditor.arranging
        }
    }

    Workbench {
        id: bench

        y: keymapEditor.barTop
        width: parent.width
        height: Math.max(0, parent.height - keymapEditor.barTop)
        bodyShown: !keymapEditor.logicShown && !keymapEditor.visionShown
        islands: true
        centerFace: false
        leftOpen: keymapEditor.libraryShown
        leftSize: Theme.size.workbenchLeft
        canvasInset: Theme.size.pictureCardInset
        sidebarWidth: keymapEditor.trying ? 0 : Theme.size.workbenchRight
        leftContent: [
            Item {
                id: libraryHead

                width: parent.width
                height: Theme.size.libraryHead

                Text {
                    x: Theme.size.islandPaddingH
                    anchors.verticalCenter: addComponent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("Components")
                    color: Theme.colors.textPrimary
                    font: Theme.type.head.font
                }

                Button {
                    id: addComponent

                    objectName: "addComponent"
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.size.islandPaddingH
                    y: Theme.space.md
                    tiny: true
                    tone: "ghost"
                    iconName: "plus"
                    description: qsTr("New component…")
                    toolTip: description
                    enabled: keymapEditor.arranging
                    onClicked: keymapEditor.newComponent()
                }

                SearchField {
                    id: componentSearch

                    objectName: "componentSearch"
                    x: Theme.space.md
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: Theme.space.sm + Theme.space.xxs
                    width: parent.width - 2 * Theme.space.md
                    dense: true
                    placeholderText: qsTr("Search components")
                }
            },
            Flickable {
                id: libraryView

                objectName: "library"
                anchors.fill: parent
                anchors.topMargin: libraryHead.height
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                contentHeight: componentList.implicitHeight + Theme.space.md

                T.ScrollBar.vertical: ScrollBar {
                    objectName: "libraryScrollBar"
                }

                Column {
                    id: componentList

                    x: Theme.space.md
                    width: libraryView.width - 2 * Theme.space.md

                    Repeater {
                        model: keymapEditor.shownLibrary

                        delegate: Column {
                            id: group

                            required property var modelData

                            width: componentList.width

                            Text {
                                leftPadding: Theme.space.xs
                                topPadding: Theme.space.sm + Theme.space.xxs
                                bottomPadding: Theme.space.xs + Theme.space.xxs
                                textFormat: Text.PlainText
                                text: group.modelData.title
                                color: Theme.colors.textTertiary
                                font: Theme.type.micro.font
                            }

                            Grid {
                                columns: 2
                                columnSpacing: keymapEditor.tileGap
                                rowSpacing: keymapEditor.tileGap

                                Repeater {
                                    model: group.modelData.items

                                    delegate: ComponentTile {}
                                }
                            }
                        }
                    }

                    Text {
                        objectName: "noComponent"
                        topPadding: Theme.space.md
                        width: parent.width
                        visible: keymapEditor.shownLibrary.length === 0
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        text: qsTr("No component matches “%1”").arg(componentSearch.text.trim())
                        color: Theme.colors.textSecondary
                        font: Theme.type.small.font
                    }
                }
            }
        ]

        barContent: [
            Row {
                id: previewBar

                objectName: "draftPreviewBar"
                visible: keymapEditor.readOnly
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: "bot"
                    size: Theme.size.iconSmall
                    color: Theme.colors.accentText
                }

                Text {
                    objectName: "draftPreviewNote"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, Math.max(0, modeSwitch.x - previewBar.x - Theme.size.iconSmall
                                                               - 2 * previewBar.spacing - Theme.space.sm))
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    text: qsTr("This is %1's draft, not in effect yet")
                              .arg(keymapEditor.editor !== null ? keymapEditor.editor.previewClient : "")
                    color: Theme.colors.textPrimary
                    font: Theme.type.label.font
                }

                StatusPill {
                    objectName: "draftPreviewPill"
                    anchors.verticalCenter: parent.verticalCenter
                    tone: "warn"
                    text: qsTr("Draft")
                }
            },
            Row {
                id: previewButtons

                objectName: "draftPreviewButtons"
                visible: keymapEditor.readOnly
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.xs

                Button {
                    objectName: "draftApply"
                    small: true
                    iconName: "check"
                    text: qsTr("Apply")
                    tone: "primary"
                    onClicked: DeviceManager.applyDraftPreview(keymapEditor.serial)
                }

                Button {
                    objectName: "draftDiscard"
                    small: true
                    iconName: "trash"
                    text: qsTr("Discard")
                    tone: "danger"
                    onClicked: DeviceManager.discardDraftPreview(keymapEditor.serial)
                }

                Button {
                    objectName: "draftClose"
                    small: true
                    iconName: "x"
                    text: qsTr("Close")
                    tone: "ghost"
                    onClicked: DeviceManager.closeDraftPreview(keymapEditor.serial)
                }
            },
            Row {
                id: titleRow

                readonly property bool inComponent: keymapEditor.logicShown && keymapEditor.editor !== null
                                                    && keymapEditor.editor.componentLogic

                visible: !keymapEditor.readOnly

                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                ToolbarButton {
                    id: backToProfile

                    objectName: "backToProfileLogic"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: titleRow.inComponent
                    iconName: "back"
                    text: qsTr("Back to the logic of %1").arg(keymapEditor.editor !== null
                                                              ? keymapEditor.editor.profileName : "")
                    onClicked: keymapEditor.editor.backToProfileLogic()
                }

                Tile {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !titleRow.inComponent
                    small: true
                    iconName: "layers"
                    tone: "slate"
                }

                Text {
                    objectName: "profileName"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, Math.max(0, modeSwitch.x - Theme.space.lg - saveState.width
                                                            - (conflicts.visible ? conflicts.width + titleRow.spacing : 0)
                                                            - (titleRow.inComponent ? backToProfile.width
                                                                                    : Theme.size.tileSmall)
                                                            - 3 * titleRow.spacing))
                    textFormat: Text.PlainText
                    text: keymapEditor.editor === null ? ""
                          : titleRow.inComponent ? qsTr("%1 › %2", "profile logic breadcrumb")
                                                   .arg(keymapEditor.editor.profileName)
                                                   .arg(keymapEditor.editor.componentLogicName)
                          : keymapEditor.editor.profileName
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font: Theme.type.head.font
                }

                Text {
                    id: saveState

                    objectName: "saveState"
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: keymapEditor.unsaved ? qsTr("Not saved") : qsTr("Saved")
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }

                Chip {
                    id: conflicts

                    objectName: "conflicts"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: keymapEditor.editor !== null && keymapEditor.editor.conflictCount > 0
                    tone: "bad"
                    iconName: "alert"
                    text: qsTr("%n conflict(s)", "", keymapEditor.editor !== null ? keymapEditor.editor.conflictCount : 0)

                    HoverHandler {
                        cursorShape: Qt.PointingHandCursor
                    }

                    TapHandler {
                        onTapped: {
                            keymapEditor.showView(false)
                            keymapEditor.editor.selectConflicts()
                        }
                    }
                }
            },
            SegmentedControl {
                id: modeSwitch

                objectName: "modeSwitch"
                anchors.verticalCenter: parent.verticalCenter
                x: Math.max(0, Math.min((parent.width - width) / 2, actionsRow.x - width - Theme.space.lg))
                small: true
                model: [{ text: qsTr("Picture"), icon: "image" }, { text: qsTr("Logic"), icon: "workflow" },
                        { text: qsTr("Vision"), icon: "scan",
                          enabled: keymapEditor.editor !== null && keymapEditor.editor.visionBlocked === "",
                          reason: keymapEditor.editor !== null ? keymapEditor.editor.visionBlocked : "" }]
                currentIndex: keymapEditor.visionShown ? 2 : keymapEditor.logicShown ? 1 : 0
                Accessible.name: qsTr("Edit the picture, the logic or the vision resources")
                onActivated: index => {
                    if (index === 2) {
                        if (!keymapEditor.editor.showVision(true))
                            return
                        keymapEditor.stopTrying()
                        return
                    }
                    keymapEditor.showView(index === 1)
                }
            },
            Row {
                id: actionsRow

                visible: !keymapEditor.readOnly

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                ToolbarButton {
                    objectName: "undo"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "undo"
                    text: qsTr("Undo")
                    shortcut: "Ctrl+Z"
                    enabled: keymapEditor.visionShown ? keymapEditor.visionBench !== null && keymapEditor.visionBench.canUndo
                             : keymapEditor.logicShown ? keymapEditor.logicView !== null && keymapEditor.logicView.canUndo
                                                       : keymapEditor.editor !== null && keymapEditor.editor.canUndo
                    onClicked: {
                        if (keymapEditor.visionShown)
                            keymapEditor.visionBench.undo()
                        else if (keymapEditor.logicShown)
                            keymapEditor.logicView.undo()
                        else
                            keymapEditor.editor.undo()
                    }
                }

                ToolbarButton {
                    objectName: "redo"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "redo"
                    text: qsTr("Redo")
                    shortcut: "Ctrl+Y"
                    enabled: keymapEditor.visionShown ? keymapEditor.visionBench !== null && keymapEditor.visionBench.canRedo
                             : keymapEditor.logicShown ? keymapEditor.logicView !== null && keymapEditor.logicView.canRedo
                                                       : keymapEditor.editor !== null && keymapEditor.editor.canRedo
                    onClicked: {
                        if (keymapEditor.visionShown)
                            keymapEditor.visionBench.redo()
                        else if (keymapEditor.logicShown)
                            keymapEditor.logicView.redo()
                        else
                            keymapEditor.editor.redo()
                    }
                }

                ToolbarButton {
                    objectName: "tryToggle"
                    anchors.verticalCenter: parent.verticalCenter
                    showText: true
                    iconName: "flask"
                    text: qsTr("Try")
                    visible: !keymapEditor.logicShown && !keymapEditor.visionShown
                    selected: keymapEditor.trying
                    enabled: keymapEditor.editor !== null
                    onClicked: keymapEditor.editor.setTrying(!keymapEditor.trying)
                }

                ToolbarButton {
                    objectName: "debug"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: keymapEditor.logicShown && keymapEditor.logicBench !== null
                    showText: true
                    iconName: "activity"
                    text: qsTr("Debug")
                    selected: keymapEditor.logicBench !== null && keymapEditor.logicBench.debugging
                    enabled: keymapEditor.logicBench !== null && keymapEditor.logicBench.debugReady
                    onClicked: keymapEditor.logicBench.debug(!keymapEditor.logicBench.debugging)
                }

                Repeater {
                    model: keymapEditor.alone !== null ? keymapEditor.alone.phones : []

                    delegate: Button {
                        required property var modelData

                        objectName: "applyAloneTo"
                        y: (actionsRow.height - height) / 2
                        small: true
                        iconName: "play"
                        text: qsTr("Apply to %1").arg(modelData.name)
                        onClicked: {
                            if (keymapEditor.alone.applyTo(modelData.serial))
                                keymapEditor.leaveAlone()
                        }
                    }
                }

                Button {
                    id: saveButton

                    objectName: "save"
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    focusPolicy: keymapEditor.trying ? Qt.TabFocus : Qt.StrongFocus
                    text: qsTr("Save")
                    enabled: keymapEditor.unsaved
                    onClicked: keymapEditor.saveAll()
                }

                Button {
                    objectName: "done"
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    tone: "primary"
                    focusPolicy: keymapEditor.trying ? Qt.TabFocus : Qt.StrongFocus
                    text: qsTr("Done")
                    onClicked: {
                        if (keymapEditor.alone !== null) {
                            if (keymapEditor.alone.save())
                                keymapEditor.leaveAlone()
                        } else {
                            DeviceManager.finishEditing(keymapEditor.serial, true)
                        }
                    }
                }

                ToolbarButton {
                    id: moreButton

                    readonly property var entry: keymapEditor.profileEntry
                    readonly property bool patched: entry !== null && entry.userPatch === true

                    objectName: "editorMore"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "dots"
                    text: qsTr("More")
                    selected: moreMenu.visible
                    onClicked: moreMenu.open()

                    Menu {
                        id: moreMenu

                        objectName: "editorMenu"
                        x: moreButton.width - width
                        y: moreButton.height + Theme.space.xs
                        width: Theme.size.editorMenu

                        MenuItem {
                            objectName: "visionZoomIn"
                            visible: keymapEditor.visionStage !== null
                            iconName: "plus"
                            text: qsTr("Zoom in")
                            shortcut: "Ctrl+="
                            enabled: keymapEditor.visionStage !== null
                                     && keymapEditor.visionStage.zoom
                                        < keymapEditor.visionStage.zoomSteps[keymapEditor.visionStage.zoomSteps.length - 1]
                            onTriggered: keymapEditor.visionStage.zoomStep(1)
                        }

                        MenuItem {
                            objectName: "visionZoomOut"
                            visible: keymapEditor.visionStage !== null
                            iconName: "minus"
                            text: qsTr("Zoom out")
                            shortcut: "Ctrl+-"
                            enabled: keymapEditor.visionStage !== null
                                     && keymapEditor.visionStage.zoom > keymapEditor.visionStage.zoomSteps[0]
                            onTriggered: keymapEditor.visionStage.zoomStep(-1)
                        }

                        MenuItem {
                            objectName: "visionZoomFit"
                            visible: keymapEditor.visionStage !== null
                            iconName: "fit"
                            text: qsTr("Fit the picture")
                            shortcut: keymapEditor.visionStage !== null
                                      ? qsTr("%1%").arg(Math.round(keymapEditor.visionStage.zoom * 100)) : ""
                            onTriggered: keymapEditor.visionStage.zoomTo(1)
                        }

                        MenuSeparator {
                            visible: keymapEditor.visionStage !== null
                        }

                        MenuItem {
                            objectName: "saveAs"
                            iconName: "copy"
                            text: qsTr("Save as…")
                            enabled: keymapEditor.editor !== null
                            onTriggered: saveAsDialog.start(keymapEditor.editor.profileName)
                        }

                        MenuItem {
                            objectName: "renameProfile"
                            visible: moreButton.entry !== null && !moreButton.entry.readOnly
                            iconName: "pencil"
                            text: qsTr("Rename…")
                            onTriggered: renameDialog.start(moreButton.entry.id, moreButton.entry.name)
                        }

                        MenuItem {
                            objectName: "restoreOriginal"
                            visible: moreButton.patched
                            iconName: "reset"
                            text: qsTr("Restore original…")
                            onTriggered: restoreDialog.open()
                        }

                        MenuItem {
                            objectName: "openFolder"
                            visible: keymapEditor.editor !== null && keymapEditor.editor.logicFolderReady
                            iconName: "folder"
                            text: qsTr("Open folder")
                            onTriggered: {
                                if (keymapEditor.editor !== null && !keymapEditor.editor.openLogicFolder())
                                    keymapEditor.notify(qsTr("The logic folder could not be opened"), "triangle-alert")
                            }
                        }

                        MenuItem {
                            objectName: "openExternal"
                            visible: keymapEditor.editor !== null && keymapEditor.editor.logicFolderReady
                            iconName: "ext"
                            text: qsTr("Open in external editor")
                            onTriggered: {
                                if (keymapEditor.editor !== null && !keymapEditor.editor.openLogicExternally())
                                    keymapEditor.notify(qsTr("The logic could not be opened in an external editor"),
                                                        "triangle-alert")
                            }
                        }

                        MenuSeparator {}

                        MenuItem {
                            objectName: "discard"
                            iconName: "logout"
                            danger: true
                            text: qsTr("Discard changes and exit")
                            onTriggered: {
                                if (keymapEditor.alone !== null) {
                                    keymapEditor.alone.discard()
                                    keymapEditor.leaveAlone()
                                } else {
                                    DeviceManager.finishEditing(keymapEditor.serial, false)
                                }
                            }
                        }
                    }

                    SaveAsDialog {
                        id: saveAsDialog

                        serial: keymapEditor.serial
                        session: keymapEditor.alone
                    }

                    RenameProfileDialog {
                        id: renameDialog
                    }

                    RestoreDialog {
                        id: restoreDialog

                        profileName: moreButton.entry !== null ? moreButton.entry.name : ""
                        extensionName: moreButton.entry !== null ? moreButton.entry.extensionName ?? "" : ""
                        onAccepted: DeviceManager.restoreEditing(keymapEditor.serial)
                    }
                }
            }
        ]

        toolsShown: !keymapEditor.trying
        toolsBelow: true
        toolsContent: [
            ToolbarButton {
                objectName: "zoomIn"
                iconName: "zoomin"
                text: qsTr("Zoom in")
                enabled: keymapEditor.zoom < keymapEditor.zoomSteps[keymapEditor.zoomSteps.length - 1]
                onClicked: keymapEditor.zoomStep(1, keymapEditor.viewCenter)
            },
            T.AbstractButton {
                id: zoomLevel

                objectName: "zoomLevel"
                anchors.verticalCenter: parent.verticalCenter
                implicitWidth: zoomMetrics.advanceWidth + 2 * Theme.space.xs + 2 * Theme.space.xxs
                implicitHeight: Theme.size.toolButton
                hoverEnabled: true
                text: qsTr("%1%").arg(Math.round(keymapEditor.zoom * 100))
                Accessible.name: qsTr("Zoom %1%, back to 100%").arg(Math.round(keymapEditor.zoom * 100))
                onClicked: keymapEditor.zoomTo(1, keymapEditor.viewCenter)

                background: StateLayer {
                    radius: Theme.radius.md
                    hovered: zoomLevel.hovered
                    pressed: zoomLevel.down
                }

                contentItem: Text {
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    textFormat: Text.PlainText
                    text: zoomLevel.text
                    color: Theme.colors.textSecondary
                    font: Theme.type.cap.figures
                }

                TextMetrics {
                    id: zoomMetrics

                    font: Theme.type.cap.figures
                    text: qsTr("%1%").arg(200)
                }
            },
            ToolbarButton {
                objectName: "zoomFit"
                iconName: "fit"
                text: qsTr("Fit the picture")
                onClicked: keymapEditor.zoomTo(1, keymapEditor.viewCenter)
            },
            ToolbarSeparator {},
            ToolbarButton {
                objectName: "snapToggle"
                iconName: "grid"
                text: qsTr("Snap to other keys and the center")
                selected: keymapEditor.snapping
                onClicked: keymapEditor.snapping = !keymapEditor.snapping
            },
            ToolbarButton {
                objectName: "freezeFrame"
                visible: !keymapEditor.noPicture
                showText: true
                iconName: "pause"
                text: qsTr("Freeze")
                selected: keymapEditor.frozen
                onClicked: keymapEditor.setFrozen(!keymapEditor.frozen)
            },
            ToolbarButton {
                id: backdropButton

                objectName: "backgroundPicture"
                visible: keymapEditor.noPicture
                showText: true
                iconName: "image"
                text: qsTr("Background")
                selected: keymapEditor.backdropUrl !== ""
                onClicked: backdropMenu.open()

                Menu {
                    id: backdropMenu

                    y: -height - Theme.space.sm

                    MenuItem {
                        objectName: "importBackground"
                        iconName: "import"
                        text: qsTr("Import a screenshot…")
                        onTriggered: DialogFolders.open(backdropDialog, "pictures")
                    }

                    MenuItem {
                        objectName: "shootBackground"
                        iconName: "camera"
                        enabled: keymapEditor.backdropCanShoot && !keymapEditor.backdropShooting
                        text: keymapEditor.backdropShooting ? qsTr("Taking a screenshot on the phone…")
                                                           : qsTr("Screenshot from the phone")
                        description: keymapEditor.backdropCanShoot
                                     ? qsTr("The phone asks once to allow screen recording")
                                     : qsTr("Connect GameScrcpy Companion first: scan the code in this window")
                        onTriggered: DeviceManager.shootBackground(keymapEditor.serial)
                    }

                    MenuSeparator {}

                    MenuItem {
                        objectName: "clearBackground"
                        iconName: "trash"
                        enabled: keymapEditor.backdropUrl !== ""
                        text: qsTr("Clear the background")
                        onTriggered: DeviceManager.clearBackground(keymapEditor.serial)
                    }
                }

                FileDialog {
                    id: backdropDialog

                    title: qsTr("Choose a screenshot of the game")
                    nameFilters: [qsTr("Pictures (*.png *.jpg *.jpeg)")]
                    onAccepted: {
                        DialogFolders.remember(backdropDialog, "pictures")
                        DeviceManager.importBackground(keymapEditor.serial, backdropDialog.selectedFile)
                    }
                }
            },
            ToolbarButton {
                id: viewMore

                objectName: "canvasMore"
                iconName: "dots"
                text: qsTr("More")
                selected: viewMenu.visible || keymapEditor.previewing
                onClicked: viewMenu.open()

                Menu {
                    id: viewMenu

                    y: -height - Theme.space.sm

                    MenuItem {
                        objectName: "namesToggle"
                        toggle: true
                        chosen: keymapEditor.showingNames
                        text: qsTr("Show the names under the keys")
                        onTriggered: keymapEditor.showingNames = !keymapEditor.showingNames
                    }

                    MenuSeparator {}

                    MenuLabel {
                        text: qsTr("Preview on another screen shape")
                    }

                    Instantiator {
                        model: keymapEditor.ratios

                        delegate: MenuItem {
                            required property var modelData
                            required property int index

                            objectName: "aspectChoice"
                            choice: true
                            chosen: keymapEditor.ratioIndex === index
                            text: modelData.text
                            shortcut: index > 0 ? qsTr("Preview only") : ""
                            onTriggered: keymapEditor.ratioIndex = index
                        }

                        onObjectAdded: (index, object) => viewMenu.insertItem(3 + index, object as Item)
                        onObjectRemoved: (index, object) => viewMenu.removeItem(object as Item)
                    }
                }
            }
        ]

        sidebarContent: [
            Item {
                id: sideStrip

                readonly property bool tabbed: keymapEditor.readOnly || keymapEditor.selectedCount === 0

                objectName: "sideStrip"
                width: parent.width
                height: sideTabs.y + sideTabs.height + Theme.space.xs + Theme.space.xxs
                visible: sideStrip.tabbed

                Tabs {
                    id: sideTabs

                    readonly property var pages: keymapEditor.readOnly
                                                 ? [qsTr("Changes")]
                                                 : [{ text: qsTr("Placed"), count: keymapEditor.keyRows.length },
                                                    qsTr("Profile settings")]
                    readonly property int page: keymapEditor.readOnly ? 0 : keymapEditor.browsePage

                    objectName: "sideTabs"
                    x: Theme.size.islandPaddingH
                    y: Theme.space.md
                    model: sideTabs.pages
                    currentIndex: sideTabs.page
                    onActivated: index => {
                        if (keymapEditor.selectedCount === 0)
                            keymapEditor.browsePage = index
                    }
                }
            },
            Flickable {
                objectName: "draftChanges"
                anchors.fill: parent
                anchors.topMargin: sideStrip.height
                visible: keymapEditor.readOnly
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                contentWidth: width
                contentHeight: changesColumn.implicitHeight + Theme.space.md + Theme.space.lg

                T.ScrollBar.vertical: ScrollBar {
                    objectName: "draftChangesScrollBar"
                }

                Column {
                    id: changesColumn

                    x: Theme.space.sm + Theme.space.xxs
                    y: Theme.space.xs + Theme.space.xxs
                    width: parent.width - 2 * x

                    Text {
                        objectName: "draftSummary"
                        width: parent.width
                        leftPadding: Theme.space.sm + Theme.space.xxs
                        bottomPadding: Theme.space.sm
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        text: {
                            let added = 0
                            let changed = 0
                            let removed = 0
                            for (const marker of keymapEditor.diffRows) {
                                if (marker.diff === "added")
                                    ++added
                                else if (marker.diff === "changed")
                                    ++changed
                                else if (marker.diff === "removed")
                                    ++removed
                            }
                            return qsTr("%1 added · %2 changed · %3 removed").arg(added).arg(changed).arg(removed)
                        }
                        color: Theme.colors.textPrimary
                        font: Theme.type.label.font
                    }

                    Repeater {
                        model: keymapEditor.diffRows

                        delegate: ListRow {
                            id: changedRow

                            required property var modelData

                            width: changesColumn.width
                            text: (changedRow.modelData.name ?? "") !== "" ? changedRow.modelData.name
                                                                           : changedRow.modelData.id
                            iconName: changedRow.modelData.diff === "added" ? "plus"
                                      : changedRow.modelData.diff === "changed" ? "pencil" : "minus"
                            iconColor: changedRow.modelData.diff === "added" ? Theme.colors.successText
                                       : changedRow.modelData.diff === "changed" ? Theme.colors.warningText
                                       : Theme.colors.dangerText
                        }
                    }

                    Text {
                        objectName: "draftSame"
                        width: parent.width
                        leftPadding: Theme.space.sm + Theme.space.xxs
                        visible: keymapEditor.diffRows.length === 0
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        text: qsTr("This draft has the same keys as the profile in use.")
                        color: Theme.colors.textSecondary
                        font: Theme.type.small.font
                    }
                }
            },
            Item {
                objectName: "browse"
                anchors.fill: parent
                anchors.topMargin: sideStrip.height
                visible: keymapEditor.selectedCount === 0 && !keymapEditor.readOnly

                Flickable {
                    id: keyListView

                    objectName: "keyList"
                    anchors.fill: parent
                    visible: keymapEditor.browsePage === 0
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    contentHeight: keyListColumn.implicitHeight + Theme.space.md
                    Accessible.role: Accessible.List
                    Accessible.name: qsTr("Placed")

                    T.ScrollBar.vertical: ScrollBar {
                        objectName: "keyListScrollBar"
                    }

                    Column {
                        id: keyListColumn

                        x: Theme.space.sm + Theme.space.xxs
                        y: Theme.space.xs + Theme.space.xxs
                        width: keyListView.width - 2 * x

                        Text {
                            width: parent.width
                            leftPadding: Theme.space.sm + Theme.space.xxs
                            rightPadding: Theme.space.sm + Theme.space.xxs
                            visible: keymapEditor.keyRows.length === 0
                            topPadding: Theme.space.sm
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            text: qsTr("Nothing placed yet. Drag a component from the library onto the picture.")
                            color: Theme.colors.textSecondary
                            font: Theme.type.small.font
                        }

                        Repeater {
                            model: keymapEditor.keyRows

                            delegate: ListRow {
                                id: keyRow

                                required property var modelData

                                objectName: "keyRow"
                                width: parent.width
                                depth: keyRow.modelData.depth ?? 0
                                markerSlot: true
                                marker: keyRow.modelData.conflict === true
                                        ? keyHints.conflictColor(keyRow.modelData.conflictGroup ?? 0) : "transparent"
                                current: keymapEditor.selectionSet[modelData.id] === true
                                iconName: keymapEditor.iconOfRow(keyRow.modelData)
                                text: keyRow.modelData.name
                                opacity: keyRow.modelData.enabled ? 1 : Theme.fadedOpacity
                                Accessible.role: Accessible.ListItem
                                Accessible.name: keyRow.modelData.name + " · "
                                                 + (keyRow.modelData.keys !== "" ? keyRow.modelData.keys
                                                                                 : qsTr("Not bound"))
                                Accessible.selected: current
                                onClicked: keymapEditor.editor.select([keyRow.modelData.id])
                            }
                        }
                    }
                }

                Flickable {
                    objectName: "profileSettings"
                    anchors.fill: parent
                    visible: keymapEditor.browsePage === 1
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    contentHeight: profileColumn.implicitHeight + 2 * Theme.space.md

                    T.ScrollBar.vertical: ScrollBar {}

                    Column {
                        id: profileColumn

                        readonly property var entry: keymapEditor.profileEntry
                        readonly property bool changeable: entry !== null && entry.readOnly !== true

                        x: Theme.space.lg
                        y: Theme.space.md + Theme.space.xxs
                        width: parent.width - 2 * Theme.space.lg
                        spacing: Theme.space.md

                        SettingField {
                            label: qsTr("Name")

                            TextField {
                                objectName: "profileNameField"
                                width: parent.width
                                enabled: profileColumn.changeable
                                maximumLength: 64
                                value: profileColumn.entry !== null ? profileColumn.entry.name : ""
                                Accessible.name: qsTr("Name")
                                onEdited: entered => {
                                    if (entered.trim() === "")
                                        return
                                    if (ProfileLibrary.rename(profileColumn.entry.id, entered.trim())) {
                                        errorText = ""
                                        return
                                    }
                                    const problem = ProfileLibrary.lastRenameProblem()
                                    errorText = problem !== "" ? problem : qsTr("Could not rename the profile")
                                }
                                Keys.onEscapePressed: event => {
                                    if (typed || replaced)
                                        revert()
                                    else
                                        event.accepted = false
                                }
                            }
                        }

                        SettingField {
                            label: qsTr("Linked game")

                            TextField {
                                objectName: "profileGameField"
                                width: parent.width
                                enabled: profileColumn.changeable
                                mono: true
                                placeholderText: qsTr("Package name, such as com.example.game")
                                value: profileColumn.entry !== null ? profileColumn.entry.app ?? "" : ""
                                Accessible.name: qsTr("Linked game")
                                onEdited: entered => {
                                    if (!ProfileLibrary.setApp(profileColumn.entry.id, entered.trim()))
                                        errorText = qsTr("Could not link the game")
                                }
                                Keys.onEscapePressed: event => {
                                    if (typed || replaced)
                                        revert()
                                    else
                                        event.accepted = false
                                }
                            }
                        }

                        SettingField {
                            label: qsTr("Orientation")

                            SegmentedControl {
                                objectName: "profileOrientation"
                                small: true
                                enabled: keymapEditor.editor !== null && !keymapEditor.readOnly
                                model: [qsTr("Landscape"), qsTr("Portrait")]
                                currentIndex: keymapEditor.editor !== null && keymapEditor.editor.portrait ? 1 : 0
                                Accessible.name: qsTr("Orientation")
                                onActivated: index => keymapEditor.editor.setPortrait(index === 1)
                            }
                        }

                        SettingField {
                            label: qsTr("Gamepad")
                            info: keymapEditor.editor !== null && keymapEditor.editor.gamepadPassthrough
                                  ? qsTr("The phone sees a gamepad; keys on the screen ignore it")
                                  : qsTr("Now the gamepad presses the keys on the screen")

                            SegmentedControl {
                                objectName: "gamepadMode"
                                small: true
                                enabled: keymapEditor.editor !== null && !keymapEditor.readOnly
                                model: [qsTr("Map to the keys"), qsTr("Hand it to the game")]
                                currentIndex: keymapEditor.editor !== null && keymapEditor.editor.gamepadPassthrough ? 1 : 0
                                Accessible.name: qsTr("Gamepad")
                                onActivated: index => keymapEditor.editor.setGamepadPassthrough(index === 1)
                            }
                        }

                        SettingField {
                            label: qsTr("Key hint opacity")

                            Row {
                                width: parent.width
                                spacing: Theme.space.sm + Theme.space.xxs

                                Slider {
                                    id: hintSlider

                                    objectName: "hintOpacity"
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: parent.width - hintNumber.width - parent.spacing
                                    from: 10
                                    to: 100
                                    stepSize: 5
                                    showValue: false
                                    value: AppSettings.values["keymap.hintOpacity"]
                                    Accessible.name: qsTr("Key hint opacity")
                                    onMoved: AppSettings.setValue("keymap.hintOpacity", Math.round(value))
                                }

                                NumberField {
                                    id: hintNumber

                                    anchors.verticalCenter: parent.verticalCenter
                                    width: Theme.size.hintOpacityField
                                    numbers.minimum: 10
                                    numbers.maximum: 100
                                    unit: "%"
                                    value: Math.round(hintSlider.value)
                                    Accessible.name: qsTr("Key hint opacity")
                                    onSubmitted: value => AppSettings.setValue("keymap.hintOpacity", Math.round(value))
                                }
                            }
                        }
                    }
                }
            },
            KeyProperties {
                objectName: "properties"
                anchors.fill: parent
                visible: keymapEditor.selectedCount === 1 && !keymapEditor.readOnly
                editor: keymapEditor.editor
                row: keymapEditor.currentRow
                iconName: row !== null ? keymapEditor.iconOfRow(row) : ""
                typeText: row !== null ? keymapEditor.rowInfo(row).text : ""
                typeHint: row !== null ? keymapEditor.rowInfo(row).hint : ""
                onFinished: keymapEditor.focusCanvas()
                onOpened: ref => keymapEditor.openComponent(ref)
                onLogicRequested: id => keymapEditor.openKeyLogic(id)
            },
            Column {
                objectName: "arrange"
                anchors.fill: parent
                visible: keymapEditor.selectedCount >= 2 && !keymapEditor.readOnly

                Text {
                    leftPadding: Theme.size.islandPaddingH
                    topPadding: Theme.space.md
                    bottomPadding: Theme.space.xs + Theme.space.xxs
                    textFormat: Text.PlainText
                    text: qsTr("%n selected", "", keymapEditor.selectedCount)
                    color: Theme.colors.textPrimary
                    font: Theme.type.head.font
                }

                Column {
                    x: Theme.space.lg
                    width: parent.width - 2 * Theme.space.lg
                    topPadding: Theme.space.xs
                    spacing: Theme.space.xs + Theme.space.xxs

                    FieldLabel {
                        text: qsTr("Align")
                    }

                    Row {
                        spacing: Theme.space.xs

                        Repeater {
                            model: [
                                { edge: "left", icon: "sidebar", text: qsTr("Align left") },
                                { edge: "centerX", icon: "grid", text: qsTr("Align centers across") },
                                { edge: "right", icon: "sidebar", text: qsTr("Align right") },
                                { edge: "top", icon: "panelb", text: qsTr("Align top") },
                                { edge: "centerY", icon: "grid", text: qsTr("Align centers down") },
                                { edge: "bottom", icon: "panelb", text: qsTr("Align bottom") }
                            ]

                            delegate: Button {
                                required property var modelData

                                small: true
                                iconName: modelData.icon
                                description: modelData.text
                                toolTip: modelData.text
                                onClicked: keymapEditor.editor.alignSelection(modelData.edge)
                            }
                        }
                    }

                    Item {
                        width: 1
                        height: Theme.space.sm
                    }

                    FieldLabel {
                        text: qsTr("Distribute")
                    }

                    Row {
                        spacing: Theme.space.xs

                        Button {
                            small: true
                            iconName: "move"
                            text: qsTr("Space evenly across")
                            enabled: keymapEditor.selectedCount >= 3
                            onClicked: keymapEditor.editor.distributeSelection(true)
                        }

                        Button {
                            small: true
                            iconName: "move"
                            text: qsTr("Space evenly down")
                            enabled: keymapEditor.selectedCount >= 3
                            onClicked: keymapEditor.editor.distributeSelection(false)
                        }
                    }

                    Item {
                        width: 1
                        height: Theme.space.sm
                        visible: arrangeConflicts.visible
                    }

                    Column {
                        id: arrangeConflicts

                        readonly property var clashing: keymapEditor.keyRows.filter(
                                                            row => keymapEditor.selectionSet[row.id] === true
                                                                   && row.conflict === true)

                        width: parent.width
                        visible: clashing.length > 0
                        topPadding: Theme.space.md
                        spacing: Theme.space.xs + Theme.space.xxs

                        Rectangle {
                            width: parent.width
                            height: Theme.size.stroke
                            color: Theme.glass.divider
                        }

                        FieldLabel {
                            text: qsTr("Conflicts")
                        }

                        InlineAlert {
                            objectName: "arrangeConflict"
                            width: parent.width
                            tone: "bad"
                            title: qsTr("%1 is bound to more than one key")
                                       .arg(arrangeConflicts.clashing.map(row => row.name).join(qsTr(", ", "list separator")))
                            actionText: qsTr("Select only these")
                            onActionTriggered: keymapEditor.editor.selectConflicts()
                        }
                    }
                }
            }
        ]
    }

    component FieldLabel: Text {
        textFormat: Text.PlainText
        color: Theme.colors.textSecondary
        font: Theme.type.capMedium.font
    }

    Item {
        objectName: "logicBackdrop"
        x: logicLoader.x
        y: logicLoader.y
        width: logicLoader.width
        height: logicLoader.height
        visible: keymapEditor.logicShown
        clip: true

        AmbientBackdrop {
            x: -parent.x
            y: -parent.y
            width: keymapEditor.width
            height: keymapEditor.height
            frostSource: true
        }
    }

    Loader {
        id: logicLoader

        objectName: "logicLoader"
        y: bench.y + Theme.size.workbenchBar
        width: parent.width
        height: Math.max(0, parent.height - y)
        asynchronous: true
        active: keymapEditor.logicShown
        visible: keymapEditor.logicShown && status === Loader.Ready

        sourceComponent: LogicView {
            objectName: "logicView"
            bench: keymapEditor.logicBench
            preview: keymapEditor.readOnly ? keymapEditor.editor : null
        }
    }

    Text {
        objectName: "logicLoading"
        anchors.centerIn: logicLoader
        visible: keymapEditor.logicShown && logicLoader.status !== Loader.Ready
        textFormat: Text.PlainText
        text: qsTr("Reading the logic…")
        color: Theme.colors.textTertiary
        font: Theme.type.body.font
        Accessible.role: Accessible.StaticText
        Accessible.name: text
    }

    Item {
        objectName: "visionBackdrop"
        x: visionLoader.x
        y: visionLoader.y
        width: visionLoader.width
        height: visionLoader.height
        visible: keymapEditor.visionShown
        clip: true

        AmbientBackdrop {
            x: -parent.x
            y: -parent.y
            width: keymapEditor.width
            height: keymapEditor.height
            frostSource: true
        }
    }

    Loader {
        id: visionLoader

        objectName: "visionLoader"
        y: bench.y + Theme.size.workbenchBar
        width: parent.width
        height: Math.max(0, parent.height - y)
        active: keymapEditor.visionShown && keymapEditor.visionBench !== null
        visible: keymapEditor.visionShown

        sourceComponent: VisionStage {
            barShown: false
            undoKeys: false
            bench: keymapEditor.visionBench
            onNotice: (text, tone) => keymapEditor.notify(text, tone === "info" ? "info"
                                                                : tone === "ok" ? "circle-check" : "triangle-alert")
            onSaveWanted: keymapEditor.saveAll()
        }
    }

    Connections {
        target: keymapEditor.logicView !== null ? null : keymapEditor.logicBench

        function onNotify(message: string, tone: string) {
            keymapEditor.notify(message, tone === "info" ? "info"
                                                         : tone === "ok" ? "circle-check" : "triangle-alert")
        }
    }

    Connections {
        target: keymapEditor.editor

        function onLogicActionWanted(action: string) {
            if (keymapEditor.logicView === null)
                return
            if (action === "undo")
                keymapEditor.logicView.undo()
            else if (action === "redo")
                keymapEditor.logicView.redo()
        }

        function onVisionActionWanted(action: string) {
            if (keymapEditor.visionBench === null)
                return
            if (action === "undo")
                keymapEditor.visionBench.undo()
            else if (action === "redo")
                keymapEditor.visionBench.redo()
        }
    }

    T.Popup {
        id: capture

        property string target
        property string slot
        property string targetLabel
        property string replacing
        property bool swapping: false
        property point at
        property int pendingScanCode: 0
        readonly property bool active: target !== ""
        readonly property string label: targetLabel

        function beginControl(id: string, path: string, name: string, place: point) {
            end()
            target = id
            slot = path
            targetLabel = name
            at = Qt.point(place.x + canvas.x, place.y + canvas.y)
        }

        function beginReplace(id: string, keySlot: string, keyText: string, name: string, place: point) {
            end()
            target = id
            replacing = keySlot
            swapping = keyText !== "?"
            targetLabel = swapping ? keyText : name
            at = Qt.point(place.x + canvas.x, place.y + canvas.y)
        }

        function clear() {
            target = ""
            slot = ""
            targetLabel = ""
            replacing = ""
            swapping = false
            pendingScanCode = 0
        }

        function end() {
            if (!active)
                return
            const control = target !== "" && replacing === ""
            clear()
            if (control && keymapEditor.editor !== null)
                keymapEditor.editor.endGesture()
            keymapEditor.focusCanvas()
        }

        function finish(name: string) {
            if (name === "" || keymapEditor.editor === null)
                return
            if (replacing !== "") {
                keymapEditor.editor.rebind(target, replacing, name)
                end()
                return
            }
            keymapEditor.editor.bindInput(target, slot, name)
            end()
        }

        readonly property PopupFollower follower: PopupFollower {
            target: capture
            dismissible: true
            pressOutside: PopupFollower.Closes
        }

        objectName: "capture"
        x: keymapEditor.view.x
        y: keymapEditor.view.y
        width: keymapEditor.view.width
        height: keymapEditor.view.height
        padding: 0
        modal: !capture.follower.passesInput
        dim: false
        focus: true
        closePolicy: T.Popup.CloseOnEscape
        onActiveChanged: {
            if (active)
                open()
            else
                close()
        }
        onClosed: end()

        contentItem: Item {
            focus: true

            Keys.onShortcutOverride: event => event.accepted = true
            Keys.onPressed: event => capture.press(event)
            Keys.onReleased: event => capture.release(event)
        }

        function press(event: KeyEvent) {
            event.accepted = true
            if (event.isAutoRepeat)
                return
            if (event.key === Qt.Key_Escape) {
                capture.close()
                return
            }
            if (event.key === Qt.Key_Control || event.key === Qt.Key_Shift || event.key === Qt.Key_Alt
                    || event.key === Qt.Key_Meta) {
                pendingScanCode = event.nativeScanCode
                return
            }
            pendingScanCode = 0
            finish(keymapEditor.editor.inputOfKey(event.nativeScanCode, event.modifiers))
        }

        function release(event: KeyEvent) {
            event.accepted = true
            if (event.isAutoRepeat || pendingScanCode === 0 || event.nativeScanCode !== pendingScanCode)
                return
            const scanCode = pendingScanCode
            pendingScanCode = 0
            finish(keymapEditor.editor.inputOfKey(scanCode, 0))
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onPressed: mouse => capture.finish(keymapEditor.editor.inputOfMouse(mouse.button, mouse.modifiers))
            onWheel: wheel => capture.finish(keymapEditor.editor.inputOfWheel(wheel.angleDelta.x, wheel.angleDelta.y,
                                                                               wheel.modifiers))
        }

        Rectangle {
            readonly property var marker: (keymapEditor.markers ?? []).find(each => each.id === capture.target) ?? null
            readonly property real reach: Math.max(marker !== null ? Math.max(marker.rx ?? 0, marker.ry ?? 0) : 0,
                                                   Theme.size.keyCap / 2) + Theme.space.sm

            objectName: "captureRing"
            x: capture.at.x - reach
            y: capture.at.y - reach
            width: 2 * reach
            height: width
            radius: width / 2
            color: "transparent"
            border.width: Theme.size.focusRing
            border.color: Theme.colors.accent
            opacity: Theme.reducedMotion ? 1 : Theme.disabledOpacity

            SequentialAnimation on opacity {
                running: capture.active && !Theme.reducedMotion
                loops: Animation.Infinite

                NumberAnimation {
                    from: Theme.disabledOpacity
                    to: 1
                    duration: Theme.motion.pulse / 2
                    easing.type: Easing.InOutSine
                }

                NumberAnimation {
                    from: 1
                    to: Theme.disabledOpacity
                    duration: Theme.motion.pulse / 2
                    easing.type: Easing.InOutSine
                }
            }
        }

        Connections {
            target: HardwareAccess
            enabled: capture.active

            function onInputSeen(name: string) {
                capture.finish(name)
            }
        }

        Rectangle {
            objectName: "capturePrompt"
            x: Math.max(0, Math.min(capture.at.x - width / 2, capture.width - width))
            y: Math.max(0, Math.min(capture.at.y + Theme.size.keyCapLarge / 2 + Theme.space.sm + Theme.space.xxs,
                                    capture.height - height))
            width: Math.min(promptRow.implicitWidth + Theme.space.md + Theme.space.xs + Theme.space.xxs, capture.width)
            height: Theme.size.bindCapsule
            radius: height / 2
            color: Theme.glass.thick

            Shadows {
                z: -1
                anchors.fill: parent
                radius: parent.radius
                specs: Theme.glass.floatShadow
            }

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.AllButtons
                onWheel: wheel => wheel.accepted = true
            }

            Row {
                id: promptRow

                x: Theme.space.md
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm + Theme.space.xxs

                Icon {
                    id: promptIcon

                    anchors.verticalCenter: parent.verticalCenter
                    name: "keyboard"
                    color: Theme.colors.accentText
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, capture.width - Theme.space.md - Theme.space.xs - promptIcon.width
                                    - promptSkip.implicitWidth - 2 * promptRow.spacing)
                    textFormat: Text.PlainText
                    text: capture.swapping ? qsTr("Press a key to replace “%1”").arg(capture.label)
                                           : qsTr("Press a key to bind “%1”").arg(capture.label)
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font: Theme.type.label.font
                }

                Button {
                    id: promptSkip

                    objectName: "captureSkip"
                    anchors.verticalCenter: parent.verticalCenter
                    tiny: true
                    tone: "ghost"
                    focusPolicy: Qt.NoFocus
                    text: capture.replacing !== "" ? qsTr("Cancel") : qsTr("Skip")
                    onClicked: capture.end()
                }
            }
        }
    }

    Rectangle {
        id: ghost

        property var item: null
        property point at

        objectName: "dragGhost"
        visible: item !== null
        x: at.x - width / 2
        y: at.y - height / 2
        width: ghostRow.implicitWidth + 2 * (Theme.space.sm + Theme.space.xxs)
        height: Theme.size.componentRow
        radius: Theme.radius.componentTile
        color: Theme.glass.thick
        border.width: Theme.size.strokeBold
        border.color: Theme.colors.accent

        Shadows {
            z: -1
            anchors.fill: parent
            radius: ghost.radius
            specs: Theme.glass.floatShadow
        }

        Row {
            id: ghostRow

            anchors.centerIn: parent
            spacing: Theme.space.sm + Theme.size.stroke

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: ghost.item !== null ? ghost.item.icon : ""
                size: Theme.size.iconTile
                color: Theme.colors.accentText
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: ghost.item !== null ? ghost.item.text : ""
                color: Theme.colors.textPrimary
                font: Theme.type.small.font
            }
        }
    }

    TourOverlay {
        id: tour

        anchors.fill: parent
        objectName: "keymapTour"
        tourKey: "keymap"
        title: qsTr("Editing the key mapping")
        settings: AppSettings
        startWhen: keymapEditor.editor !== null && !keymapEditor.logicShown && !keymapEditor.visionShown
                   && !keymapEditor.trying
                   && !AppSettings.toursQuiet
        steps: [
            {
                target: libraryView,
                title: qsTr("The component library"),
                text: qsTr("Tap, hold, turbo, swipe, the WASD wheel, the camera, skills… each component presses the "
                           + "screen its own way; rest the mouse on one to see what it does. Try it: drag one onto "
                           + "the picture.")
            },
            {
                target: canvas,
                title: qsTr("Place it and give it a key"),
                text: qsTr("Drag the component onto the game's button, then click it and press the key you want "
                           + "to use for it.")
            },
            {
                target: function() { return tour.findItem(keymapEditor, "properties") },
                optional: true,
                title: qsTr("Properties"),
                text: qsTr("The selected component's settings: its key, its name and how it feels, such as how fast "
                           + "a turbo taps or how far a swipe goes.")
            },
            {
                target: sideTabs,
                title: qsTr("Placed"),
                text: qsTr("Placed lists every component on the picture with its key, and marks keys that clash.")
            },
            {
                target: modeSwitch,
                title: qsTr("Picture and logic"),
                text: qsTr("Logic connects keys to a blueprint: a press can run a series of actions, check "
                           + "conditions or look for pictures on the screen. The components' own events are there "
                           + "too.")
            },
            {
                target: function() { return tour.findItem(keymapEditor, "tryToggle") },
                title: qsTr("Try the keys"),
                text: qsTr("Try these keys on the phone without leaving the editor; click again to go back to "
                           + "editing.")
            },
            {
                target: function() { return tour.findItem(keymapEditor, "undo") },
                title: qsTr("Undo and redo"),
                text: qsTr("Every change can be taken back, and brought back again."),
                keys: ["Ctrl+Z", "Ctrl+Y"]
            },
            {
                target: function() { return tour.findItem(keymapEditor, "freezeFrame") },
                optional: true,
                title: qsTr("Freeze the picture"),
                text: qsTr("When the game keeps moving, freeze the picture to line the components up with its "
                           + "buttons.")
            },
            {
                target: moreButton,
                title: qsTr("More"),
                text: qsTr("Save as, restoring the original profile, handing a gamepad to the game and discarding "
                           + "the changes are in here.")
            },
            {
                target: saveButton,
                title: qsTr("Save"),
                text: qsTr("Save writes the changes into the profile; Done saves and goes back to mirroring.")
            },
            {
                centered: true,
                title: qsTr("Ready to play"),
                text: qsTr("With the keys in place, click Done and play. For combos and smarter keys, switch to "
                           + "Logic. Help can replay this tour.")
            }
        ]
        advance: {
            switch (tour.step) {
            case 1:
                return keymapEditor.tourControls > keymapEditor.tourBaseControls
            case 2:
                return keymapEditor.tourBound > keymapEditor.tourBaseBound
            case 10:
                return keymapEditor.tourControls > keymapEditor.tourBaseControls
                       && keymapEditor.editor !== null && !keymapEditor.editor.dirty
            }
            return false
        }
        onStarted: {
            keymapEditor.tourBaseControls = keymapEditor.tourControls
            keymapEditor.tourBaseBound = keymapEditor.tourBound
        }

        function startTour() {
            tour.restart()
        }
    }
}
