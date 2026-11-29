import QtQuick

QtObject {
    id: bench

    property bool canUndo: false
    property bool canRedo: false
    property string selectedKind: ""
    property string selectedName: ""
    property var selected: ({})
    property int undone: 0
    property int redone: 0
    property int revision: 0
    property bool busy: false
    property bool frozen: false
    property string frozenKey: ""
    property size pictureSize: Qt.size(0, 0)
    property var phones: []
    property var pick: ({})
    property string problem: ""
    property string problemDetail: ""
    property bool requesting: false
    property int requestCurrent: -1
    property var requestItems: []
    property var requestCalls: []
    property int requestDoneCount: 0
    property bool requestAnswered: false
    property var renaming: ({})
    property var result: ({})
    property var results: []
    property var templates: []
    property var regions: []
    property var points: []
    property var paths: []
    property var colors: []
    property var attachedHosts: []
    property var selectCalls: []
    property var areaCalls: []
    property var pointMoves: []
    property var pathMoves: []
    property var undoStack: []
    property var redoStack: []
    property QtObject usageData: QtObject {
        id: usageData

        property string key: ""
        property int count: 0
        property var rows: []

        function resourceKey(kind, name) {
            return ""
        }

        function find(key) {
        }
    }

    readonly property alias usage: usageData

    signal notice(string text, string tone)
    signal selectionChanged()
    signal resourcesChanged()

    function listOf(kind) {
        switch (kind) {
        case "template":
            return bench.templates
        case "region":
            return bench.regions
        case "point":
            return bench.points
        case "path":
            return bench.paths
        case "color":
            return bench.colors
        }
        return []
    }

    function nextName(kind) {
        let index = 1
        const taken = {}
        for (const item of bench.listOf(kind))
            taken[item.name] = true
        while (taken[kind + " " + index] === true)
            ++index
        return kind + " " + index
    }

    function select(kind, name) {
        bench.selectCalls.push([kind, name])
        bench.selectedKind = kind
        bench.selectedName = name
        bench.selected = kind === "" ? ({}) : (bench.listOf(kind).find(item => item.name === name) ?? {})
        bench.selectionChanged()
    }

    function setArea(name, x, y, width, height) {
        for (const item of bench.regions) {
            if (item.name !== name)
                continue
            item.x = x
            item.y = y
            item.width = width
            item.height = height
            bench.areaCalls.push({ name: name, x: x, y: y, width: width, height: height })
            bench.revision += 1
            bench.regions = bench.regions.slice()
            bench.resourcesChanged()
            return true
        }
        return false
    }

    function movePoint(name, x, y) {
        for (const item of bench.points) {
            if (item.name !== name)
                continue
            item.x = x
            item.y = y
            bench.pointMoves.push({ name: name, x: x, y: y })
            bench.revision += 1
            bench.points = bench.points.slice()
            bench.resourcesChanged()
            return true
        }
        return false
    }

    function movePath(name, dx, dy) {
        for (const item of bench.paths) {
            if (item.name !== name)
                continue
            for (const point of item.points) {
                point.x = Math.max(0, Math.min(1, point.x + dx))
                point.y = Math.max(0, Math.min(1, point.y + dy))
            }
            bench.pathMoves.push({ name: name, dx: dx, dy: dy })
            bench.revision += 1
            bench.paths = bench.paths.slice()
            bench.resourcesChanged()
            return true
        }
        return false
    }

    function addTemplate(x, y, width, height) {
        const name = bench.nextName("Template")
        bench.templates = bench.templates.concat([{ kind: "template", name: name, x: x, y: y, width: width,
                                                    height: height, picture: "" }])
        bench.revision += 1
        bench.resourcesChanged()
        return name
    }

    function addRegion(x, y, width, height) {
        const name = bench.nextName("Region")
        bench.regions = bench.regions.concat([{ kind: "region", name: name, x: x, y: y, width: width, height: height }])
        bench.revision += 1
        bench.resourcesChanged()
        return name
    }

    function addPoint(x, y) {
        const name = bench.nextName("Point")
        bench.points = bench.points.concat([{ kind: "point", name: name, x: x, y: y }])
        bench.revision += 1
        bench.resourcesChanged()
        return name
    }

    function addPath(locations) {
        const name = bench.nextName("Path")
        bench.paths = bench.paths.concat([{ kind: "path", name: name, points: locations }])
        bench.revision += 1
        bench.resourcesChanged()
        return name
    }

    function pickColor(x, y) {
        const name = bench.nextName("Color")
        bench.colors = bench.colors.concat([{ kind: "color", name: name, color: "#4099ff" }])
        bench.revision += 1
        bench.resourcesChanged()
        return name
    }

    function remove(kind, name) {
        const list = bench.listOf(kind)
        const index = list.findIndex(item => item.name === name)
        if (index < 0)
            return false
        bench.undoStack.push({ kind: kind, item: list[index] })
        bench.redoStack = []
        bench.canUndo = true
        bench.canRedo = false
        list.splice(index, 1)
        bench.revision += 1
        bench.resourcesChanged()
        return true
    }

    function undo() {
        bench.undone += 1
        if (bench.undoStack.length === 0)
            return
        const entry = bench.undoStack.pop()
        bench.listOf(entry.kind).push(entry.item)
        bench.redoStack.push(entry)
        bench.canUndo = bench.undoStack.length > 0
        bench.canRedo = true
        bench.revision += 1
        bench.resourcesChanged()
    }

    function redo() {
        bench.redone += 1
        if (bench.redoStack.length === 0)
            return
        const entry = bench.redoStack.pop()
        const list = bench.listOf(entry.kind)
        const index = list.findIndex(item => item.name === entry.item.name)
        if (index >= 0)
            list.splice(index, 1)
        bench.undoStack.push(entry)
        bench.canUndo = true
        bench.canRedo = bench.redoStack.length > 0
        bench.revision += 1
        bench.resourcesChanged()
    }

    function setFrozen(value) {
        bench.frozen = value
    }

    function attachVideo(host) {
        bench.attachedHosts.push(host)
    }

    function cancelPick() {
        bench.pick = ({})
    }

    function testFind() {
    }

    function rename(kind, name) {
    }

    function setValue(key, value) {
    }

    function finishRename(name) {
    }

    function cancelRename() {
    }

    function giveRequest() {
    }

    function skipRequest(index) {
        bench.requestCalls = bench.requestCalls.concat([{ call: "skip", index: index }])
    }

    function chooseRequest(index) {
        bench.requestCalls = bench.requestCalls.concat([{ call: "choose", index: index }])
    }

    function useExistingRequest(index, name) {
        bench.requestCalls = bench.requestCalls.concat([{ call: "use", index: index, name: name }])
    }
}
