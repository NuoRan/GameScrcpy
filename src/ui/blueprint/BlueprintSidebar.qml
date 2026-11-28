pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

Item {
    id: sidebar

    property var sections: []
    property var model: null
    property string title: qsTr("My blueprint")
    property string iconName: "workflow"
    property string tone: ""
    property var collapsed: ({})
    property var expanded: ({})
    property var currentItem: null
    property var canRename: null
    property string renaming: ""
    property var blueprintFiles: null
    property var newBlueprints: []
    property bool divided: true
    property bool scrolls: true
    readonly property string dragKey: "application/x-gamescrcpy-blueprint"
    readonly property real wantedHeight: scroller.y + column.implicitHeight + Theme.space.sm

    signal itemActivated(var item)
    signal itemContextRequested(var item, point at)
    signal deleteRequested(var item)
    signal renameRequested(var item, string name)
    signal addClicked(string section)
    signal newRequested(string kind)
    signal blueprintFileChosen(string path)

    activeFocusOnTab: true

    Keys.onDeletePressed: {
        if (sidebar.currentItem !== null && String(sidebar.currentItem.item ?? "") !== "")
            sidebar.deleteRequested(sidebar.currentItem)
    }
    Keys.onPressed: event => {
        if (event.key === Qt.Key_F2 && sidebar.currentItem !== null
                && String(sidebar.currentItem.item ?? "") !== "") {
            sidebar.startRename(sidebar.currentItem)
            event.accepted = true
        }
    }
    Keys.onUpPressed: sidebar.keyRow(-1)
    Keys.onDownPressed: sidebar.keyRow(1)
    Keys.onLeftPressed: sidebar.keyFold()
    Keys.onRightPressed: sidebar.keyUnfold()
    Keys.onReturnPressed: sidebar.keyActivate()
    Keys.onEnterPressed: sidebar.keyActivate()
    Keys.onSpacePressed: sidebar.keyActivate()

    function startRename(item: var) {
        const ask = sidebar.canRename
        if (typeof ask === "function" && !ask(item))
            return
        sidebar.currentItem = item
        sidebar.renaming = String(item.section ?? "") + "/" + String(item.item ?? "")
    }

    function finishRename(item: var, name: string) {
        if (sidebar.renaming === "")
            return
        sidebar.renaming = ""
        const typed = name.trim()
        if (typed !== "" && typed !== String(item.title ?? ""))
            sidebar.renameRequested(item, typed)
        sidebar.forceActiveFocus()
    }

    function visibleRows(): var {
        const rows = []
        for (const sectionData of sidebar.sections ?? []) {
            const sectionKey = String(sectionData.key ?? "")
            rows.push({ section: sectionKey, item: "", member: "" })
            if (sidebar.collapsed[sectionKey] === true)
                continue
            for (const itemData of sectionData.items ?? []) {
                const itemKey = String(itemData.key ?? "")
                rows.push({ section: sectionKey, item: itemKey, member: "" })
                if (sidebar.expanded[sectionKey + "/" + itemKey] !== true)
                    continue
                for (const memberData of itemData.members ?? [])
                    rows.push({ section: sectionKey, item: itemKey, member: String(memberData.key ?? "") })
            }
        }
        return rows
    }

    function rowChosen(row: var): bool {
        return sidebar.currentItem !== null
               && String(sidebar.currentItem.section ?? "") === row.section
               && String(sidebar.currentItem.item ?? "") === row.item
               && String(sidebar.currentItem.member ?? "") === row.member
    }

    function keyRow(step: int) {
        const rows = sidebar.visibleRows()
        if (rows.length === 0)
            return
        let index = -1
        for (let at = 0; at < rows.length; ++at) {
            if (sidebar.rowChosen(rows[at])) {
                index = at
                break
            }
        }
        const next = index === -1
                ? (step > 0 ? 0 : rows.length - 1)
                : Math.min(rows.length - 1, Math.max(0, index + step))
        sidebar.currentItem = rows[next]
    }

    function keyFold() {
        const row = sidebar.currentItem
        if (row === null)
            return
        const sectionKey = String(row.section ?? "")
        const itemKey = String(row.item ?? "")
        if (itemKey === "") {
            if (sidebar.collapsed[sectionKey] !== true)
                sidebar.toggleSection(sectionKey)
        } else if (String(row.member ?? "") === "" && sidebar.expanded[sectionKey + "/" + itemKey] === true) {
            sidebar.toggleItem(sectionKey + "/" + itemKey)
        }
    }

    function keyUnfold() {
        const row = sidebar.currentItem
        if (row === null)
            return
        const sectionKey = String(row.section ?? "")
        const itemKey = String(row.item ?? "")
        if (itemKey === "") {
            if (sidebar.collapsed[sectionKey] === true)
                sidebar.toggleSection(sectionKey)
        } else if (String(row.member ?? "") === "" && sidebar.expanded[sectionKey + "/" + itemKey] !== true) {
            sidebar.toggleItem(sectionKey + "/" + itemKey)
        }
    }

    function sectionDataOf(key: string): var {
        for (const candidate of sidebar.sections ?? []) {
            if (String(candidate.key ?? "") === key)
                return candidate
        }
        return null
    }

    function itemDataOf(row: var): var {
        const sectionData = sidebar.sectionDataOf(String(row.section ?? ""))
        if (sectionData === null)
            return null
        for (const candidate of sectionData.items ?? []) {
            if (String(candidate.key ?? "") === String(row.item ?? ""))
                return candidate
        }
        return null
    }

    function payloadOf(row: var): var {
        const itemKey = String(row.item ?? "")
        if (itemKey === "")
            return null
        const itemData = sidebar.itemDataOf(row)
        if (itemData === null)
            return null
        if (String(row.member ?? "") !== "") {
            const memberData = (itemData.members ?? []).find(entry =>
                String(entry.key ?? "") === String(row.member ?? ""))
            if (memberData === undefined)
                return null
            return { section: row.section, item: itemKey, member: String(row.member ?? ""),
                     place: memberData.place ?? itemData.place ?? "",
                     placeSet: memberData.placeSet ?? "",
                     title: memberData.title ?? "", icon: "" }
        }
        return { section: row.section, item: itemKey, member: "",
                 place: itemData.place ?? "", placeSet: itemData.placeSet ?? "",
                 title: itemData.title ?? "", icon: itemData.icon ?? "" }
    }

    function keyActivate() {
        const row = sidebar.currentItem
        if (row === null)
            return
        const itemKey = String(row.item ?? "")
        if (itemKey === "") {
            sidebar.toggleSection(String(row.section ?? ""))
            return
        }
        const payload = sidebar.payloadOf(row)
        if (payload !== null)
            sidebar.activate(payload)
    }

    function findByObjectName(from: Item, wanted: string): Item {
        for (let at = 0; at < from.children.length; ++at) {
            const child = from.children[at]
            if (child.objectName === wanted)
                return child
            const found = sidebar.findByObjectName(child, wanted)
            if (found !== null)
                return found
        }
        return null
    }

    function rowItemOf(row: var): Item {
        const member = String(row.member ?? "")
        const wanted = member !== ""
                ? "bpMember_" + row.section + "_" + row.item + "_" + member
                : String(row.item ?? "") !== ""
                  ? "bpItem_" + row.section + "_" + row.item
                  : "bpSection_" + row.section
        return sidebar.findByObjectName(column, wanted)
    }

    function ensureRowVisible(row: var) {
        const item = sidebar.rowItemOf(row)
        if (item === null)
            return
        const at = item.mapToItem(scroller.contentItem, 0, 0)
        const top = at.y - Theme.space.sm
        const bottom = at.y + item.height + Theme.space.sm
        if (top < scroller.contentY) {
            scroller.contentY = Math.max(0, top)
        } else if (bottom > scroller.contentY + scroller.height) {
            const most = Math.max(0, scroller.contentHeight - scroller.height)
            scroller.contentY = Math.min(most, bottom - scroller.height)
        }
    }

    function sectionOf(key: string): var {
        for (const candidate of sidebar.sections ?? []) {
            if ((candidate.key ?? "") === key)
                return candidate
        }
        return ({})
    }

    function anchorOf(key: string): point {
        for (const child of column.children) {
            const header = child.children.length > 0 ? child.children[0] : null
            if (header !== null && header.objectName === "bpSection_" + key)
                return header.mapToItem(null, header.width + Theme.space.sm, 0)
        }
        return sidebar.mapToItem(null, sidebar.width + Theme.space.sm, 0)
    }

    function toggleSection(key: string) {
        const next = Object.assign({}, collapsed)
        next[key] = !(collapsed[key] === true)
        collapsed = next
    }

    function toggleItem(key: string) {
        const next = Object.assign({}, expanded)
        next[key] = !(expanded[key] === true)
        expanded = next
    }

    function activate(payload: var) {
        const key = String(payload.item ?? "")
        if (key.startsWith("codeDef:")) {
            const parts = key.substring(8).split(":")
            typeEditor.showType(parts.slice(1).join(":"))
            return
        }
        if (key.startsWith("def:")) {
            typeEditor.showType(key.substring(4))
            return
        }
        if (key.startsWith("dispatcher:")) {
            typeEditor.showType(key.substring(11))
            return
        }
        sidebar.itemActivated(payload)
    }

    function addTo(key: string) {
        if (model === null) {
            sidebar.addClicked(key)
            return
        }
        const found = sidebar.sectionOf(key)
        const action = found.action ?? ""
        const kind = found.kind ?? sidebar.kindOf(key)
        if (action === "newVariable" || (action === "" && key === "vars")) {
            model.newVariable()
            return
        }
        if (kind === "" || (action !== "" && action !== "addType")) {
            sidebar.addClicked(key)
            return
        }
        const made = model.addType(kind, "")
        const problem = String(made.problem ?? "")
        if (problem !== "") {
            sidebar.showTip(problem, Qt.point(sidebar.width / 2, Theme.size.outlineRow * 2))
            return
        }
        const madeKey = String(made.key ?? "")
        if (madeKey.startsWith("def:"))
            typeEditor.showType(madeKey.substring(4))
    }

    function kindOf(key: string): string {
        switch (key) {
        case "structs":
            return "struct"
        case "enums":
            return "enum"
        case "classes":
            return "class"
        case "functions":
            return "function"
        case "macros":
            return "macro"
        case "events":
            return "event"
        case "dispatchers":
            return "dispatcher"
        case "graphs":
        case "pages":
            return "graph"
        case "machines":
            return "machine"
        default:
            return ""
        }
    }

    function dotColor(item: var): color {
        const type = String(item.type ?? "")
        if (type !== "")
            return BlueprintLook.pin(BlueprintLook.typeTone(type, String(item.container ?? "")))
        switch (String(item.dot ?? "")) {
        case "global":
            return Theme.colors.bpCustomTint
        case "event":
            return Theme.colors.bpEventTint
        case "variable":
            return Theme.colors.accent
        case "local":
            return Theme.colors.textTertiary
        }
        return Theme.colors.success
    }

    function startDrag(payload: var, scene: point) {
        ghost.payload = { section: payload.section, item: payload.item, member: payload.member,
                          mode: payload.mode ?? "", place: payload.place ?? "",
                          placeSet: payload.placeSet ?? "" }
        ghost.label = payload.title ?? ""
        ghost.iconName = payload.icon ?? ""
        moveDrag(scene)
        ghost.Drag.active = true
    }

    function moveDrag(scene: point) {
        const layer = ghost.parent
        const at = layer ? layer.mapFromItem(null, scene.x, scene.y) : scene
        ghost.x = at.x - ghost.Drag.hotSpot.x
        ghost.y = at.y - ghost.Drag.hotSpot.y
    }

    function endDrag(drop: bool) {
        if (!ghost.Drag.active)
            return
        if (drop)
            ghost.Drag.drop()
        else
            ghost.Drag.cancel()
        ghost.Drag.active = false
    }

    function showTip(text: string, at: point) {
        tip.text = text
        tip.x = at.x - tip.width / 2
        tip.y = at.y - tip.height - Theme.space.xs
        tip.wanted = true
    }

    function hideTip() {
        tip.wanted = false
    }

    objectName: "bpSidebar"
    implicitWidth: Theme.size.workbenchLeft
    implicitHeight: sidebar.wantedHeight

    Accessible.role: Accessible.Tree
    Accessible.name: title

    component Grip: MouseArea {
        id: grip

        required property var payload
        property point origin
        property bool dragging: false
        property bool contextSeen: false
        property int modifiers: Qt.NoModifier

        signal dragStarted(var payload, point scene)
        signal dragMoved(point scene)
        signal dragEnded(bool drop)
        signal activated(var payload)
        signal contextRequested(var payload, point scene)

        hoverEnabled: true
        preventStealing: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: dragging ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        onPressed: mouse => {
            grip.contextSeen = mouse.button === Qt.RightButton
            grip.origin = Qt.point(mouse.x, mouse.y)
            grip.modifiers = mouse.modifiers
            grip.dragging = false
        }
        onPositionChanged: mouse => {
            if (!grip.pressed || grip.contextSeen)
                return
            const scene = grip.mapToItem(null, mouse.x, mouse.y)
            if (!grip.dragging) {
                if (Math.abs(mouse.x - grip.origin.x) + Math.abs(mouse.y - grip.origin.y)
                        < Application.styleHints.startDragDistance)
                    return
                grip.dragging = true
                const kept = Object.assign({}, grip.payload)
                const mods = mouse.modifiers !== Qt.NoModifier ? mouse.modifiers : grip.modifiers
                kept.mode = (mods & Qt.ControlModifier) !== 0 ? "get" : (mods & Qt.AltModifier) !== 0 ? "set" : ""
                grip.dragStarted(kept, scene)
                return
            }
            grip.dragMoved(scene)
        }
        onReleased: mouse => {
            if (grip.contextSeen) {
                grip.contextSeen = false
                if (Math.hypot(mouse.x - grip.origin.x, mouse.y - grip.origin.y)
                        < Application.styleHints.startDragDistance)
                    grip.contextRequested(grip.payload, grip.mapToItem(null, mouse.x, mouse.y))
                return
            }
            if (grip.dragging) {
                grip.dragging = false
                grip.dragEnded(true)
            } else {
                sidebar.currentItem = { section: grip.payload.section, item: grip.payload.item,
                                        member: grip.payload.member }
                sidebar.forceActiveFocus(Qt.MouseFocusReason)
                grip.activated({ section: grip.payload.section, item: grip.payload.item,
                                 member: grip.payload.member })
            }
        }
        onCanceled: {
            grip.contextSeen = false
            if (grip.dragging) {
                grip.dragging = false
                grip.dragEnded(false)
            }
        }
    }

    component AddButton: T.AbstractButton {
        id: add

        width: Theme.size.bpChip
        height: Theme.size.bpChip
        hoverEnabled: true
        focusPolicy: Qt.TabFocus

        contentItem: Item {
            Icon {
                anchors.centerIn: parent
                name: "plus"
                size: Theme.size.iconSmall
                color: add.hovered ? Theme.colors.textPrimary : Theme.colors.textSecondary
            }
        }

        background: StateLayer {
            radius: Theme.radius.sm
            hovered: add.hovered
            pressed: add.down
        }
    }

    Rectangle {
        visible: sidebar.divided
        width: parent.width
        height: Theme.size.stroke
        color: Theme.glass.divider
    }

    Item {
        id: header

        width: parent.width
        height: Theme.space.md + Theme.size.buttonTiny + Theme.space.sm - Theme.space.xxs

        Text {
            anchors.left: parent.left
            anchors.leftMargin: Theme.space.md + Theme.space.xxs
            anchors.right: newButton.left
            anchors.rightMargin: Theme.space.sm
            anchors.verticalCenter: newButton.verticalCenter
            textFormat: Text.PlainText
            text: sidebar.title
            elide: Text.ElideRight
            color: Theme.colors.textTertiary
            font: Theme.type.micro.font
        }

        Button {
            id: newButton

            objectName: "bpNew"
            anchors.right: parent.right
            anchors.rightMargin: Theme.space.md + Theme.space.xxs
            y: Theme.space.md
            tiny: true
            tone: "ghost"
            iconName: "plus"
            description: qsTr("Create a file")
            toolTip: description
            onClicked: {
                const ask = sidebar.blueprintFiles
                const found = typeof ask === "function" ? (ask() ?? []) : []
                sidebar.newBlueprints = found.length > 0
                                        ? found
                                        : [{ id: "none", title: qsTr("Every blueprint here already exists"), detail: "",
                                             icon: "", path: "" }]
                const at = newButton.mapToItem(sidebar, 0, newButton.height)
                newMenu.popup(at.x, at.y)
            }
        }
    }

    Menu {
        id: newMenu

        objectName: "bpNewMenu"

        Menu {
            id: blueprintMenu

            objectName: "bpNewBlueprintMenu"
            title: qsTr("Blueprint")

            Instantiator {
                model: sidebar.newBlueprints

                delegate: MenuItem {
                    id: newBlueprint

                    required property var modelData

                    objectName: "bpNewBlueprint_" + String(newBlueprint.modelData.id ?? "")
                    iconName: String(newBlueprint.modelData.icon ?? "")
                    text: String(newBlueprint.modelData.title ?? "")
                    description: String(newBlueprint.modelData.detail ?? "")
                    enabled: String(newBlueprint.modelData.path ?? "") !== ""
                    onTriggered: sidebar.blueprintFileChosen(String(newBlueprint.modelData.path ?? ""))
                }

                onObjectAdded: (index, object) => blueprintMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => blueprintMenu.removeItem(object)
            }
        }

        MenuItem {
            objectName: "bpNewLibrary"
            iconName: "layers"
            text: qsTr("Blueprint function library")
            onTriggered: sidebar.newRequested("library")
        }

        MenuItem {
            objectName: "bpNewInterface"
            iconName: "plug"
            text: qsTr("Blueprint interface")
            onTriggered: sidebar.newRequested("interface")
        }

        MenuSeparator {}

        MenuItem {
            objectName: "bpNewCode"
            iconName: "code"
            text: qsTr("Code")
            onTriggered: sidebar.newRequested("code")
        }

        MenuItem {
            objectName: "bpNewCodeLibrary"
            iconName: "code"
            text: qsTr("Code function library")
            onTriggered: sidebar.newRequested("codeLibrary")
        }
    }

    Flickable {
        id: scroller

        y: header.height
        width: parent.width
        height: parent.height - y
        contentHeight: column.implicitHeight + Theme.space.sm
        interactive: sidebar.scrolls
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: column

            x: Theme.space.sm
            width: scroller.width - 2 * x

            Repeater {
                model: sidebar.sections ?? []

                delegate: Column {
                    id: section

                    required property var modelData
                    readonly property string key: modelData.key ?? ""
                    readonly property bool closed: sidebar.collapsed[key] === true
                    readonly property bool canAdd: modelData.addable === true || (modelData.action ?? "") !== ""

                    width: column.width

                    Item {
                        id: sectionRow
                        objectName: "bpSection_" + section.key
                        readonly property bool chosen: sidebar.currentItem !== null
                                                       && String(sidebar.currentItem.section ?? "") === section.key
                                                       && String(sidebar.currentItem.item ?? "") === ""
                        onChosenChanged: if (chosen) sidebar.ensureRowVisible({ section: section.key, item: "", member: "" })
                        width: parent.width
                        height: Theme.size.outlineRow

                        Accessible.role: Accessible.Button
                        Accessible.name: section.modelData.title ?? ""
                        Accessible.checkable: true
                        Accessible.checked: !section.closed
                        Accessible.onPressAction: sidebar.toggleSection(section.key)

                        Rectangle {
                            anchors.fill: parent
                            radius: Theme.radius.md
                            color: sectionRow.chosen ? Theme.colors.stateSelected
                                   : sectionArea.containsMouse ? Theme.colors.stateHover : "transparent"
                        }

                        MouseArea {
                            id: sectionArea

                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: sidebar.toggleSection(section.key)
                        }

                        Row {
                            x: Theme.space.md - Theme.space.xxs
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: Theme.space.sm

                            Icon {
                                anchors.verticalCenter: parent.verticalCenter
                                name: section.closed ? "cr" : "cd"
                                color: Theme.colors.textTertiary
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                textFormat: Text.PlainText
                                text: section.modelData.title ?? ""
                                color: Theme.colors.textSecondary
                                font: Theme.type.capStrong.font
                            }
                        }

                        Text {
                            anchors.right: parent.right
                            anchors.rightMargin: Theme.space.md - Theme.space.xxs
                            anchors.verticalCenter: parent.verticalCenter
                            visible: !section.canAdd && text !== ""
                            textFormat: Text.PlainText
                            text: section.modelData.count ?? ""
                            color: Theme.colors.textTertiary
                            font: Theme.type.cap.figures
                        }

                        AddButton {
                            id: add

                            objectName: "bpAdd_" + section.key
                            anchors.right: parent.right
                            anchors.rightMargin: Theme.space.xs
                            anchors.verticalCenter: parent.verticalCenter
                            visible: section.canAdd
                            Accessible.name: qsTr("Add to “%1”").arg(section.modelData.title ?? "")
                            onClicked: sidebar.addTo(section.key)
                            onHoveredChanged: {
                                if (add.hovered)
                                    sidebar.showTip(add.Accessible.name, add.mapToItem(sidebar, add.width / 2, 0))
                                else
                                    sidebar.hideTip()
                            }
                        }
                    }

                    Repeater {
                        model: section.closed ? [] : section.modelData.items ?? []

                        delegate: Column {
                            id: entry

                            required property var modelData
                            required property int index
                            readonly property string key: modelData.key ?? ""
                            readonly property var members: modelData.members ?? []
                            readonly property bool open: sidebar.expanded[section.key + "/" + key] === true
                            readonly property string category: modelData.category ?? ""
                            readonly property string description: modelData.description ?? ""
                            readonly property bool categoryHead: category !== "" && (index === 0
                                || (((section.modelData.items[index - 1] ?? ({})).category ?? "") !== category))

                            width: section.width

                            Text {
                                objectName: "bpCategory_" + section.key + "_" + entry.key
                                visible: entry.categoryHead
                                width: parent.width
                                topPadding: Theme.space.sm
                                bottomPadding: Theme.space.xxs
                                leftPadding: Theme.size.treeIndent
                                textFormat: Text.PlainText
                                text: entry.category
                                elide: Text.ElideRight
                                color: Theme.colors.textTertiary
                                font: Theme.type.micro.font
                            }

                            Item {
                                id: itemRow

                                readonly property bool chosen: sidebar.currentItem !== null
                                                               && String(sidebar.currentItem.section ?? "") === section.key
                                                               && String(sidebar.currentItem.item ?? "") === entry.key
                                                               && String(sidebar.currentItem.member ?? "") === ""
                                readonly property bool renamingHere: sidebar.renaming === section.key + "/" + entry.key

                                onChosenChanged: if (chosen)
                                    sidebar.ensureRowVisible({ section: section.key, item: entry.key, member: "" })
                                objectName: "bpItem_" + section.key + "_" + entry.key
                                width: parent.width
                                height: Theme.size.outlineRow

                                Accessible.role: Accessible.TreeItem
                                Accessible.name: entry.modelData.title ?? ""
                                Accessible.selected: chosen

                                Rectangle {
                                    anchors.fill: parent
                                    radius: Theme.radius.md
                                    color: itemRow.chosen ? Theme.colors.stateSelected
                                           : itemGrip.containsMouse ? Theme.colors.stateHover : "transparent"
                                }

                                Grip {
                                    id: itemGrip

                                    anchors.fill: parent
                                    payload: ({ section: section.key, item: entry.key, member: "",
                                                place: entry.modelData.place ?? "",
                                                placeSet: entry.modelData.placeSet ?? "",
                                                title: entry.modelData.title ?? "", icon: entry.modelData.icon ?? "" })
                                    onDragStarted: (payload, scene) => sidebar.startDrag(payload, scene)
                                    onDragMoved: scene => sidebar.moveDrag(scene)
                                    onDragEnded: drop => sidebar.endDrag(drop)
                                    onActivated: payload => sidebar.activate(payload)
                                    onContextRequested: (payload, scene) => sidebar.itemContextRequested(payload, scene)
                                    onContainsMouseChanged: {
                                        if (itemGrip.containsMouse && entry.description !== "")
                                            sidebar.showTip(entry.description, itemGrip.mapToItem(sidebar, itemGrip.width / 2, 0))
                                        else
                                            sidebar.hideTip()
                                    }
                                }

                                Item {
                                    x: Theme.space.sm - Theme.space.xxs
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: Theme.size.iconSmall
                                    height: width
                                    visible: entry.members.length > 0

                                    Icon {
                                        anchors.centerIn: parent
                                        name: entry.open ? "cd" : "cr"
                                        size: Theme.size.iconSmall
                                        color: Theme.colors.textTertiary
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        anchors.margins: -Theme.space.xs
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: sidebar.toggleItem(section.key + "/" + entry.key)
                                    }
                                }

                                Row {
                                    x: Theme.size.treeIndent
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: parent.width - x - Theme.space.md + Theme.space.xxs
                                    spacing: Theme.space.sm

                                    Item {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: Theme.size.icon
                                        height: width
                                        visible: (entry.modelData.icon ?? "") !== "" || (entry.modelData.dot ?? "") !== ""

                                        Icon {
                                            anchors.centerIn: parent
                                            visible: (entry.modelData.dot ?? "") === ""
                                            name: entry.modelData.icon ?? ""
                                            color: Theme.colors.textSecondary
                                        }

                                        Rectangle {
                                            anchors.centerIn: parent
                                            readonly property string kind: entry.modelData.dot ?? ""
                                            visible: kind !== ""
                                            width: Theme.size.bpMemberMark
                                            height: width
                                            radius: kind === "event" ? Theme.size.stroke : width / 2
                                            color: sidebar.dotColor(entry.modelData)
                                        }
                                    }

                                    TextField {
                                        id: renameField

                                        objectName: "bpRename_" + section.key + "_" + entry.key
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: parent.width - x
                                        visible: itemRow.renamingHere
                                        dense: true
                                        Accessible.name: qsTr("New name")
                                        onVisibleChanged: {
                                            if (!visible)
                                                return
                                            text = entry.modelData.title ?? ""
                                            forceActiveFocus()
                                            selectAll()
                                        }
                                        onAccepted: sidebar.finishRename(itemGrip.payload, text)
                                        onActiveFocusChanged: {
                                            if (!activeFocus && itemRow.renamingHere)
                                                sidebar.finishRename(itemGrip.payload, text)
                                        }
                                        Keys.onEscapePressed: {
                                            sidebar.renaming = ""
                                            sidebar.forceActiveFocus()
                                        }
                                    }

                                    Text {
                                        id: itemTitle

                                        anchors.verticalCenter: parent.verticalCenter
                                        visible: !itemRow.renamingHere
                                        width: Math.min(implicitWidth, parent.width - x - (itemBadge.visible
                                                        ? itemBadge.implicitWidth + parent.spacing : 0))
                                        textFormat: Text.PlainText
                                        text: entry.modelData.title ?? ""
                                        elide: Text.ElideRight
                                        color: entry.modelData.disabled === true ? Theme.colors.textDisabled
                                                                                 : Theme.colors.textPrimary
                                        font: Theme.type.small.font
                                    }
                                }

                                Text {
                                    id: itemBadge

                                    anchors.right: parent.right
                                    anchors.rightMargin: Theme.space.md - Theme.space.xxs
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: text !== "" && !itemRow.renamingHere
                                    textFormat: Text.PlainText
                                    text: entry.modelData.badge ?? ""
                                    color: Theme.colors.textTertiary
                                    font: Theme.type.cap.font
                                }
                            }

                            Repeater {
                                model: entry.open ? entry.members : []

                                delegate: Item {
                                    id: member

                                    required property var modelData
                                    readonly property string kind: modelData.kind ?? ""
                                    readonly property string key: modelData.key ?? ""
                                    readonly property bool chosen: sidebar.currentItem !== null
                                                                   && String(sidebar.currentItem.section ?? "") === section.key
                                                                   && String(sidebar.currentItem.item ?? "") === entry.key
                                                                   && String(sidebar.currentItem.member ?? "") === key
                                    onChosenChanged: if (chosen)
                                        sidebar.ensureRowVisible({ section: section.key, item: entry.key, member: member.key })

                                    objectName: "bpMember_" + section.key + "_" + entry.key + "_" + (modelData.key ?? "")
                                    width: entry.width
                                    height: Theme.size.outlineRow

                                    Accessible.role: Accessible.TreeItem
                                    Accessible.name: modelData.title ?? ""
                                    Accessible.selected: chosen

                                    Rectangle {
                                        anchors.fill: parent
                                        radius: Theme.radius.md
                                        color: member.chosen ? Theme.colors.stateSelected
                                               : memberGrip.containsMouse ? Theme.colors.stateHover : "transparent"
                                    }

                                    Grip {
                                        id: memberGrip

                                        anchors.fill: parent
                                        payload: ({ section: section.key, item: entry.key, member: member.modelData.key ?? "",
                                                    place: member.modelData.place ?? entry.modelData.place ?? "",
                                                    placeSet: member.modelData.placeSet ?? "",
                                                    title: member.modelData.title ?? "", icon: "" })
                                        onDragStarted: (payload, scene) => sidebar.startDrag(payload, scene)
                                        onDragMoved: scene => sidebar.moveDrag(scene)
                                        onDragEnded: drop => sidebar.endDrag(drop)
                                        onActivated: payload => {
                                            sidebar.currentItem = { section: payload.section, item: payload.item,
                                                                    member: payload.member }
                                            sidebar.forceActiveFocus(Qt.MouseFocusReason)
                                            sidebar.activate(payload)
                                        }
                                    }

                                    Rectangle {
                                        x: Theme.size.treeIndentDeep + (Theme.size.icon - width) / 2
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: Theme.size.bpMemberMark
                                        height: width
                                        radius: member.kind === "state" || member.kind === "function" ? width / 2
                                                                                                        : Theme.size.stroke
                                        color: {
                                            switch (member.kind) {
                                            case "state":
                                                return Theme.colors.success
                                            case "event":
                                                return Theme.colors.bpEventTint
                                            case "function":
                                                return Theme.colors.bpActionTint
                                            default:
                                                return Theme.colors.textSecondary
                                            }
                                        }
                                    }

                                    Text {
                                        x: Theme.size.treeIndentDeep + Theme.size.icon + Theme.space.sm
                                        width: parent.width - x - memberKind.implicitWidth - 2 * Theme.space.sm
                                        anchors.verticalCenter: parent.verticalCenter
                                        textFormat: Text.PlainText
                                        text: member.modelData.title ?? ""
                                        elide: Text.ElideRight
                                        color: Theme.colors.textPrimary
                                        font: Theme.type.small.font
                                    }

                                    Text {
                                        id: memberKind

                                        anchors.right: parent.right
                                        anchors.rightMargin: Theme.space.md - Theme.space.xxs
                                        anchors.verticalCenter: parent.verticalCenter
                                        textFormat: Text.PlainText
                                        text: (member.modelData.badge ?? "") !== "" ? member.modelData.badge
                                                                                    : BlueprintLook.memberKindName(member.kind)
                                        color: Theme.colors.textTertiary
                                        font: Theme.type.cap.font
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Tooltip {
        id: tip

        parent: sidebar
        wanted: false
    }

    TypeEditor {
        id: typeEditor

        model: sidebar.model
    }

    Item {
        id: ghost

        property var payload: null
        property string label: ""
        property string iconName: ""

        parent: T.Overlay.overlay ?? sidebar
        visible: Drag.active
        z: 1
        width: ghostRow.implicitWidth + 2 * Theme.space.md
        height: Theme.size.chipLarge

        Drag.keys: [sidebar.dragKey]
        Drag.hotSpot.x: Theme.space.md
        Drag.hotSpot.y: height / 2

        GlassPanel {
            anchors.fill: parent
            level: GlassPanel.Thick
            radius: height / 2
        }

        Rectangle {
            anchors.fill: parent
            radius: height / 2
            color: "transparent"
            border.width: Theme.size.strokeBold
            border.color: Theme.colors.accent
        }

        Row {
            id: ghostRow

            anchors.centerIn: parent
            spacing: Theme.space.sm

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: ghost.iconName !== ""
                name: ghost.iconName
                size: Theme.size.iconSmall
                color: Theme.colors.textSecondary
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: ghost.label
                color: Theme.colors.textPrimary
                font: Theme.type.smallMedium.font
            }
        }
    }
}
