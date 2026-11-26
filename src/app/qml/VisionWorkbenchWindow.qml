pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import QtQuick.Shapes
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Window {
    id: root

    required property VisionWorkbench bench
    readonly property string helpTopic: "scripts"
    property string tool: "select"
    property string fresh: ""
    property real zoom: 1
    property real panX: 0
    property real panY: 0
    property var drawing: []
    property rect band: Qt.rect(0, 0, 0, 0)
    property bool banding: false
    property bool leaving: false
    readonly property var zoomSteps: [0.25, 0.5, 0.75, 1, 1.5, 2, 3, 4]
    readonly property size picture: root.bench.pictureSize
    readonly property bool hasPicture: root.picture.width > 0 && root.picture.height > 0
    readonly property var listKinds: ["template", "color", "region", "point", "path"]
    readonly property var tools: [
        { name: "select", icon: "pointer", text: qsTr("Mouse"), tip: qsTr("Select and adjust resources"), id: "toolSelect" },
        { name: "template", icon: "image", text: qsTr("Template"), tip: qsTr("Drag a box on the frozen picture"), id: "toolTemplate" },
        { name: "region", icon: "region", text: qsTr("Region"), tip: qsTr("Drag a box"), id: "toolRegion" },
        { name: "point", icon: "point", text: qsTr("Point"), tip: qsTr("Click the picture"), id: "toolPoint" },
        { name: "path", icon: "route", text: qsTr("Path"), tip: qsTr("Click the points, double-click to finish"), id: "toolPath" },
        { name: "color", icon: "drop", text: qsTr("Color"), tip: qsTr("Click the frozen picture"), id: "toolColor" }
    ]
    readonly property int total: root.bench.templates.length + root.bench.regions.length + root.bench.points.length
                                 + root.bench.paths.length + root.bench.colors.length
    readonly property string needle: resourceSearch.text.trim().toLowerCase()
    readonly property var groupedResources: {
        const rows = []
        for (const kind of root.listKinds) {
            const items = root.listOf(kind).filter(item => root.needle === ""
                                                           || String(item.name).toLowerCase().indexOf(root.needle) >= 0)
            if (items.length === 0)
                continue
            rows.push({ header: true, kind: kind, count: items.length })
            for (const item of items)
                rows.push(item)
        }
        return rows
    }
    readonly property bool canNudge: !(root.activeFocusItem instanceof TextInput) && root.tool === "select"
                                     && root.hasPicture && (root.bench.selectedKind === "region"
                                                            || root.bench.selectedKind === "point"
                                                            || root.bench.selectedKind === "path")

    function listOf(kind: string): var {
        switch (kind) {
        case "template":
            return root.bench.templates
        case "region":
            return root.bench.regions
        case "point":
            return root.bench.points
        case "path":
            return root.bench.paths
        }
        return root.bench.colors
    }

    function px(ratio: real, span: real): int {
        return Math.round(ratio * span)
    }

    function chooseTool(name: string) {
        root.drawing = []
        root.banding = false
        root.tool = name
        if ((name === "template" || name === "color") && !root.bench.frozen)
            root.bench.setFrozen(true)
    }

    function toggleTool(name: string) {
        root.chooseTool(name === root.tool ? "select" : name)
    }

    function zoomTo(value: real) {
        root.zoom = Math.max(root.zoomSteps[0], Math.min(value, root.zoomSteps[root.zoomSteps.length - 1]))
        if (root.zoom <= 1) {
            root.panX = 0
            root.panY = 0
        }
    }

    function zoomStep(direction: int) {
        const steps = root.zoomSteps
        if (direction > 0) {
            for (let i = 0; i < steps.length; ++i) {
                if (steps[i] > root.zoom + 0.001) {
                    root.zoomTo(steps[i])
                    return
                }
            }
            return
        }
        for (let i = steps.length - 1; i >= 0; --i) {
            if (steps[i] < root.zoom - 0.001) {
                root.zoomTo(steps[i])
                return
            }
        }
    }

    function added(name: string) {
        if (name !== "")
            root.fresh = name
        root.pickFinished()
    }

    function finishPath() {
        let points = root.drawing
        while (points.length >= 2) {
            const last = points[points.length - 1]
            const before = points[points.length - 2]
            if (Math.abs((last.x - before.x) * view.width) >= Theme.space.xs
                    || Math.abs((last.y - before.y) * view.height) >= Theme.space.xs)
                break
            points = points.slice(0, points.length - 1)
        }
        root.drawing = []
        if (points.length >= 2)
            root.added(root.bench.addPath(points))
    }

    function cancelDrawing(): bool {
        if (root.drawing.length === 0 && !root.banding)
            return false
        root.drawing = []
        root.banding = false
        return true
    }

    function removeResource(kind: string, name: string) {
        if (!root.bench.remove(kind, name))
            return
        undoToast.text = qsTr("Deleted %1").arg(name)
        undoToast.removedAt = root.bench.revision
        undoToast.open()
    }

    function pickFinished() {
        if (root.bench.requesting)
            return
        root.chooseTool("select")
    }

    function requestTool(): string {
        const items = root.bench.requestItems
        const index = root.bench.requestCurrent
        if (index < 0 || index >= items.length)
            return ""
        return items[index].kind ?? ""
    }

    function nudge(dx: int, dy: int) {
        const item = root.bench.selected
        const name = root.bench.selectedName
        const sx = dx / root.picture.width
        const sy = dy / root.picture.height
        switch (root.bench.selectedKind) {
        case "region":
            root.bench.setArea(name, Math.max(0, Math.min(1 - item.width, item.x + sx)),
                               Math.max(0, Math.min(1 - item.height, item.y + sy)), item.width, item.height)
            return
        case "point":
            root.bench.movePoint(name, Math.max(0, Math.min(1, item.x + sx)), Math.max(0, Math.min(1, item.y + sy)))
            return
        case "path":
            root.bench.movePath(name, sx, sy)
        }
    }

    function summaryText(): string {
        const result = root.bench.result
        if ((result.problem ?? "") !== "")
            return result.problem
        if (result.count === undefined)
            return ""
        if (result.count > 0)
            return qsTr("%1: found %n place(s)", "", result.count).arg(result.name)
        if (result.nearest !== undefined)
            return qsTr("%1: not found; the closest place scores %2%").arg(result.name)
                   .arg(Math.round(Number(result.nearest) * 100))
        return qsTr("%1: not found").arg(result.name)
    }

    function iconOf(kind: string): string {
        switch (kind) {
        case "template":
        case "image":
            return "image"
        case "region":
            return "region"
        case "point":
            return "point"
        case "path":
            return "route"
        }
        return "drop"
    }

    function kindText(kind: string): string {
        switch (kind) {
        case "template":
            return qsTr("Template")
        case "region":
            return qsTr("Region")
        case "point":
            return qsTr("Point")
        case "path":
            return qsTr("Path")
        }
        return qsTr("Color")
    }

    function freshTitle(kind: string): string {
        switch (kind) {
        case "template":
            return qsTr("New template")
        case "region":
            return qsTr("New region")
        case "point":
            return qsTr("New point")
        case "path":
            return qsTr("New path")
        }
        return qsTr("New color")
    }

    function groupText(kind: string): string {
        switch (kind) {
        case "template":
            return qsTr("Templates")
        case "region":
            return qsTr("Regions")
        case "point":
            return qsTr("Points")
        case "path":
            return qsTr("Paths")
        }
        return qsTr("Colors")
    }

    objectName: "visionWorkbenchWindow"
    width: Theme.size.editWindowWidth
    height: Theme.size.editWindowHeight
    minimumWidth: Theme.size.windowMinWidth
    minimumHeight: Theme.size.windowMinHeight
    visible: false
    title: root.bench.draft ? qsTr("%1 — Vision resources (AI draft)").arg(root.bench.profileName)
                            : qsTr("%1 — Vision resources").arg(root.bench.profileName)
    color: Theme.glass.base

    component Group: Column {
        id: group

        property string title
        property string info
        property real gap: Theme.space.md + Theme.space.xxs

        width: parent ? parent.width : 0
        topPadding: group.gap
        spacing: Theme.space.sm - Theme.space.xxs

        Row {
            visible: group.title !== ""
            spacing: Theme.space.sm - Theme.space.xxs

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: group.title
                color: Theme.colors.textSecondary
                font: Theme.type.capMedium.font
            }

            InfoButton {
                anchors.verticalCenter: parent.verticalCenter
                visible: group.info !== ""
                title: group.title
                info: group.info
            }
        }
    }

    component AxisField: NumberField {
        id: axisField

        required property real ratio
        required property real span
        readonly property bool pixels: axisField.span > 0

        signal stored(real ratio)

        unit: axisField.pixels ? qsTr("px") : ""
        numbers: NumberScale {
            minimum: 0
            maximum: axisField.pixels ? axisField.span : 1
            step: axisField.pixels ? 1 : 0.01
            decimals: axisField.pixels ? 0 : 4
        }
        value: axisField.pixels ? root.px(axisField.ratio, axisField.span) : axisField.ratio
        showsMessage: false
        onSubmitted: value => axisField.stored(axisField.pixels ? value / axisField.span : value)
    }

    component DashedBox: Shape {
        id: dashed

        property color ink: Theme.glass.visionMarkSoft
        property real line: Theme.size.strokeBold

        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: dashed.ink
            strokeWidth: dashed.line
            strokeStyle: ShapePath.DashLine
            fillColor: "transparent"

            PathRectangle {
                width: dashed.width
                height: dashed.height
                radius: Theme.radius.mark
            }
        }
    }

    component PercentSlider: Item {
        id: percent

        required property real level
        property string label

        signal stored(real level)

        width: parent ? parent.width : 0
        height: Theme.size.field

        Slider {
            id: percentSlider

            objectName: percent.objectName + "Slider"
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - percentNumber.width - Theme.space.md + Theme.space.xxs
            from: 0
            to: 1
            stepSize: 0.01
            value: percent.level
            Accessible.name: percent.label
            onValueEdited: value => percent.stored(Math.round(value * 100) / 100)
        }

        NumberField {
            id: percentNumber

            objectName: percent.objectName + "Number"
            x: parent.width - width
            anchors.verticalCenter: parent.verticalCenter
            width: Theme.size.visionNumber
            unit: qsTr("%")
            numbers: NumberScale {
                minimum: 0
                maximum: 100
                step: 1
                decimals: 0
            }
            value: Math.round((percentSlider.pressed ? percentSlider.draggedValue : percent.level) * 100)
            showsMessage: false
            Accessible.name: percent.label
            onSubmitted: value => percent.stored(value / 100)
        }
    }

    AmbientBackdrop {
        z: -1
        anchors.fill: parent
    }

    Connections {
        target: root.bench

        function onNotice(text: string, tone: string) {
            toast.show(text, tone)
        }

        function onSelectionChanged() {
            if (root.bench.selectedName !== root.fresh)
                root.fresh = ""
        }

        function onPickChanged() {
            const kind = root.bench.pick.kind ?? ""
            if (kind !== "")
                root.chooseTool(kind === "image" ? "template" : kind)
        }

        function onRequestCurrentChanged() {
            const kind = root.requestTool()
            if (kind !== "")
                root.chooseTool(kind)
        }

        function onRenamingChanged() {
            if ((root.bench.renaming.name ?? "") !== "")
                Qt.callLater(renameDialog.ask)
        }

        function onCloseWantedChanged() {
            if (root.bench.closeWanted)
                unsaved.open()
        }

        function onResourcesChanged() {
            if (undoToast.opened && root.bench.revision !== undoToast.removedAt)
                undoToast.close()
        }
    }

    Shortcut {
        sequences: [StandardKey.Undo]
        enabled: !(root.activeFocusItem instanceof TextInput)
        onActivated: root.bench.undo()
    }

    Shortcut {
        sequences: [StandardKey.Redo]
        enabled: !(root.activeFocusItem instanceof TextInput)
        onActivated: root.bench.redo()
    }

    Shortcut {
        sequences: [StandardKey.Delete]
        enabled: !(root.activeFocusItem instanceof TextInput) && root.bench.selectedKind !== ""
        onActivated: root.removeResource(root.bench.selectedKind, root.bench.selectedName)
    }

    Shortcut {
        sequences: [StandardKey.ZoomIn]
        onActivated: root.zoomStep(1)
    }

    Shortcut {
        sequences: [StandardKey.ZoomOut]
        onActivated: root.zoomStep(-1)
    }

    Shortcut {
        sequence: "Escape"
        enabled: !(root.activeFocusItem instanceof TextInput)
        onActivated: {
            if (root.cancelDrawing())
                return
            if ((root.bench.pick.kind ?? "") !== "")
                root.bench.cancelPick()
            else if (root.tool !== "select")
                root.chooseTool("select")
            else
                root.bench.select("", "")
        }
    }

    Instantiator {
        model: [{ keys: "Left", dx: -1, dy: 0 }, { keys: "Right", dx: 1, dy: 0 }, { keys: "Up", dx: 0, dy: -1 },
                { keys: "Down", dx: 0, dy: 1 }, { keys: "Shift+Left", dx: -10, dy: 0 }, { keys: "Shift+Right", dx: 10, dy: 0 },
                { keys: "Shift+Up", dx: 0, dy: -10 }, { keys: "Shift+Down", dx: 0, dy: 10 }]

        delegate: Shortcut {
            id: nudgeKey

            required property var modelData

            sequence: nudgeKey.modelData.keys
            enabled: root.canNudge
            onActivated: root.nudge(nudgeKey.modelData.dx, nudgeKey.modelData.dy)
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
        searchShown: false
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
    }

    onClosing: close => {
        if (root.leaving || root.bench.saved)
            return
        close.accepted = false
        unsaved.open()
    }

    Workbench {
        id: workbench

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: titleBarItem.bottom
        anchors.bottom: parent.bottom
        islands: true
        leftOpen: true
        toolsTop: true

        barContent: [
            Row {
                id: titleRow

                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Tile {
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    iconName: "layers"
                    tone: "slate"
                }

                Text {
                    objectName: "benchName"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, Math.max(0, modeSwitch.x - Theme.space.lg - saveState.width
                                                            - (draftChip.visible ? draftChip.width + titleRow.spacing : 0)
                                                            - Theme.size.tileSmall - 3 * titleRow.spacing))
                    textFormat: Text.PlainText
                    text: root.bench.profileName
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font: Theme.type.head.font
                }

                Text {
                    id: saveState

                    objectName: "saveState"
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: root.bench.saved ? qsTr("Saved") : qsTr("Not saved")
                    color: root.bench.problem !== "" ? Theme.colors.warningText : Theme.colors.textTertiary
                    font: Theme.type.cap.font

                    Tooltip {
                        text: root.bench.problem
                        wanted: root.bench.problem !== "" && saveHover.hovered
                    }

                    HoverHandler {
                        id: saveHover
                    }
                }

                Chip {
                    id: draftChip

                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.bench.draft
                    tone: "warn"
                    iconName: "sparkles"
                    text: qsTr("AI draft")
                }
            },
            SegmentedControl {
                id: modeSwitch

                objectName: "modeSwitch"
                anchors.verticalCenter: parent.verticalCenter
                x: Math.max(titleRow.width + Theme.space.lg,
                            Math.min((parent.width - width) / 2, actions.x - width - Theme.space.lg))
                small: true
                model: [{ text: qsTr("Picture"), icon: "image" }, { text: qsTr("Logic"), icon: "workflow" },
                        { text: qsTr("Vision"), icon: "scan" }]
                currentIndex: 2
                Accessible.name: qsTr("Edit the picture, the logic or the vision resources")
                onActivated: index => {
                    if (index === 2)
                        return
                    modeSwitch.currentIndex = 2
                    if (root.bench.phone !== "")
                        DeviceManager.editProfile(root.bench.phone, root.bench.profileId)
                    root.close()
                }
            },
            Row {
                id: actions

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Select {
                    id: phoneSelect

                    function chosen(): int {
                        return root.bench.phones.findIndex(phone => phone.serial === root.bench.phone)
                    }

                    objectName: "phoneSelect"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.bench.phones.length > 1
                    width: Theme.size.selectWidth
                    dense: true
                    model: root.bench.phones.map(phone => phone.name)
                    currentIndex: phoneSelect.chosen()
                    Accessible.name: qsTr("Phone")
                    onActivated: index => root.bench.setPhone(root.bench.phones[index].serial)
                }

                ToolbarButton {
                    objectName: "undo"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "undo"
                    text: qsTr("Undo")
                    shortcut: "Ctrl+Z"
                    enabled: root.bench.canUndo
                    onClicked: root.bench.undo()
                }

                ToolbarButton {
                    objectName: "redo"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "redo"
                    text: qsTr("Redo")
                    shortcut: "Ctrl+Y"
                    enabled: root.bench.canRedo
                    onClicked: root.bench.redo()
                }

                Button {
                    objectName: "visionSave"
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    text: qsTr("Save")
                    enabled: !root.bench.saved || root.bench.problem !== ""
                    onClicked: root.bench.save()
                }

                Button {
                    objectName: "visionDone"
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    tone: "primary"
                    text: qsTr("Done")
                    onClicked: {
                        if (root.bench.saved || root.bench.save())
                            root.close()
                    }
                }

                ToolbarButton {
                    id: barMore

                    objectName: "visionMore"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "dots"
                    text: qsTr("More")
                    onClicked: barMenu.open()

                    Menu {
                        id: barMenu

                        x: barMore.width - width
                        y: barMore.height + Theme.space.xs

                        MenuItem {
                            objectName: "zoomIn"
                            iconName: "plus"
                            text: qsTr("Zoom in")
                            shortcut: "Ctrl+="
                            enabled: root.zoom < root.zoomSteps[root.zoomSteps.length - 1]
                            onTriggered: root.zoomStep(1)
                        }

                        MenuItem {
                            objectName: "zoomOut"
                            iconName: "minus"
                            text: qsTr("Zoom out")
                            shortcut: "Ctrl+-"
                            enabled: root.zoom > root.zoomSteps[0]
                            onTriggered: root.zoomStep(-1)
                        }

                        MenuItem {
                            objectName: "zoomLevel"
                            iconName: "fit"
                            text: qsTr("Fit the picture")
                            shortcut: qsTr("%1%").arg(Math.round(root.zoom * 100))
                            onTriggered: root.zoomTo(1)
                        }
                    }
                }
            }
        ]

        toolsContent: [
            Repeater {
                model: root.tools

                delegate: ToolbarButton {
                    id: toolButton

                    required property var modelData

                    objectName: toolButton.modelData.id
                    anchors.verticalCenter: parent.verticalCenter
                    capsule: true
                    showText: true
                    iconName: toolButton.modelData.icon
                    text: toolButton.modelData.text
                    selected: root.tool === toolButton.modelData.name
                    Accessible.description: toolButton.modelData.tip
                    onClicked: root.toggleTool(toolButton.modelData.name)

                    Tooltip {
                        y: toolButton.height + Theme.space.sm
                        text: toolButton.modelData.tip
                        wanted: toolButton.hovered && !toolButton.down
                    }
                }
            },
            ToolbarSeparator {
                anchors.verticalCenter: parent.verticalCenter
            },
            ToolbarButton {
                objectName: "freeze"
                anchors.verticalCenter: parent.verticalCenter
                capsule: true
                showText: true
                iconName: "pause"
                text: root.bench.frozen ? qsTr("Frozen") : qsTr("Freeze")
                selected: root.bench.frozen
                enabled: !root.bench.busy
                Accessible.name: qsTr("Freeze the picture")
                onClicked: root.bench.setFrozen(!root.bench.frozen)
            },
            ToolbarButton {
                objectName: "testFind"
                anchors.verticalCenter: parent.verticalCenter
                capsule: true
                showText: true
                iconName: "scan"
                text: qsTr("Test find")
                enabled: (root.bench.selectedKind === "template" || root.bench.selectedKind === "color")
                         && !root.bench.busy
                Accessible.description: qsTr("Find the selected template or color in the picture")
                onClicked: root.bench.testFind()
            }
        ]

        leftContent: [
            Item {
                id: resourcesHead

                width: parent.width
                height: Theme.space.md + Theme.type.head.lineHeight + Theme.space.sm - Theme.space.xxs
                        + Theme.size.fieldSmall + Theme.space.sm

                Text {
                    id: resourcesTitle

                    x: Theme.space.md + Theme.space.xxs
                    y: Theme.space.md
                    textFormat: Text.PlainText
                    text: qsTr("Resources")
                    color: Theme.colors.textPrimary
                    font: Theme.type.head.font
                }

                Text {
                    objectName: "resourceCount"
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.space.md + Theme.space.xxs
                    anchors.verticalCenter: resourcesTitle.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("%n item(s)", "", root.total)
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }

                SearchField {
                    id: resourceSearch

                    objectName: "resourceSearch"
                    x: Theme.space.md - Theme.space.xxs
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: Theme.space.sm
                    width: parent.width - 2 * x
                    dense: true
                    placeholderText: qsTr("Search resources")
                }
            },
            ListView {
                id: resourceList

                objectName: "resourceList"
                anchors.fill: parent
                anchors.topMargin: resourcesHead.height
                bottomMargin: Theme.space.sm
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: root.groupedResources

                T.ScrollBar.vertical: ScrollBar {}

                delegate: Item {
                    id: row

                    required property var modelData
                    readonly property bool header: row.modelData.header === true
                    readonly property bool chosen: !row.header && root.bench.selectedKind === row.modelData.kind
                                                   && root.bench.selectedName === row.modelData.name

                    objectName: row.header ? "resourceGroup" : "resourceRow"
                    width: ListView.view.width
                    height: row.header ? groupLabel.implicitHeight : Theme.size.visionRow

                    Accessible.role: row.header ? Accessible.Heading : Accessible.ListItem
                    Accessible.name: row.header ? root.groupText(row.modelData.kind) + " · " + row.modelData.count
                                                : row.modelData.name
                    Accessible.selected: row.chosen
                    Accessible.onPressAction: {
                        if (!row.header)
                            root.bench.select(row.modelData.kind, row.modelData.name)
                    }

                    Text {
                        id: groupLabel

                        objectName: "resourceGroupTitle"
                        visible: row.header
                        leftPadding: Theme.space.lg
                        topPadding: Theme.space.sm + Theme.space.xxs
                        bottomPadding: Theme.space.xs
                        textFormat: Text.PlainText
                        text: row.header ? qsTr("%1 · %2").arg(root.groupText(row.modelData.kind)).arg(row.modelData.count) : ""
                        color: Theme.colors.textTertiary
                        font: Theme.type.micro.font
                    }

                    Rectangle {
                        visible: !row.header
                        x: Theme.space.sm
                        width: parent.width - 2 * Theme.space.sm
                        height: parent.height
                        radius: Theme.radius.resource
                        color: row.chosen ? Theme.colors.stateSelected
                             : rowHover.hovered ? Theme.colors.stateHover : "transparent"

                        HoverHandler {
                            id: rowHover

                            enabled: !row.header
                        }

                        TapHandler {
                            enabled: !row.header
                            onTapped: root.bench.select(row.modelData.kind, row.modelData.name)
                        }

                        Rectangle {
                            id: swatch

                            objectName: "swatch"
                            x: Theme.space.md - Theme.space.xxs
                            anchors.verticalCenter: parent.verticalCenter
                            width: Theme.size.visionSwatch
                            height: Theme.size.visionSwatch
                            radius: Theme.radius.swatch
                            color: row.modelData.kind === "color" ? (row.modelData.color ?? "transparent")
                                 : row.modelData.kind === "template" ? Theme.colors.videoBackdrop : Theme.glass.chip
                            border.width: Theme.size.stroke
                            border.color: Theme.colors.strokeDefault
                            clip: true

                            Image {
                                anchors.fill: parent
                                anchors.margins: Theme.size.stroke
                                visible: row.modelData.kind === "template" && (row.modelData.picture ?? "") !== ""
                                source: visible ? "image://vision/" + row.modelData.picture : ""
                                fillMode: Image.PreserveAspectCrop
                                smooth: true
                            }

                            Icon {
                                anchors.centerIn: parent
                                visible: row.modelData.kind !== "template" && row.modelData.kind !== "color"
                                name: root.iconOf(row.modelData.kind)
                                color: Theme.colors.textSecondary
                            }
                        }

                        Text {
                            anchors.left: swatch.right
                            anchors.leftMargin: Theme.space.md - Theme.space.xxs
                            anchors.right: parent.right
                            anchors.rightMargin: Theme.space.md - Theme.space.xxs
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: row.header ? "" : row.modelData.name
                            elide: Text.ElideRight
                            color: Theme.colors.textPrimary
                            font: Theme.type.small.font
                        }
                    }
                }

                Text {
                    objectName: "emptyList"
                    x: Theme.space.lg
                    y: Theme.space.xs
                    width: parent.width - 2 * Theme.space.lg
                    visible: resourceList.count === 0
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    text: root.needle !== "" ? qsTr("No resource matches “%1”").arg(resourceSearch.text.trim())
                                             : qsTr("No resources yet. Use the tools above the picture to add one.")
                    color: Theme.colors.textSecondary
                    font: Theme.type.small.font
                }
            }
        ]

        centerContent: [
            Item {
                id: canvas

                readonly property real side: Theme.size.visionPictureInset
                readonly property real topRoom: Theme.space.md + Theme.size.canvasTools + Theme.space.md
                readonly property real middle: canvas.height * Theme.size.visionPictureCenter
                readonly property real roomWidth: Math.max(1, canvas.width - 2 * canvas.side)
                readonly property real roomHeight: Math.max(1, 2 * Math.min(canvas.middle - canvas.topRoom,
                                                                            canvas.height - canvas.middle - canvas.side))
                readonly property real fit: root.hasPicture
                                            ? Math.min(canvas.roomWidth / root.picture.width,
                                                       canvas.roomHeight / root.picture.height)
                                            : 1
                readonly property real pictureScale: canvas.fit * root.zoom

                objectName: "canvas"
                anchors.fill: parent
                clip: true

                WheelHandler {
                    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                    onWheel: event => root.zoomStep(event.angleDelta.y > 0 ? 1 : -1)
                }

                DragHandler {
                    property real startX: 0
                    property real startY: 0

                    target: null
                    acceptedButtons: Qt.MiddleButton | Qt.RightButton
                    onActiveChanged: {
                        if (active) {
                            startX = root.panX
                            startY = root.panY
                        }
                    }
                    onTranslationChanged: {
                        if (active) {
                            root.panX = startX + translation.x
                            root.panY = startY + translation.y
                        }
                    }
                }

                Item {
                    id: view

                    objectName: "picture"
                    width: root.hasPicture ? root.picture.width * canvas.pictureScale : canvas.roomWidth
                    height: root.hasPicture ? root.picture.height * canvas.pictureScale : canvas.roomHeight
                    x: (canvas.width - width) / 2 + root.panX
                    y: canvas.middle - height / 2 + root.panY

                    Item {
                        id: face

                        anchors.fill: parent
                        layer.enabled: root.hasPicture
                        layer.effect: MultiEffect {
                            maskEnabled: true
                            maskSource: faceMask
                        }

                        Rectangle {
                            anchors.fill: parent
                            visible: root.hasPicture
                            color: Theme.colors.videoBackdrop
                        }

                        Item {
                            id: liveHost

                            objectName: "livePicture"
                            anchors.fill: parent
                            visible: !root.bench.frozen
                            Component.onCompleted: root.bench.attachVideo(liveHost)
                        }

                        Image {
                            objectName: "frozenPicture"
                            anchors.fill: parent
                            visible: root.bench.frozen
                            source: root.bench.frozen && root.bench.frozenKey !== "" ? "image://vision/" + root.bench.frozenKey : ""
                            cache: false
                            smooth: canvas.pictureScale < 1
                            fillMode: Image.Stretch
                        }
                    }

                    Rectangle {
                        id: faceMask

                        anchors.fill: face
                        radius: Theme.radius.lg
                        layer.enabled: true
                        visible: false
                    }

                    MouseArea {
                        id: drawArea

                        property point origin
                        property bool added: false

                        objectName: "drawArea"
                        anchors.fill: parent
                        enabled: root.hasPicture && root.tool !== "path"
                        cursorShape: root.tool === "select" ? Qt.ArrowCursor : Qt.CrossCursor
                        onPressed: mouse => {
                            drawArea.added = false
                            if (root.tool !== "template" && root.tool !== "region")
                                return
                            drawArea.origin = Qt.point(mouse.x, mouse.y)
                            root.band = Qt.rect(mouse.x, mouse.y, 0, 0)
                            root.banding = true
                        }
                        onPositionChanged: mouse => {
                            if (!root.banding)
                                return
                            const x = Math.max(0, Math.min(mouse.x, view.width))
                            const y = Math.max(0, Math.min(mouse.y, view.height))
                            root.band = Qt.rect(Math.min(drawArea.origin.x, x), Math.min(drawArea.origin.y, y),
                                                Math.abs(x - drawArea.origin.x), Math.abs(y - drawArea.origin.y))
                        }
                        onReleased: {
                            if (!root.banding)
                                return
                            root.banding = false
                            const box = root.band
                            if (box.width < Theme.space.xs || box.height < Theme.space.xs)
                                return
                            drawArea.added = true
                            if (root.tool === "template")
                                root.added(root.bench.addTemplate(box.x / view.width, box.y / view.height,
                                                                  box.width / view.width, box.height / view.height))
                            else
                                root.added(root.bench.addRegion(box.x / view.width, box.y / view.height,
                                                                box.width / view.width, box.height / view.height))
                        }
                        onClicked: mouse => {
                            if (drawArea.added) {
                                drawArea.added = false
                            } else if (root.tool === "select") {
                                root.bench.select("", "")
                            } else if (root.tool === "point") {
                                root.added(root.bench.addPoint(mouse.x / view.width, mouse.y / view.height))
                            } else if (root.tool === "color") {
                                root.added(root.bench.pickColor(mouse.x / view.width, mouse.y / view.height))
                            }
                        }
                    }

                    Item {
                        anchors.fill: parent
                        enabled: root.hasPicture && root.tool === "path"

                        TapHandler {
                            objectName: "pathTaps"
                            onTapped: eventPoint => {
                                root.drawing = root.drawing.concat([{ x: Math.max(0, Math.min(1, eventPoint.position.x / view.width)),
                                                                      y: Math.max(0, Math.min(1, eventPoint.position.y / view.height)) }])
                            }
                            onDoubleTapped: root.finishPath()
                        }
                    }

                    Repeater {
                        model: root.bench.templates

                        delegate: Item {
                            id: cutBox

                            required property var modelData
                            readonly property bool chosen: root.bench.selectedKind === "template"
                                                           && root.bench.selectedName === modelData.name

                            objectName: "templateBox"
                            visible: cutBox.modelData.cut !== undefined
                            x: cutBox.visible ? cutBox.modelData.cut.x * view.width : 0
                            y: cutBox.visible ? cutBox.modelData.cut.y * view.height : 0
                            width: cutBox.visible ? cutBox.modelData.cut.width * view.width : 0
                            height: cutBox.visible ? cutBox.modelData.cut.height * view.height : 0

                            Rectangle {
                                anchors.fill: parent
                                visible: cutBox.chosen
                                radius: Theme.radius.mark
                                color: Theme.glass.visionChosen
                                border.width: Theme.size.focusRing
                                border.color: Theme.colors.accent
                            }

                            DashedBox {
                                anchors.fill: parent
                                visible: !cutBox.chosen
                            }

                            Chip {
                                y: -height - Theme.space.sm
                                visible: cutBox.chosen || cutHover.hovered
                                onPicture: true
                                text: qsTr("%1 · %2 × %3").arg(cutBox.modelData.name).arg(cutBox.modelData.width ?? 0)
                                      .arg(cutBox.modelData.height ?? 0)
                            }

                            HoverHandler {
                                id: cutHover
                            }

                            MouseArea {
                                anchors.fill: parent
                                enabled: root.tool === "select"
                                onClicked: root.bench.select("template", cutBox.modelData.name)
                            }
                        }
                    }

                    Repeater {
                        model: root.bench.regions

                        delegate: Item {
                            id: regionBox

                            required property var modelData
                            readonly property bool chosen: root.bench.selectedKind === "region"
                                                           && root.bench.selectedName === modelData.name
                            readonly property real baseX: regionBox.modelData.x * view.width
                            readonly property real baseY: regionBox.modelData.y * view.height
                            readonly property real baseWidth: regionBox.modelData.width * view.width
                            readonly property real baseHeight: regionBox.modelData.height * view.height
                            property real shiftLeft: 0
                            property real shiftTop: 0
                            property real shiftRight: 0
                            property real shiftBottom: 0

                            function commit() {
                                root.bench.setArea(regionBox.modelData.name, regionBox.x / view.width, regionBox.y / view.height,
                                                   regionBox.width / view.width, regionBox.height / view.height)
                                regionBox.shiftLeft = 0
                                regionBox.shiftTop = 0
                                regionBox.shiftRight = 0
                                regionBox.shiftBottom = 0
                            }

                            objectName: "regionBox"
                            x: regionBox.baseX + regionBox.shiftLeft
                            y: regionBox.baseY + regionBox.shiftTop
                            width: Math.max(Theme.space.sm, regionBox.baseWidth - regionBox.shiftLeft + regionBox.shiftRight)
                            height: Math.max(Theme.space.sm, regionBox.baseHeight - regionBox.shiftTop + regionBox.shiftBottom)

                            Rectangle {
                                anchors.fill: parent
                                radius: Theme.radius.mark
                                color: regionBox.chosen ? Theme.glass.visionChosen : "transparent"
                                border.width: regionBox.chosen ? Theme.size.focusRing : Theme.size.strokeBold
                                border.color: regionBox.chosen ? Theme.colors.accent : Theme.glass.visionMark
                            }

                            Chip {
                                y: -height - Theme.space.sm
                                visible: regionBox.chosen || regionHover.hovered
                                onPicture: true
                                text: qsTr("%1 · %2 × %3").arg(regionBox.modelData.name)
                                      .arg(root.px(regionBox.width / view.width, root.picture.width))
                                      .arg(root.px(regionBox.height / view.height, root.picture.height))
                            }

                            HoverHandler {
                                id: regionHover
                            }

                            MouseArea {
                                property point start

                                anchors.fill: parent
                                enabled: root.tool === "select"
                                cursorShape: Qt.SizeAllCursor
                                onPressed: mouse => {
                                    start = mapToItem(view, mouse.x, mouse.y)
                                    root.bench.select("region", regionBox.modelData.name)
                                }
                                onPositionChanged: mouse => {
                                    const at = mapToItem(view, mouse.x, mouse.y)
                                    const dx = Math.max(-regionBox.baseX, Math.min(at.x - start.x,
                                                                                   view.width - regionBox.baseX - regionBox.baseWidth))
                                    const dy = Math.max(-regionBox.baseY, Math.min(at.y - start.y,
                                                                                   view.height - regionBox.baseY - regionBox.baseHeight))
                                    regionBox.shiftLeft = dx
                                    regionBox.shiftRight = dx
                                    regionBox.shiftTop = dy
                                    regionBox.shiftBottom = dy
                                }
                                onReleased: {
                                    if (regionBox.shiftLeft !== 0 || regionBox.shiftTop !== 0)
                                        regionBox.commit()
                                }
                            }

                            Repeater {
                                model: regionBox.chosen && root.tool === "select" ? 4 : 0

                                delegate: Rectangle {
                                    id: corner

                                    required property int index
                                    readonly property bool east: corner.index % 2 === 1
                                    readonly property bool south: corner.index >= 2

                                    objectName: "regionHandle"
                                    x: (corner.east ? regionBox.width : 0) - width / 2
                                    y: (corner.south ? regionBox.height : 0) - height / 2
                                    width: Theme.size.visionHandle
                                    height: Theme.size.visionHandle
                                    radius: Theme.radius.handle
                                    color: Theme.colors.knob
                                    border.width: Theme.size.strokeBold
                                    border.color: Theme.colors.accent

                                    MouseArea {
                                        property point start

                                        anchors.fill: parent
                                        anchors.margins: -Theme.space.xs
                                        cursorShape: corner.east === corner.south ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
                                        onPressed: mouse => start = mapToItem(view, mouse.x, mouse.y)
                                        onPositionChanged: mouse => {
                                            const at = mapToItem(view, mouse.x, mouse.y)
                                            const dx = at.x - start.x
                                            const dy = at.y - start.y
                                            if (corner.east)
                                                regionBox.shiftRight = Math.min(dx, view.width - regionBox.baseX - regionBox.baseWidth)
                                            else
                                                regionBox.shiftLeft = Math.max(dx, -regionBox.baseX)
                                            if (corner.south)
                                                regionBox.shiftBottom = Math.min(dy, view.height - regionBox.baseY - regionBox.baseHeight)
                                            else
                                                regionBox.shiftTop = Math.max(dy, -regionBox.baseY)
                                        }
                                        onReleased: regionBox.commit()
                                    }
                                }
                            }
                        }
                    }

                    Repeater {
                        model: root.bench.paths

                        delegate: Item {
                            id: route

                            required property var modelData
                            readonly property bool chosen: root.bench.selectedKind === "path"
                                                           && root.bench.selectedName === modelData.name
                            property real shiftX: 0
                            property real shiftY: 0

                            objectName: "pathLine"
                            x: route.shiftX
                            y: route.shiftY
                            width: view.width
                            height: view.height

                            Shape {
                                anchors.fill: parent
                                preferredRendererType: Shape.CurveRenderer

                                ShapePath {
                                    strokeColor: route.chosen ? Theme.colors.accent : Theme.glass.visionMark
                                    strokeWidth: route.chosen ? Theme.size.focusRing : Theme.size.strokeBold
                                    strokeStyle: route.chosen ? ShapePath.SolidLine : ShapePath.DashLine
                                    fillColor: "transparent"

                                    PathPolyline {
                                        path: route.modelData.points.map(point => Qt.point(point.x * view.width, point.y * view.height))
                                    }
                                }
                            }

                            Chip {
                                x: route.modelData.points[0].x * view.width + Theme.space.sm
                                y: route.modelData.points[0].y * view.height + Theme.space.sm
                                visible: route.chosen
                                onPicture: true
                                text: route.modelData.name
                            }

                            Repeater {
                                model: route.modelData.points

                                delegate: Rectangle {
                                    id: knot

                                    required property var modelData

                                    x: knot.modelData.x * view.width - width / 2
                                    y: knot.modelData.y * view.height - height / 2
                                    width: Theme.size.keyHintDot
                                    height: Theme.size.keyHintDot
                                    radius: width / 2
                                    color: route.chosen ? Theme.colors.accent : Theme.glass.visionMark
                                    border.width: Theme.size.stroke
                                    border.color: Theme.colors.keyHintStroke

                                    MouseArea {
                                        property point start

                                        anchors.fill: parent
                                        anchors.margins: -Theme.space.xs
                                        enabled: root.tool === "select"
                                        cursorShape: Qt.SizeAllCursor
                                        onPressed: mouse => {
                                            start = mapToItem(view, mouse.x, mouse.y)
                                            root.bench.select("path", route.modelData.name)
                                        }
                                        onPositionChanged: mouse => {
                                            const at = mapToItem(view, mouse.x, mouse.y)
                                            route.shiftX = at.x - start.x
                                            route.shiftY = at.y - start.y
                                        }
                                        onReleased: {
                                            const dx = route.shiftX / view.width
                                            const dy = route.shiftY / view.height
                                            route.shiftX = 0
                                            route.shiftY = 0
                                            if (dx !== 0 || dy !== 0)
                                                root.bench.movePath(route.modelData.name, dx, dy)
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Repeater {
                        model: root.bench.points

                        delegate: Item {
                            id: pin

                            required property var modelData
                            readonly property bool chosen: root.bench.selectedKind === "point"
                                                           && root.bench.selectedName === modelData.name
                            property real shiftX: 0
                            property real shiftY: 0

                            objectName: "pointPin"
                            x: pin.modelData.x * view.width - width / 2 + pin.shiftX
                            y: pin.modelData.y * view.height - height / 2 + pin.shiftY
                            width: Theme.size.visionPoint
                            height: Theme.size.visionPoint

                            Rectangle {
                                anchors.fill: parent
                                radius: width / 2
                                color: Theme.colors.accent
                                border.width: pin.chosen ? Theme.size.focusRing : Theme.size.stroke
                                border.color: pin.chosen ? Theme.colors.knob : Theme.colors.keyHintStroke
                            }

                            Chip {
                                x: pin.width + Theme.space.xs
                                y: (pin.height - height) / 2
                                visible: pin.chosen || pinHover.hovered
                                onPicture: true
                                text: pin.modelData.name
                            }

                            HoverHandler {
                                id: pinHover
                            }

                            MouseArea {
                                property point start

                                anchors.fill: parent
                                anchors.margins: -Theme.space.xs
                                enabled: root.tool === "select"
                                cursorShape: Qt.SizeAllCursor
                                onPressed: mouse => {
                                    start = mapToItem(view, mouse.x, mouse.y)
                                    root.bench.select("point", pin.modelData.name)
                                }
                                onPositionChanged: mouse => {
                                    const at = mapToItem(view, mouse.x, mouse.y)
                                    pin.shiftX = at.x - start.x
                                    pin.shiftY = at.y - start.y
                                }
                                onReleased: {
                                    const x = (pin.modelData.x * view.width + pin.shiftX) / view.width
                                    const y = (pin.modelData.y * view.height + pin.shiftY) / view.height
                                    const moved = pin.shiftX !== 0 || pin.shiftY !== 0
                                    pin.shiftX = 0
                                    pin.shiftY = 0
                                    if (moved)
                                        root.bench.movePoint(pin.modelData.name, x, y)
                                }
                            }
                        }
                    }

                    Repeater {
                        model: root.bench.results

                        delegate: Item {
                            id: hit

                            required property var modelData

                            objectName: "resultBox"
                            x: hit.modelData.x * view.width
                            y: hit.modelData.y * view.height
                            width: Math.max(Theme.size.focusRing, hit.modelData.width * view.width)
                            height: Math.max(Theme.size.focusRing, hit.modelData.height * view.height)

                            Rectangle {
                                anchors.fill: parent
                                radius: Theme.radius.mark
                                color: Theme.glass.visionHit
                                border.width: Theme.size.focusRing
                                border.color: Theme.colors.success
                            }

                            Chip {
                                y: -height - Theme.space.sm
                                onPicture: true
                                text: qsTr("%1 · %2%").arg(root.bench.result.name ?? "")
                                      .arg(Math.round(Number(hit.modelData.score) * 100))
                            }
                        }
                    }

                    Item {
                        id: nearHit

                        readonly property var spot: root.bench.result.nearestHit ?? null

                        objectName: "nearestBox"
                        visible: nearHit.spot !== null
                        x: nearHit.spot !== null ? nearHit.spot.x * view.width : 0
                        y: nearHit.spot !== null ? nearHit.spot.y * view.height : 0
                        width: nearHit.spot !== null ? Math.max(Theme.size.focusRing, nearHit.spot.width * view.width) : 0
                        height: nearHit.spot !== null ? Math.max(Theme.size.focusRing, nearHit.spot.height * view.height) : 0

                        DashedBox {
                            anchors.fill: parent
                            ink: Theme.colors.warning
                        }

                        Chip {
                            y: -height - Theme.space.sm
                            onPicture: true
                            text: nearHit.spot !== null ? qsTr("%1%").arg(Math.round(nearHit.spot.score * 100)) : ""
                        }
                    }

                    Shape {
                        objectName: "pathDraft"
                        anchors.fill: parent
                        visible: root.drawing.length > 0
                        preferredRendererType: Shape.CurveRenderer

                        ShapePath {
                            strokeColor: Theme.colors.accent
                            strokeWidth: Theme.size.focusRing
                            fillColor: "transparent"

                            PathPolyline {
                                path: root.drawing.map(point => Qt.point(point.x * view.width, point.y * view.height))
                            }
                        }
                    }

                    Repeater {
                        model: root.drawing

                        delegate: Rectangle {
                            id: draftKnot

                            required property var modelData

                            x: draftKnot.modelData.x * view.width - width / 2
                            y: draftKnot.modelData.y * view.height - height / 2
                            width: Theme.size.keyHintDot
                            height: Theme.size.keyHintDot
                            radius: width / 2
                            color: Theme.colors.accent
                        }
                    }

                    Item {
                        objectName: "band"
                        visible: root.banding
                        x: root.band.x
                        y: root.band.y
                        width: root.band.width
                        height: root.band.height

                        Rectangle {
                            anchors.fill: parent
                            radius: Theme.radius.mark
                            color: Theme.glass.visionDraft
                        }

                        DashedBox {
                            anchors.fill: parent
                            ink: Theme.colors.accent
                            line: Theme.size.focusRing
                        }

                        Chip {
                            y: parent.height + Theme.space.sm
                            onPicture: true
                            text: qsTr("%1 × %2").arg(root.px(root.band.width / Math.max(1, view.width), root.picture.width))
                                  .arg(root.px(root.band.height / Math.max(1, view.height), root.picture.height))
                        }
                    }
                }

                Column {
                    objectName: "noPicture"
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: canvas.middle - height / 2
                    width: Math.min(canvas.roomWidth, Theme.size.noPictureWidth)
                    visible: !root.hasPicture
                    spacing: Theme.space.sm

                    Icon {
                        anchors.horizontalCenter: parent.horizontalCenter
                        name: "monitor"
                        size: Theme.size.iconHero
                        color: Theme.colors.textTertiary
                    }

                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        text: root.bench.phones.length === 0
                              ? qsTr("No phone is mirroring. Start mirroring a phone to see its picture here.")
                              : qsTr("Waiting for the phone's picture…")
                        color: Theme.colors.textSecondary
                        font: Theme.type.body.font
                    }
                }

                MouseArea {
                    anchors.fill: pickBanner
                    visible: pickBanner.visible
                    acceptedButtons: Qt.AllButtons
                    hoverEnabled: true
                }

                InlineAlert {
                    id: pickBanner

                    objectName: "pickBanner"
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: Theme.size.visionBannerTop
                    width: Math.min(parent.width - 2 * Theme.space.xl, Theme.size.visionBanner)
                    visible: (root.bench.pick.kind ?? "") !== ""
                    tone: "info"
                    compact: true
                    iconName: root.iconOf(root.bench.pick.kind ?? "")
                    title: root.bench.pick.prompt ?? ""
                    actionText: qsTr("Stop picking")
                    onActionTriggered: root.bench.cancelPick()
                }

                InlineAlert {
                    id: saveAlert

                    objectName: "saveProblemAlert"
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: pickBanner.visible ? pickBanner.y + pickBanner.height + Theme.space.sm : Theme.size.visionBannerTop
                    width: Math.min(parent.width - 2 * Theme.space.xl, Theme.size.visionBanner)
                    visible: root.bench.problem !== ""
                    tone: "warn"
                    compact: true
                    title: root.bench.problem
                    technicalDetail: root.bench.problemDetail
                    actionText: qsTr("Try again")
                    onActionTriggered: root.bench.save()
                }
            }
        ]

        sidebarContent: [
            Item {
                id: details

                readonly property var item: root.bench.selected
                readonly property string kind: root.bench.selectedKind
                readonly property string name: root.bench.selectedName
                readonly property bool chosen: details.kind !== ""
                readonly property bool isFresh: details.chosen && root.fresh === details.name
                readonly property bool naming: details.isFresh || details.renaming
                property bool renaming: false
                readonly property var regionNames: root.bench.regions.map(region => region.name)
                readonly property bool tested: root.bench.result.kind === details.kind
                                               && root.bench.result.name === details.name
                readonly property string usageKey: details.chosen ? root.bench.usage.resourceKey(details.kind, details.name) : ""
                readonly property bool usageShown: details.usageKey !== "" && root.bench.usage.key === details.usageKey

                objectName: "properties"
                anchors.fill: parent
                visible: !root.bench.requesting
                onNameChanged: details.renaming = false
                onNamingChanged: {
                    if (details.naming)
                        Qt.callLater(() => {
                            nameField.forceActiveFocus(Qt.OtherFocusReason)
                            nameField.selectAll()
                        })
                }

                Item {
                    id: detailsHead

                    width: parent.width
                    height: Theme.space.md + Theme.size.buttonTiny + Theme.space.sm - Theme.space.xxs

                    Text {
                        objectName: "detailsTitle"
                        x: Theme.space.md + Theme.space.xxs
                        y: Theme.space.md + (Theme.size.buttonTiny - height) / 2
                        width: (more.visible ? more.x - Theme.space.sm : parent.width - Theme.space.md - Theme.space.xxs) - x
                        textFormat: Text.PlainText
                        text: !details.chosen ? qsTr("Details")
                                              : details.isFresh ? root.freshTitle(details.kind) : details.name
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font: Theme.type.head.font
                    }

                    Button {
                        id: more

                        objectName: "propertyMore"
                        x: parent.width - width - Theme.space.md - Theme.space.xxs
                        y: Theme.space.md
                        visible: details.chosen
                        tiny: true
                        tone: "ghost"
                        iconName: "dots"
                        description: qsTr("More")
                        toolTip: description
                        onClicked: moreMenu.open()

                        Menu {
                            id: moreMenu

                            x: more.width - width
                            y: more.height + Theme.space.xs

                            MenuItem {
                                objectName: "renameResource"
                                iconName: "pencil"
                                text: qsTr("Rename")
                                onTriggered: details.renaming = true
                            }

                            MenuSeparator {}

                            MenuItem {
                                objectName: "deleteResource"
                                iconName: "trash"
                                danger: true
                                text: qsTr("Delete")
                                shortcut: qsTr("Del")
                                onTriggered: root.removeResource(details.kind, details.name)
                            }
                        }
                    }
                }

                Text {
                    objectName: "detailsEmpty"
                    x: Theme.space.lg
                    y: detailsHead.height + Theme.space.xxs
                    width: parent.width - 2 * Theme.space.lg
                    visible: !details.chosen
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    text: qsTr("Click a resource on the left or on the picture to adjust it here.")
                    color: Theme.colors.textTertiary
                    font: Theme.type.small.font
                }

                Flickable {
                    id: form

                    objectName: "propertyForm"
                    anchors.fill: parent
                    anchors.topMargin: detailsHead.height
                    visible: details.chosen
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    contentHeight: fields.implicitHeight + Theme.space.md + Theme.space.xxs

                    T.ScrollBar.vertical: ScrollBar {}

                    Column {
                        id: fields

                        x: Theme.space.lg
                        y: Theme.space.xxs
                        width: form.width - 2 * Theme.space.lg

                        Text {
                            objectName: "propertyKind"
                            width: parent.width
                            visible: !details.isFresh
                            textFormat: Text.PlainText
                            text: details.kind === "template"
                                  ? qsTr("%1 · %2 × %3").arg(root.kindText(details.kind)).arg(details.item.width ?? 0)
                                    .arg(details.item.height ?? 0)
                                  : qsTr("%1 · %2").arg(root.kindText(details.kind))
                                    .arg(root.bench.uses > 0 ? qsTr("%n block reference(s)", "", root.bench.uses)
                                                             : qsTr("Not used yet"))
                            elide: Text.ElideRight
                            color: Theme.colors.textTertiary
                            font: Theme.type.cap.font
                        }

                        Group {
                            visible: details.naming
                            gap: details.isFresh ? Theme.space.sm - Theme.space.xxs : Theme.space.md + Theme.space.xxs
                            title: qsTr("Name")

                            TextField {
                                id: nameField

                                objectName: "propertyName"
                                width: parent.width
                                maximumLength: 64
                                value: details.name
                                Accessible.name: qsTr("Name")
                                onEdited: entered => {
                                    const problem = root.bench.rename(details.kind, details.name, entered)
                                    if (problem !== "")
                                        toast.show(problem, "bad")
                                    nameField.revert()
                                    details.renaming = false
                                }
                                Keys.onEscapePressed: {
                                    nameField.revert()
                                    details.renaming = false
                                    nameField.focus = false
                                }
                            }
                        }

                        Item {
                            objectName: "templatePicture"
                            visible: details.kind === "template"
                            width: Theme.size.visionTemplate
                            height: Theme.size.visionTemplate + Theme.space.md - Theme.space.xxs

                            Rectangle {
                                y: Theme.space.md - Theme.space.xxs
                                width: parent.width
                                height: Theme.size.visionTemplate
                                radius: Theme.radius.thumb
                                color: Theme.colors.videoBackdrop
                                clip: true

                                Image {
                                    anchors.fill: parent
                                    visible: details.kind === "template" && (details.item.picture ?? "") !== ""
                                    source: visible ? "image://vision/" + details.item.picture : ""
                                    fillMode: Image.PreserveAspectFit
                                    smooth: true
                                }
                            }
                        }

                        Group {
                            objectName: "positionField"
                            visible: details.kind === "region" || details.kind === "point"
                            title: details.kind === "region" ? qsTr("Position and size") : qsTr("Position")
                            info: qsTr("Drag the box or its corners on the picture, or type the numbers. The arrow keys move it by one pixel, Shift and an arrow key by ten.")

                            Grid {
                                columns: 2
                                columnSpacing: Theme.space.sm
                                rowSpacing: Theme.space.sm

                                AxisField {
                                    objectName: details.kind === "point" ? "pointX" : "regionX"
                                    width: (fields.width - Theme.space.sm) / 2
                                    prefix: qsTr("X")
                                    ratio: details.item.x ?? 0
                                    span: root.picture.width
                                    Accessible.name: qsTr("Left")
                                    onStored: ratio => root.bench.setValue(details.kind, details.name, "x", ratio)
                                }

                                AxisField {
                                    objectName: details.kind === "point" ? "pointY" : "regionY"
                                    width: (fields.width - Theme.space.sm) / 2
                                    prefix: qsTr("Y")
                                    ratio: details.item.y ?? 0
                                    span: root.picture.height
                                    Accessible.name: qsTr("Top")
                                    onStored: ratio => root.bench.setValue(details.kind, details.name, "y", ratio)
                                }

                                AxisField {
                                    objectName: "regionWidth"
                                    visible: details.kind === "region"
                                    width: (fields.width - Theme.space.sm) / 2
                                    prefix: qsTr("W", "width")
                                    ratio: details.item.width ?? 0
                                    span: root.picture.width
                                    Accessible.name: qsTr("Width")
                                    onStored: ratio => root.bench.setValue("region", details.name, "width", ratio)
                                }

                                AxisField {
                                    objectName: "regionHeight"
                                    visible: details.kind === "region"
                                    width: (fields.width - Theme.space.sm) / 2
                                    prefix: qsTr("H", "height")
                                    ratio: details.item.height ?? 0
                                    span: root.picture.height
                                    Accessible.name: qsTr("Height")
                                    onStored: ratio => root.bench.setValue("region", details.name, "height", ratio)
                                }
                            }
                        }

                        Group {
                            objectName: "thresholdField"
                            visible: details.kind === "template"
                            title: qsTr("Similarity threshold")
                            info: qsTr("A place counts as found when it matches the template at least this well.")

                            PercentSlider {
                                objectName: "threshold"
                                label: qsTr("Similarity threshold")
                                level: details.item.threshold ?? 0.8
                                onStored: level => root.bench.setValue("template", details.name, "threshold", level)
                            }
                        }

                        Group {
                            visible: details.kind === "template"
                            title: qsTr("Match by")

                            SegmentedControl {
                                id: matchSwitch

                                objectName: "matchSwitch"
                                small: true
                                model: [qsTr("Color", "match mode"), qsTr("Grey", "match mode")]
                                currentIndex: details.item.match === "grey" ? 1 : 0
                                Accessible.name: qsTr("Match by")
                                onActivated: index => root.bench.setValue("template", details.name, "match",
                                                                          index === 0 ? "color" : "grey")
                            }
                        }

                        Group {
                            visible: details.kind === "color"
                            title: qsTr("Color")

                            Row {
                                spacing: Theme.space.sm

                                Rectangle {
                                    objectName: "colorSwatch"
                                    width: Theme.size.field
                                    height: Theme.size.field
                                    radius: Theme.radius.md
                                    color: details.kind === "color" ? (details.item.color ?? "transparent") : "transparent"
                                    border.width: Theme.size.stroke
                                    border.color: Theme.colors.strokeDefault
                                }

                                TextField {
                                    id: hexField

                                    objectName: "colorHex"
                                    width: Theme.size.numberField
                                    mono: true
                                    maximumLength: 7
                                    value: details.item.color ?? ""
                                    Accessible.name: qsTr("Color")
                                    onEdited: entered => {
                                        if (!root.bench.setValue("color", details.name, "color", entered))
                                            toast.show(qsTr("Write the color as #RRGGBB"), "bad")
                                        hexField.revert()
                                    }
                                }
                            }
                        }

                        Group {
                            visible: details.kind === "color"
                            title: qsTr("Tolerance")
                            info: qsTr("How far a pixel's color may be from this color and still count.")

                            PercentSlider {
                                objectName: "tolerance"
                                label: qsTr("Tolerance")
                                level: details.item.tolerance ?? 0.1
                                onStored: level => root.bench.setValue("color", details.name, "tolerance", level)
                            }
                        }

                        Group {
                            visible: details.kind === "template" || details.kind === "color"
                            title: qsTr("Only in region")

                            Select {
                                id: regionChoice

                                function chosen(): int {
                                    return details.regionNames.indexOf(details.item.region ?? "") + 1
                                }

                                objectName: "regionChoice"
                                width: parent.width
                                dense: true
                                model: [qsTr("Whole picture")].concat(details.regionNames)
                                currentIndex: regionChoice.chosen()
                                Accessible.name: qsTr("Only in region")
                                onActivated: index => root.bench.setValue(details.kind, details.name, "region",
                                                                          index === 0 ? "" : details.regionNames[index - 1])
                            }
                        }

                        Group {
                            visible: details.kind === "path"
                            title: qsTr("Swipe duration")

                            NumberField {
                                objectName: "pathDuration"
                                width: Theme.size.rangeNumber
                                unit: qsTr("ms")
                                numbers: NumberScale {
                                    minimum: 1
                                    maximum: 60000
                                    step: 50
                                }
                                value: details.item.durationMs ?? 300
                                Accessible.name: qsTr("Swipe duration")
                                onSubmitted: value => root.bench.setValue("path", details.name, "durationMs", value)
                            }
                        }

                        Group {
                            visible: details.kind === "path"
                            title: qsTr("Points", "path")
                            info: qsTr("Drag a point on the picture to move the whole path. The arrow keys move it by one pixel.")

                            Repeater {
                                model: details.kind === "path" ? details.item.points ?? [] : []

                                delegate: Row {
                                    id: pointRow

                                    required property var modelData
                                    required property int index

                                    function store(axis: string, value: real) {
                                        const points = details.item.points.map(point => ({ x: point.x, y: point.y }))
                                        points[pointRow.index][axis] = value
                                        root.bench.setValue("path", details.name, "points", points)
                                    }

                                    objectName: "pathPoint"
                                    spacing: Theme.space.sm

                                    Text {
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: Theme.size.wheelCellIndex
                                        textFormat: Text.PlainText
                                        text: qsTr("#%1").arg(pointRow.index + 1)
                                        color: Theme.colors.textTertiary
                                        font: Theme.type.cap.figures
                                    }

                                    AxisField {
                                        width: (fields.width - Theme.size.wheelCellIndex - 2 * Theme.space.sm) / 2
                                        prefix: qsTr("X")
                                        ratio: pointRow.modelData.x
                                        span: root.picture.width
                                        Accessible.name: qsTr("Left of point %1").arg(pointRow.index + 1)
                                        onStored: ratio => pointRow.store("x", ratio)
                                    }

                                    AxisField {
                                        width: (fields.width - Theme.size.wheelCellIndex - 2 * Theme.space.sm) / 2
                                        prefix: qsTr("Y")
                                        ratio: pointRow.modelData.y
                                        span: root.picture.height
                                        Accessible.name: qsTr("Top of point %1").arg(pointRow.index + 1)
                                        onStored: ratio => pointRow.store("y", ratio)
                                    }
                                }
                            }
                        }

                        Group {
                            objectName: "testResult"
                            visible: details.tested
                            gap: Theme.space.lg
                            title: qsTr("Results")
                            Accessible.name: root.summaryText()

                            InlineAlert {
                                width: parent.width
                                visible: (root.bench.result.problem ?? "") !== ""
                                tone: "bad"
                                compact: true
                                title: root.bench.result.problem ?? ""
                            }

                            ListRow {
                                objectName: "resultFound"
                                width: parent.width
                                visible: (root.bench.result.count ?? 0) > 0
                                current: true
                                iconName: "okc"
                                iconColor: Theme.colors.successText
                                text: qsTr("Found %n place(s)", "", root.bench.result.count ?? 0)
                                detail: root.bench.results.length > 0
                                        ? qsTr("%1%").arg(Math.round(Math.max(...root.bench.results.map(hit => Number(hit.score))) * 100))
                                        : ""
                            }

                            ListRow {
                                objectName: "resultNearest"
                                width: parent.width
                                visible: root.bench.result.nearest !== undefined
                                iconName: "alert"
                                iconColor: Theme.colors.warningText
                                text: qsTr("Below the threshold")
                                detail: qsTr("%1%").arg(Math.round(Number(root.bench.result.nearest ?? 0) * 100))
                            }

                            ListRow {
                                objectName: "resultNone"
                                width: parent.width
                                visible: root.bench.result.count === 0 && root.bench.result.nearest === undefined
                                         && (root.bench.result.problem ?? "") === ""
                                iconName: "xc"
                                text: qsTr("Not found")
                            }
                        }

                        Item {
                            width: parent.width
                            height: findButton.height + Theme.space.md

                            Button {
                                id: findButton

                                objectName: "findReferences"
                                y: Theme.space.md
                                small: true
                                tone: "ghost"
                                iconName: "search"
                                text: qsTr("Find references")
                                onClicked: root.bench.usage.find(details.usageKey)
                            }
                        }

                        Column {
                            objectName: "references"
                            width: parent.width
                            visible: details.usageShown
                            topPadding: Theme.space.sm

                            Text {
                                width: parent.width
                                visible: root.bench.usage.count === 0
                                wrapMode: Text.Wrap
                                textFormat: Text.PlainText
                                text: qsTr("No block uses %1 yet.").arg(details.name)
                                color: Theme.colors.textTertiary
                                font: Theme.type.small.font
                            }

                            Repeater {
                                model: details.usageShown ? root.bench.usage.rows : null

                                delegate: ListRow {
                                    id: placeRow

                                    required property string title
                                    required property string fileName

                                    width: fields.width
                                    iconName: "workflow"
                                    text: placeRow.title
                                    detail: placeRow.fileName
                                }
                            }
                        }
                    }
                }
            },
            Item {
                id: materialsPanel

                objectName: "materialsPanel"
                anchors.fill: parent
                visible: root.bench.requesting

                MaterialsList {
                    anchors.fill: parent
                    bench: root.bench
                }
            }
        ]
    }

    Dialog {
        id: renameDialog

        property var renaming: ({})
        readonly property var places: renameDialog.renaming.places ?? []
        readonly property var unsaved: renameDialog.renaming.unsaved ?? []

        function ask() {
            if ((root.bench.renaming.name ?? "") === "")
                return
            renameDialog.renaming = root.bench.renaming
            renameDialog.open()
        }

        function finish(alsoLogic: bool) {
            const problem = root.bench.finishRename(alsoLogic)
            if (problem !== "")
                toast.show(problem, "bad")
        }

        objectName: "renameReferences"
        width: parent ? Math.min(Theme.size.sheetWidth, parent.width - 2 * Theme.space.lg) : Theme.size.sheetWidth
        title: qsTr("These places use %1").arg(renameDialog.renaming.name ?? "")
        acceptText: qsTr("Change them too")
        alternativeText: qsTr("Only rename")
        onAccepted: renameDialog.finish(true)
        onAlternativeChosen: renameDialog.finish(false)
        onRejected: root.bench.cancelRename()

        Column {
            width: parent.width
            spacing: Theme.space.md

            Text {
                objectName: "renameNote"
                width: parent.width
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: qsTr("Renaming to %1. If you only rename, these places no longer find it.")
                      .arg(renameDialog.renaming.wanted ?? "")
                color: Theme.colors.textSecondary
                font: Theme.type.body.font
            }

            ListView {
                objectName: "renamePlaces"
                width: parent.width
                height: Math.min(contentHeight, Theme.size.dialogListHeight)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: renameDialog.places

                T.ScrollBar.vertical: ScrollBar {}

                delegate: Item {
                    id: renameRow

                    required property var modelData

                    objectName: "renamePlace"
                    width: ListView.view.width
                    height: Theme.size.listRow

                    Text {
                        id: placeName

                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, parent.width / 3)
                        textFormat: Text.PlainText
                        text: renameRow.modelData.place
                        elide: Text.ElideMiddle
                        color: renameRow.modelData.unsaved === true ? Theme.colors.warningText : Theme.colors.textTertiary
                        font: Theme.type.monoSmall.font
                    }

                    Text {
                        anchors.left: placeName.right
                        anchors.leftMargin: Theme.space.md
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: renameRow.modelData.text
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font: Theme.type.mono.font
                    }
                }
            }

            Text {
                objectName: "renameMore"
                width: parent.width
                visible: (renameDialog.renaming.more ?? 0) > 0
                textFormat: Text.PlainText
                text: qsTr("and %n more", "", renameDialog.renaming.more ?? 0)
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            InlineAlert {
                objectName: "renameUnsaved"
                width: parent.width
                visible: renameDialog.unsaved.length > 0
                tone: "warn"
                title: qsTr("%1 has changes that are not saved in the logic editor, so it is left out", "",
                            renameDialog.unsaved.length).arg(renameDialog.unsaved.join(qsTr(", ", "list separator")))
            }

            InlineAlert {
                objectName: "renameShared"
                width: parent.width
                visible: renameDialog.renaming.shared === true
                tone: "warn"
                title: qsTr("Another kind of resource is also named %1, so some of these places may mean that one")
                       .arg(renameDialog.renaming.name ?? "")
            }
        }
    }

    Toast {
        id: toast
    }

    Dialog {
        id: unsaved

        objectName: "unsavedDialog"
        title: qsTr("Save the changes before closing?")
        acceptText: qsTr("Save")
        alternativeText: qsTr("Don't save")
        rejectText: qsTr("Cancel")
        onAccepted: {
            if (!root.bench.save())
                return
            root.bench.keepOpen()
            root.leaving = true
            root.close()
        }
        onAlternativeChosen: {
            root.bench.discardChanges()
            root.leaving = true
            root.close()
        }
        onRejected: {
            root.bench.keepOpen()
            DeviceManager.cancelPendingQuit()
        }

        Text {
            width: parent.width
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: root.bench.problem !== "" ? root.bench.problem
                                            : qsTr("The changes to the pictures in res/ are not saved yet.")
            color: Theme.colors.textSecondary
            font: Theme.type.body.font
        }
    }

    Toast {
        id: undoToast

        property int removedAt: -1

        objectName: "visionUndoToast"
        y: parent ? parent.height - height - Theme.space.xxl - (toast.visible ? toast.height + Theme.space.sm : 0) : 0
        actionText: qsTr("Undo")
        onActionTriggered: root.bench.undo()
    }

    AiCorner {
        objectName: "visionAiCorner"
        window: "vision"
        bubbleBottom: Theme.size.aiBubbleInset
        context: ({
            serial: root.bench.phone,
            profile: root.bench.profileId,
            profileName: root.bench.profileName,
            selection: root.bench.selectedKind !== "" ? root.bench.selectedKind + " " + root.bench.selectedName : ""
        })
    }

    Component.onCompleted: chrome.attach()
}
