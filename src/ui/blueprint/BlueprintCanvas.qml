pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

import "Geometry.js" as Geometry

FocusScope {
    id: canvas

    property var graph: ({})
    property var selection: []
    property var check: null
    property var catalog: null
    property bool debugging: false
    property string pausedNode: ""
    property var pinValues: ({})
    property var reached: []
    property var viewState: ({ x: 0, y: 0, zoom: 1 })
    readonly property var currentView: ({ x: view.x, y: view.y, zoom: view.zoom })
    property bool snap: false
    property bool minimap: false
    property var keyName: null
    property string pendingFocus: ""
    property var referenceTargets: null
    property var describePin: null
    property var definitionOf: null
    property var favorites: []
    property var watchedPins: []

    readonly property real minimumZoom: 0.25
    readonly property real maximumZoom: 2
    readonly property bool readOnly: graph.readOnly === true
    readonly property bool machine: internal.machinePage
    readonly property string problem: graph.problem ?? ""
    readonly property string problemDetail: graph.problemDetail ?? ""
    readonly property bool awaitingComponent: graph.awaitingComponent === true
    readonly property real zoom: view.zoom
    readonly property string selectedWire: internal.selectedWire
    readonly property bool animating: viewMotion.running || internal.flowing()
    readonly property alias picker: picker

    signal moved(var keys, real dx, real dy)
    signal connectRequested(string from, string fromPin, string to, string toPin)
    signal rewireRequested(string node, string pin, string toNode, string toPin)
    signal disconnectRequested(string node, string pin)
    signal wireRemoved(string wire)
    signal valueEdited(string node, string pin, var value)
    signal pickRequested(string node, string pin, string kind)
    signal addChosen(string id, real x, real y, string fromNode, string fromPin)
    signal dropped(var item, real x, real y, string node, string pin)
    signal insertRequested(string wire, string node)
    signal insertBlockRequested(string wire, string block)
    signal promoteRequested(string node, string pin)
    signal removeRequested(var keys)
    signal reconnectRequested(var keys)
    signal duplicateRequested(var keys)
    signal copyRequested(var keys)
    signal pasteRequested(real x, real y)
    signal findRequested()
    signal profileFindRequested()
    signal favoriteToggled(string id)
    signal watchToggled(string node, string pin)
    signal collapseRequested(var keys)
    signal collapseNodesRequested(var keys)
    signal collapseToMacroRequested(var keys)
    signal expandRequested(string node)
    signal commentRequested(var keys)
    signal commentEdited(string key, var changes)
    signal rerouteRequested(string wire, real x, real y)
    signal arrangeRequested()
    signal alignRequested(var keys, string mode)
    signal opened(string node)
    signal breakpointToggled(string node)
    signal breakpointEnabled(string node, bool on)
    signal measured(var sizes)
    signal viewEdited(real x, real y, real zoom)
    signal selectionEdited(var keys)
    signal undoRequested()
    signal redoRequested()
    signal stateAdded(real x, real y)
    signal transitionRequested(string from, string to)
    signal transitionLabelEdited(string wire, string text)
    signal stateRenamed(string node, string name)
    signal startStateSet(string node)
    signal fixReplaceRequested(string node, string control)
    signal fixDeleteRequested(string node)
    signal findReferencesRequested(var whats)
    signal bookmarkSetRequested(int number)
    signal bookmarkJumpRequested(int number)

    function showPicker(fractionX: real, fractionY: real) {
        internal.openPicker(Qt.point(viewport.width * fractionX, viewport.height * fractionY), "", "", "")
    }

    function pulse(node: string, wire: string) {
        const item = internal.itemOf(node)
        if (item)
            item.glow()
        if (wire === "" || Theme.reducedMotion)
            return
        const link = internal.wireItems.get(wire)
        if (!link || !link.visible)
            return
        const flow = pulses.itemAt(internal.nextFlow) as WirePulse
        internal.nextFlow = (internal.nextFlow + 1) % pulses.count
        if (flow)
            flow.play(link.curve)
    }

    function frame(keys: var) {
        const rects = internal.rectsOf(keys ?? [])
        if (rects.length === 0) {
            fit()
            return
        }
        internal.animateTo(Geometry.union(rects))
    }

    function revealTopLeft() {
        const bounds = Geometry.union(internal.rectsOf([...internal.nodeItems.keys()]))
        if (bounds === null)
            return
        viewMotion.stop()
        view.x = bounds.x - Theme.space.xl / view.zoom
        view.y = bounds.y - Theme.space.xl / view.zoom
        Qt.callLater(internal.commitView)
    }

    function revealNode(key: string) {
        if (key === "")
            return
        pendingFocus = key
        internal.focusPending()
    }

    function hasDefinition(key: string): bool {
        const ask = canvas.definitionOf
        if (key === "" || typeof ask !== "function")
            return false
        const found = ask(key)
        return found !== null && found !== undefined && String(found.kind ?? "") !== ""
    }

    function keepInView(key: string) {
        const item = internal.itemOf(key)
        if (!item)
            return
        const left = view.x
        const top = view.y
        const right = view.x + viewport.width / view.zoom
        const bottom = view.y + viewport.height / view.zoom
        let dx = 0
        let dy = 0
        if (item.x + item.width > right)
            dx = item.x + item.width - right
        if (item.x - dx < left)
            dx = item.x - left
        if (item.y + item.height > bottom)
            dy = item.y + item.height - bottom
        if (item.y - dy < top)
            dy = item.y - top
        if (dx === 0 && dy === 0)
            return
        viewMotion.stop()
        view.x += dx
        view.y += dy
        Qt.callLater(internal.commitView)
    }

    function showToast(message: string) {
        if (message !== "")
            canvasToast.show(message, "warn")
    }

    function fit() {
        internal.animateTo(Geometry.union(internal.rectsOf([...internal.nodeItems.keys()]
                                                            .concat([...internal.commentItems.keys()]))))
    }

    onGraphChanged: internal.sync()
    onViewStateChanged: internal.adoptView()
    Component.onCompleted: {
        internal.adoptView()
        internal.sync()
    }

    activeFocusOnTab: true
    onActiveFocusChanged: {
        if (!activeFocus)
            internal.space = false
    }
    Keys.onShortcutOverride: event => event.accepted = internal.owns(event)
    Keys.onPressed: event => internal.press(event)
    Keys.onReleased: event => {
        if (event.key === Qt.Key_Space && !event.isAutoRepeat) {
            internal.space = false
            event.accepted = true
        }
    }

    Accessible.role: Accessible.Canvas
    Accessible.name: graph.title ?? ""
    objectName: "blueprintCanvas"

    QtObject {
        id: view

        property real x: 0
        property real y: 0
        property real zoom: 1
    }

    ListModel {
        id: nodeRows
    }

    ListModel {
        id: wireRows
    }

    ListModel {
        id: commentRows
    }

    Component {
        id: holderComponent

        NodeHolder {}
    }

    QtObject {
        id: internal

        property string page: "\u0001"
        property bool machinePage: false
        property var nodeData: ({})
        property var wireData: ({})
        property var commentData: ({})
        property var nodeItems: new Map()
        property var wireItems: new Map()
        property var commentItems: new Map()
        property var nodeHolders: ({})
        property string gesture: ""
        property point start: Qt.point(0, 0)
        property point startView: Qt.point(0, 0)
        property bool travelled: false
        property var moveKeys: []
        property var movingSet: ({})
        property real moveX: 0
        property real moveY: 0
        property string movePrimary: ""
        property point moveOrigin: Qt.point(0, 0)
        property var rightTarget: null
        property bool marqueeAdds: false
        property rect marquee: Qt.rect(0, 0, 0, 0)
        property var link: null
        property var targets: null
        property var hover: null
        property string reason: ""
        property string selectedWire: ""
        property bool space: false
        property int nextFlow: 0
        property point menuAt: Qt.point(0, 0)
        property var hint: null
        property var insertHint: null
        property string insertNode: ""
        property string wireTarget: ""
        property string pickerWire: ""
        property string plusWire: ""
        readonly property string wireUnderPointer: {
            if (canvas.readOnly || machinePage || !hoverHandler.hovered || (gesture !== "" && gesture !== "idle"))
                return ""
            const key = wireAt(toCanvas(hoverHandler.point.position))
            return key !== "" && (wireData[key]?.type ?? "") === "exec" ? key : ""
        }

        onWireUnderPointerChanged: {
            if (wireUnderPointer !== "" || !wirePlus.hovered)
                plusWire = wireUnderPointer
        }
        property real now: 0
        property bool ticking: false
        property var lanes: ({})
        property string stateTarget: ""
        readonly property var selectedSet: {
            const set = {}
            for (const key of canvas.selection ?? [])
                set[key] = true
            return set
        }
        readonly property var reachedSet: {
            const set = {}
            for (const key of canvas.reached ?? [])
                set[key] = true
            return set
        }
        readonly property var linkCurve: {
            if (link === null)
                return Geometry.wire(0, 0, 0, 0, Theme.size.bpWireBend)
            if (link.straight === true)
                return Geometry.straight(link.x, link.y, link.endX, link.endY)
            if (link.output)
                return Geometry.wire(link.x, link.y, link.endX, link.endY, Theme.size.bpWireBend)
            return Geometry.wire(link.endX, link.endY, link.x, link.y, Theme.size.bpWireBend)
        }

        function flowing(): bool {
            for (let index = 0; index < pulses.count; ++index) {
                const flow = pulses.itemAt(index) as WirePulse
                if (flow && flow.running)
                    return true
            }
            return false
        }

        function itemOf(key: string): var {
            return nodeItems.get(key) ?? null
        }

        function holderOf(key: string): var {
            return nodeHolders[key] ?? null
        }

        function focusPending() {
            const key = canvas.pendingFocus
            if (key === "")
                return
            const item = nodeItems.get(key)
            if (item === undefined || !item.visible || item.width <= 0)
                return
            canvas.pendingFocus = ""
            canvas.frame([key])
        }

        function toCanvas(point: point): point {
            return Qt.point(view.x + point.x / view.zoom, view.y + point.y / view.zoom)
        }

        function fromScene(scene: point): point {
            return viewport.mapFromItem(null, scene.x, scene.y)
        }

        function mapOf(list: var): var {
            const map = {}
            for (const entry of list ?? [])
                map[entry.key] = entry
            return map
        }

        function laneMap(list: var): var {
            const groups = {}
            for (const wire of list ?? []) {
                const from = wire.from ?? ""
                const to = wire.to ?? ""
                if (from === to)
                    continue
                const pair = from < to ? from + "\u0001" + to : to + "\u0001" + from
                if (groups[pair] === undefined)
                    groups[pair] = []
                groups[pair].push(wire)
            }
            const result = {}
            for (const pair of Object.keys(groups)) {
                const group = groups[pair]
                if (group.length < 2)
                    continue
                for (let index = 0; index < group.length; ++index) {
                    const wire = group[index]
                    const offset = 2 * index - (group.length - 1)
                    result[wire.key] = (wire.from ?? "") < (wire.to ?? "") ? offset : -offset
                }
            }
            return result
        }

        function reconcile(rows: ListModel, info: var, registry: string, order: var) {
            for (let index = rows.count - 1; index >= 0; --index) {
                if (info[rows.get(index).key] === undefined)
                    rows.remove(index)
            }
            const present = {}
            for (let index = 0; index < rows.count; ++index)
                present[rows.get(index).key] = true
            const items = internal.registryOf(registry)
            for (const entry of order ?? []) {
                if (present[entry.key] === true) {
                    const item = items.get(entry.key)
                    if (item)
                        item.apply(entry)
                } else {
                    present[entry.key] = true
                    rows.append({ key: entry.key })
                }
            }
        }

        function sync() {
            const page = (canvas.graph.key ?? "") + "\u0001" + (canvas.graph.kind ?? "")
            if (page !== internal.page) {
                internal.page = page
                cancel()
                selectedWire = ""
                hint = null
                picker.close()
                choiceMenu.close()
                nodeMenu.close()
                wireMenu.close()
                stateMenu.close()
                machineMenu.close()
                commentMenu.close()
                pinMenu.close()
                variableMenu.close()
                nodeRows.clear()
                wireRows.clear()
                commentRows.clear()
                machinePage = (canvas.graph.kind ?? "") === "machine"
            }
            nodeData = mapOf(canvas.graph.nodes)
            wireData = mapOf(canvas.graph.wires)
            commentData = mapOf(canvas.graph.comments)
            if (machinePage) {
                lanes = laneMap(canvas.graph.wires)
                ticking = (canvas.graph.nodes ?? []).some(node => node.active === true && (node.activeSince ?? 0) > 0)
            } else {
                lanes = {}
                ticking = false
            }
            reconcile(nodeRows, nodeData, "node", canvas.graph.nodes)
            reconcile(wireRows, wireData, "wire", canvas.graph.wires)
            reconcile(commentRows, commentData, "comment", canvas.graph.comments)
            if (selectedWire !== "" && wireData[selectedWire] === undefined)
                selectedWire = ""
            if (canvas.pendingFocus !== "")
                Qt.callLater(internal.focusPending)
        }

        function register(registry: string, item: var, info: var) {
            const entry = info[item.key]
            if (entry)
                item.apply(entry)
            internal.hold(registry, item.key, item)
            if (canvas.pendingFocus !== "")
                Qt.callLater(internal.focusPending)
        }

        function registryOf(registry: string): var {
            return registry === "node" ? nodeItems : registry === "wire" ? wireItems : commentItems
        }

        function makeHolder(): var {
            return holderComponent.createObject(internal)
        }

        function hold(registry: string, key: string, item: var) {
            internal.registryOf(registry).set(key, item)
            if (registry !== "node")
                return
            const holder = nodeHolders[key]
            if (holder !== undefined) {
                holder.item = item
                return
            }
            const made = internal.makeHolder()
            made.key = key
            made.item = item
            const next = Object.assign({}, nodeHolders)
            next[key] = made
            nodeHolders = next
        }

        function discard(registry: string, item: var) {
            if (item === null)
                return
            const key = item.key
            const items = internal.registryOf(registry)
            if (items.get(key) === item)
                items.delete(key)
            const holder = nodeHolders[key]
            if (registry === "node" && holder !== undefined && holder.item === item)
                holder.item = null
        }

        function noteSize(key: string, width: real, height: real) {
            const sizes = {}
            sizes[key] = [Math.round(width), Math.round(height)]
            if (nodeItems.has(key))
                canvas.measured(sizes)
            if (canvas.pendingFocus === key && width > 0)
                Qt.callLater(internal.focusPending)
        }

        function adopt(x: real, y: real, zoom: real) {
            viewMotion.stop()
            view.zoom = Math.max(canvas.minimumZoom, Math.min(canvas.maximumZoom, zoom))
            view.x = x
            view.y = y
        }

        function adoptView() {
            const state = canvas.viewState ?? {}
            adopt(state.x ?? 0, state.y ?? 0, state.zoom ?? 1)
        }

        function commitView() {
            canvas.viewEdited(view.x, view.y, view.zoom)
        }

        function zoomAt(zoom: real, point: point) {
            const target = Math.max(canvas.minimumZoom, Math.min(canvas.maximumZoom, zoom))
            if (target === view.zoom)
                return
            viewMotion.stop()
            const at = toCanvas(point)
            view.zoom = target
            view.x = at.x - point.x / target
            view.y = at.y - point.y / target
            Qt.callLater(internal.commitView)
        }

        function center(): point {
            return Qt.point(viewport.width / 2, viewport.height / 2)
        }

        function panBy(dx: real, dy: real) {
            viewMotion.stop()
            view.x -= dx / view.zoom
            view.y -= dy / view.zoom
            Qt.callLater(internal.commitView)
        }

        function wheel(event: var) {
            const point = wheelHandler.point.position
            const pixel = event.pixelDelta
            const angle = event.angleDelta
            if (event.modifiers & Qt.ControlModifier) {
                const amount = angle.y !== 0 ? angle.y : pixel.y
                zoomAt(view.zoom * Math.pow(1.1, amount / 120), point)
            } else if (pixel.x !== 0 || pixel.y !== 0) {
                panBy(pixel.x, pixel.y)
            } else if (angle.x !== 0 || (event.device && event.device.type === PointerDevice.TouchPad)) {
                panBy(angle.x / 4, angle.y / 4)
            } else if (angle.y !== 0) {
                zoomAt(view.zoom * Math.pow(1.1, angle.y / 120), point)
            }
        }

        function animateTo(rect: var) {
            if (viewport.width <= 0 || viewport.height <= 0)
                return
            const margin = Theme.size.bpFitMargin
            let zoom = 1
            let x = -margin
            let y = -margin
            if (rect) {
                const width = Math.max(1, rect.width)
                const height = Math.max(1, rect.height)
                zoom = Math.max(canvas.minimumZoom, Math.min(1, (viewport.width - 2 * margin) / width,
                                                             (viewport.height - 2 * margin) / height))
                x = rect.x + rect.width / 2 - viewport.width / (2 * zoom)
                y = rect.y + rect.height / 2 - viewport.height / (2 * zoom)
            }
            viewMotion.stop()
            glideX.to = x
            glideY.to = y
            glideZoom.to = zoom
            viewMotion.start()
        }

        function rectsOf(keys: var): var {
            const rects = []
            for (const key of keys) {
                const item = nodeItems.get(key) ?? commentItems.get(key)
                if (item && item.visible)
                    rects.push({ x: item.x, y: item.y, width: item.width, height: item.height })
            }
            return rects
        }

        function setSelection(keys: var) {
            const current = canvas.selection ?? []
            if (keys.length === current.length && keys.every((key, index) => current[index] === key))
                return
            canvas.selectionEdited(keys)
        }

        function selectOnly(key: string) {
            selectedWire = ""
            setSelection([key])
        }

        function toggle(key: string) {
            selectedWire = ""
            const current = canvas.selection ?? []
            setSelection(current.indexOf(key) >= 0 ? current.filter(entry => entry !== key) : current.concat([key]))
        }

        function selectWire(key: string) {
            selectedWire = key
            setSelection([])
        }

        function selectedNodes(): var {
            return (canvas.selection ?? []).filter(key => nodeData[key] !== undefined)
        }

        function alignSelected(mode: string) {
            const keys = selectedNodes()
            if (keys.length < 2)
                return
            canvas.alignRequested(keys, mode)
        }

        function connectingWire(): var {
            const keys = selectedNodes()
            if (keys.length !== 2)
                return null
            for (const key of Object.keys(wireData)) {
                const wire = wireData[key]
                if (keys.indexOf(wire.from ?? "") >= 0 && keys.indexOf(wire.to ?? "") >= 0)
                    return wire
            }
            return null
        }

        function canStraighten(): bool {
            return !canvas.readOnly && connectingWire() !== null
        }

        function straighten(): bool {
            const wire = connectingWire()
            if (wire === null)
                return false
            const from = anchorOf(wire.from ?? "", wire.fromPin ?? "", true)
            const to = anchorOf(wire.to ?? "", wire.toPin ?? "", false)
            const dx = Math.round(from.x - to.x)
            const dy = Math.round(from.y - to.y)
            if (Math.abs(dx) >= Math.abs(dy)) {
                if (dy === 0)
                    return false
                canvas.moved([wire.to], 0, dy)
            } else {
                if (dx === 0)
                    return false
                canvas.moved([wire.to], dx, 0)
            }
            return true
        }

        function nodeAt(at: point, skip: string): string {
            let found = ""
            for (const [key, item] of nodeItems) {
                if (key === skip)
                    continue
                if (!item.visible)
                    continue
                const margin = item.reroute ? Theme.space.xs : 0
                if (at.x >= item.x - margin && at.x <= item.x + item.width + margin && at.y >= item.y - margin
                        && at.y <= item.y + item.height + margin) {
                    found = key
                    if (item.selected)
                        return key
                }
            }
            return found
        }

        function wireAt(at: point): string {
            const tolerance = Theme.space.sm / view.zoom
            let best = ""
            let nearest = tolerance
            for (const [key, item] of wireItems) {
                if (!item.visible)
                    continue
                const distance = Geometry.distanceToCubic(at.x, at.y, item.curve, 24)
                if (distance <= nearest) {
                    nearest = distance
                    best = key
                }
            }
            return best
        }

        function insertWire(at: point): string {
            if (insertNode === "")
                return ""
            const key = wireAt(at)
            if (key === "")
                return ""
            const wire = wireData[key]
            if (!wire || wire.type !== "exec")
                return ""
            if (wire.from === insertNode || wire.to === insertNode)
                return ""
            return key
        }

        function viewportOf(at: point): point {
            return Qt.point((at.x - view.x) * view.zoom, (at.y - view.y) * view.zoom)
        }

        function cancel() {
            if (gesture === "move") {
                movingSet = {}
                moveX = 0
                moveY = 0
            }
            gesture = ""
            link = null
            targets = null
            hover = null
            reason = ""
            stateTarget = ""
            wireTarget = ""
            insertNode = ""
            insertHint = null
        }

        function beginPan(point: point) {
            gesture = "pan"
            start = point
            startView = Qt.point(view.x, view.y)
            viewMotion.stop()
        }

        function beginRight(point: point, target: var) {
            gesture = "right"
            start = point
            startView = Qt.point(view.x, view.y)
            travelled = false
            rightTarget = target
            viewMotion.stop()
        }

        function beginMarquee(point: point, modifiers: int) {
            gesture = "marquee"
            start = point
            travelled = false
            marqueeAdds = (modifiers & (Qt.ControlModifier | Qt.ShiftModifier)) !== 0
            marquee = Qt.rect(point.x, point.y, 0, 0)
            if (!marqueeAdds && (canvas.selection ?? []).length > 0) {
                selectedWire = ""
                setSelection([])
            }
        }

        function beginMove(point: point, primary: string) {
            insertNode = ""
            wireTarget = ""
            if (canvas.readOnly) {
                gesture = "idle"
                return
            }
            const keys = []
            const set = {}
            for (const key of canvas.selection ?? []) {
                if (nodeItems.has(key) || commentItems.has(key)) {
                    keys.push(key)
                    set[key] = true
                }
            }
            for (const key of keys) {
                const box = commentItems.get(key)
                if (!box)
                    continue
                const area = { x: box.x, y: box.y, width: box.width, height: box.height }
                for (const [nodeKey, item] of nodeItems) {
                    if (set[nodeKey] !== true && Geometry.encloses(area, { x: item.x, y: item.y, width: item.width,
                                                                          height: item.height })) {
                        keys.push(nodeKey)
                        set[nodeKey] = true
                    }
                }
            }
            const nodes = keys.filter(key => nodeData[key] !== undefined)
            if (nodes.length > 0 && nodes.length === keys.length
                    && nodes.every(key => nodeData[key].fixed === true))
                gesture = "idle"
            else
                gesture = "move"
            start = point
            travelled = false
            moveKeys = keys
            movingSet = set
            moveX = 0
            moveY = 0
            movePrimary = primary
            moveOrigin = toCanvas(point)
            if (keys.length === 1 && !machinePage) {
                const info = nodeData[keys[0]]
                const inputs = info?.inputs ?? []
                const outputs = info?.outputs ?? []
                if (info && inputs.some(entry => entry.type === "exec") && outputs.some(entry => entry.type === "exec")
                        && inputs.every(entry => entry.connected !== true)
                        && outputs.every(entry => entry.connected !== true))
                    insertNode = keys[0]
            }
        }

        function pinOf(node: string, pin: string, output: bool): var {
            const info = nodeData[node]
            if (!info)
                return null
            return ((output ? info.outputs : info.inputs) ?? []).find(entry => entry.name === pin) ?? null
        }

        function anchorOf(node: string, pin: string, output: bool): point {
            const item = nodeItems.get(node)
            if (!item)
                return Qt.point(0, 0)
            return Qt.point(item.x + (output ? item.outX : item.inX), item.y + item.anchorY(output ? "out" : "in", pin))
        }

        function nearestPin(node: string, scene: point): string {
            const item = nodeItems.get(node)
            if (!item)
                return ""
            const anchors = item.layout ? item.layout.anchors : {}
            const at = fromScene(scene)
            let best = ""
            let nearest = Infinity
            for (const key of Object.keys(anchors)) {
                const spot = pinSpot(item, key)
                const distance = (spot.x - at.x) * (spot.x - at.x) + (spot.y - at.y) * (spot.y - at.y)
                if (distance < nearest) {
                    nearest = distance
                    best = key
                }
            }
            return best
        }

        function pinReach(): real {
            return Theme.size.bpPinHit / 2
        }

        function pinSpot(item: var, key: string): point {
            const split = key.indexOf(":")
            const side = key.substring(0, split)
            return Qt.point((item.x + item.pinX(side) - view.x) * view.zoom,
                            (item.y + item.anchorY(side, key.substring(split + 1)) - view.y) * view.zoom)
        }

        function pinAround(point: point): var {
            const reach = pinReach()
            const scene = viewport.mapToItem(null, point.x, point.y)
            let found = null
            let nearest = reach * reach
            for (const [key, item] of nodeItems) {
                const left = (item.x - view.x) * view.zoom
                const top = (item.y - view.y) * view.zoom
                if (point.x < left - reach || point.y < top - reach || point.x > left + item.width * view.zoom + reach
                        || point.y > top + item.height * view.zoom + reach)
                    continue
                const pin = nearestPin(key, scene)
                if (pin === "")
                    continue
                const spot = pinSpot(item, pin)
                const distance = (spot.x - point.x) * (spot.x - point.x) + (spot.y - point.y) * (spot.y - point.y)
                if (distance <= nearest) {
                    nearest = distance
                    found = { node: key, pin: pin, scene: scene }
                }
            }
            return found
        }

        function pinWithin(node: string, scene: point): string {
            const item = nodeItems.get(node)
            if (!item)
                return ""
            const key = nearestPin(node, scene)
            if (key === "")
                return ""
            const at = fromScene(scene)
            const spot = pinSpot(item, key)
            const reach = pinReach()
            return (spot.x - at.x) * (spot.x - at.x) + (spot.y - at.y) * (spot.y - at.y) <= reach * reach ? key : ""
        }

        function acceptPin(node: string, pin: string, output: bool, scene: point): bool {
            return pinWithin(node, scene) === (output ? "out:" : "in:") + pin
        }

        function verdict(from: string, fromPin: string, to: string, toPin: string): string {
            const ask = canvas.check
            const answer = typeof ask === "function" ? ask(from, fromPin, to, toPin) : ""
            return answer === undefined || answer === null || answer === "" ? "ok" : String(answer)
        }

        function referenceWhatsOf(key: string): var {
            const ask = canvas.referenceTargets
            return typeof ask === "function" ? ask(key) : []
        }

        function judge(node: string, pin: string): string {
            if (link === null)
                return ""
            if (link.rewire) {
                if (node === link.node && pin === link.pin)
                    return ""
                for (const wire of Object.values(wireData)) {
                    if (link.output && wire.from === link.node && wire.fromPin === link.pin) {
                        const answer = verdict(node, pin, wire.to, wire.toPin)
                        if (answer !== "ok")
                            return answer
                    } else if (!link.output && wire.to === link.node && wire.toPin === link.pin) {
                        const answer = verdict(wire.from, wire.fromPin, node, pin)
                        if (answer !== "ok")
                            return answer
                    }
                }
                return "ok"
            }
            return link.output ? verdict(link.node, link.pin, node, pin) : verdict(node, pin, link.node, link.pin)
        }

        function targetsFor(node: string): var {
            const item = nodeItems.get(node)
            const map = {}
            if (!item || (node === link.node && !link.rewire))
                return map
            const side = link.rewire ? (link.output ? "out" : "in") : (link.output ? "in" : "out")
            const list = side === "in" ? item.info.inputs : item.info.outputs
            for (const pin of list ?? [])
                map[side + ":" + pin.name] = judge(node, pin.name)
            return map
        }

        function beginLink(node: string, pin: string, output: bool, rewire: bool, point: point) {
            insertNode = ""
            wireTarget = ""
            const info = pinOf(node, pin, output)
            const anchor = anchorOf(node, pin, output)
            const at = toCanvas(point)
            const label = (info?.label ?? "") !== "" ? info.label : (nodeData[node]?.title ?? "")
            gesture = rewire ? "rewire" : "connect"
            start = point
            travelled = false
            link = { node: node, pin: pin, output: output, rewire: rewire, type: info?.type ?? "", label: label,
                     connected: info?.connected === true, x: anchor.x, y: anchor.y, endX: at.x, endY: at.y }
            const visible = { x: view.x, y: view.y, width: viewport.width / view.zoom,
                              height: viewport.height / view.zoom }
            const all = {}
            for (const [key, item] of nodeItems) {
                if (Geometry.intersects(visible, { x: item.x, y: item.y, width: item.width, height: item.height }))
                    all[key] = targetsFor(key)
            }
            targets = all
            hover = null
            reason = ""
        }

        function targetAt(at: point): var {
            const key = nodeAt(at, link !== null && !link.rewire ? link.node : "")
            if (key === "")
                return null
            const item = nodeItems.get(key)
            const side = link.rewire ? (link.output ? "out" : "in") : (link.output ? "in" : "out")
            return { node: key, pin: item.pinAt(at.y - item.y, side), side: side }
        }

        function verdictAt(target: var): string {
            if (target === null || target.pin === "")
                return ""
            if (targets[target.node] === undefined) {
                const next = Object.assign({}, targets)
                next[target.node] = targetsFor(target.node)
                targets = next
            }
            return targets[target.node][target.side + ":" + target.pin] ?? ""
        }

        function drag(point: point) {
            if (gesture === "" || gesture === "idle")
                return
            const distance = Math.abs(point.x - start.x) + Math.abs(point.y - start.y)
            if (!travelled && distance >= Application.styleHints.startDragDistance)
                travelled = true
            switch (gesture) {
            case "pan":
                view.x = startView.x - (point.x - start.x) / view.zoom
                view.y = startView.y - (point.y - start.y) / view.zoom
                break
            case "right":
                if (travelled) {
                    view.x = startView.x - (point.x - start.x) / view.zoom
                    view.y = startView.y - (point.y - start.y) / view.zoom
                }
                break
            case "marquee":
                marquee = Qt.rect(Math.min(start.x, point.x), Math.min(start.y, point.y), Math.abs(point.x - start.x),
                                  Math.abs(point.y - start.y))
                break
            case "move": {
                if (!travelled)
                    return
                const at = toCanvas(point)
                let dx = at.x - moveOrigin.x
                let dy = at.y - moveOrigin.y
                const primary = nodeItems.get(movePrimary) ?? commentItems.get(movePrimary)
                if (canvas.snap && primary) {
                    const grid = Theme.size.bpSnap
                    const baseX = primary.x - moveX
                    const baseY = primary.y - moveY
                    dx = Math.round((baseX + dx) / grid) * grid - baseX
                    dy = Math.round((baseY + dy) / grid) * grid - baseY
                }
                moveX = dx
                moveY = dy
                wireTarget = internal.insertWire(at)
                break
            }
            case "connect":
            case "rewire": {
                const at = toCanvas(point)
                link = Object.assign({}, link, { endX: at.x, endY: at.y })
                const target = targetAt(at)
                const same = (hover === null && target === null) || (hover !== null && target !== null
                                                                      && hover.node === target.node
                                                                      && hover.pin === target.pin)
                if (!same) {
                    hover = target
                    const answer = verdictAt(target)
                    reason = answer !== "" && answer !== "ok" ? answer : ""
                }
                insertHint = travelled && target === null && link.output === true && link.rewire !== true
                             && link.type === "exec" && link.connected === true ? { at: point } : null
                break
            }
            case "transition": {
                const at = toCanvas(point)
                const source = nodeItems.get(link.node)
                const edge = source ? Geometry.borderPoint({ x: source.x, y: source.y, width: source.width,
                                                             height: source.height }, at.x, at.y)
                                    : { x: link.x, y: link.y }
                link = Object.assign({}, link, { x: edge.x, y: edge.y, endX: at.x, endY: at.y })
                stateTarget = travelled ? nodeAt(at, link.node) : ""
                break
            }
            }
        }

        function release(point: point) {
            const kind = gesture
            gesture = ""
            insertHint = null
            switch (kind) {
            case "pan":
                commitView()
                break
            case "right":
                if (travelled)
                    commitView()
                else
                    openMenu(point, rightTarget)
                break
            case "marquee":
                finishMarquee()
                break
            case "move": {
                const dx = moveX
                const dy = moveY
                const keys = moveKeys
                const target = wireTarget
                const node = insertNode
                movingSet = {}
                moveX = 0
                moveY = 0
                insertNode = ""
                wireTarget = ""
                if (node !== "" && target !== "") {
                    canvas.insertRequested(target, node)
                    break
                }
                if (travelled && (dx !== 0 || dy !== 0))
                    canvas.moved(keys, dx, dy)
                break
            }
            case "connect":
            case "rewire":
                finishLink(point, kind === "rewire")
                break
            case "transition":
                finishTransition(point)
                break
            }
        }

        function beginTransition(key: string, point: point) {
            const item = nodeItems.get(key)
            if (!item || canvas.readOnly) {
                gesture = "idle"
                return
            }
            const at = toCanvas(point)
            gesture = "transition"
            start = point
            travelled = false
            link = { node: key, pin: "", output: true, rewire: false, type: "transition", label: "", straight: true,
                     x: item.x + item.width / 2, y: item.y + item.height / 2, endX: at.x, endY: at.y }
            stateTarget = ""
        }

        function finishTransition(point: point) {
            const current = link
            const target = travelled && current !== null ? nodeAt(toCanvas(point), current.node) : ""
            link = null
            stateTarget = ""
            if (current !== null && target !== "")
                canvas.transitionRequested(current.node, target)
        }

        function ringPressed(key: string, button: int, scene: point) {
            if (button !== Qt.LeftButton) {
                nodePressed(key, button, Qt.NoModifier, scene)
                return
            }
            takeFocus(Qt.MouseFocusReason)
            if (space) {
                beginPan(fromScene(scene))
                return
            }
            if (selectedSet[key] !== true)
                selectOnly(key)
            beginTransition(key, fromScene(scene))
        }

        function transitionPressed(key: string, button: int, scene: point) {
            takeFocus(Qt.MouseFocusReason)
            const point = fromScene(scene)
            if (button === Qt.RightButton) {
                selectWire(key)
                beginRight(point, { kind: "wire", key: key })
                return
            }
            if (button === Qt.LeftButton) {
                selectWire(key)
                gesture = "idle"
            }
        }

        function addStateAt(point: point) {
            if (canvas.readOnly || !machinePage)
                return
            const at = toCanvas(point)
            canvas.stateAdded(Math.round(at.x - Theme.size.bpStateWidth / 2), Math.round(at.y - Theme.size.bpHeader))
        }

        function finishMarquee() {
            if (!travelled) {
                selectedWire = ""
                if (!marqueeAdds)
                    setSelection([])
                return
            }
            const corner = toCanvas(Qt.point(marquee.x, marquee.y))
            const area = { x: corner.x, y: corner.y, width: marquee.width / view.zoom, height: marquee.height / view.zoom }
            const keys = marqueeAdds ? (canvas.selection ?? []).slice() : []
            for (const [key, item] of nodeItems) {
                if (item.visible && keys.indexOf(key) < 0
                        && Geometry.intersects(area, { x: item.x, y: item.y, width: item.width, height: item.height }))
                    keys.push(key)
            }
            for (const [key, item] of commentItems) {
                if (keys.indexOf(key) < 0
                        && Geometry.encloses(area, { x: item.x, y: item.y, width: item.width, height: item.height }))
                    keys.push(key)
            }
            selectedWire = ""
            setSelection(keys)
            marquee = Qt.rect(0, 0, 0, 0)
        }

        function finishLink(point: point, rewire: bool) {
            const current = link
            const at = toCanvas(point)
            const target = travelled ? targetAt(at) : null
            const answer = verdictAt(target)
            link = null
            targets = null
            hover = null
            reason = ""
            if (current === null || !travelled)
                return
            if (target !== null && target.pin !== "") {
                if (answer !== "ok")
                    return
                if (rewire)
                    canvas.rewireRequested(current.node, current.pin, target.node, target.pin)
                else if (current.output)
                    canvas.connectRequested(current.node, current.pin, target.node, target.pin)
                else
                    canvas.connectRequested(target.node, target.pin, current.node, current.pin)
                return
            }
            if (target === null && !rewire)
                openPicker(point, current.node, current.pin, current.label)
        }

        function openChoices(node: string, pin: string, scene: point) {
            const info = pinOf(node, pin, false)
            if (info === null || canvas.readOnly)
                return
            let widest = 0
            for (const option of info.choices ?? []) {
                choiceMeasure.text = option.text ?? ""
                widest = Math.max(widest, choiceMeasure.advanceWidth)
            }
            const at = canvas.mapFromItem(null, scene.x, scene.y)
            choiceMenu.node = node
            choiceMenu.pin = pin
            choiceMenu.raw = info.raw
            choiceMenu.choices = info.choices ?? []
            choiceMenu.width = Math.max(Theme.size.menuWidth, widest + Theme.size.iconSmall + 4 * Theme.space.sm
                                        + choiceMenu.leftPadding + choiceMenu.rightPadding)
            choiceMenu.x = at.x
            choiceMenu.y = at.y + Theme.space.xxs
            choiceMenu.open()
        }

        function openPicker(point: point, node: string, pin: string, label: string) {
            if (canvas.readOnly || machinePage)
                return
            pickerWire = ""
            const at = toCanvas(point)
            const spot = viewport.mapToItem(canvas, point.x, point.y)
            picker.show(spot.x, spot.y, at.x, at.y, node, pin, label)
        }

        function insertHere(wireKey: string): void {
            const wire = wireData[wireKey]
            if (!wire || canvas.readOnly || machinePage)
                return
            const info = nodeData[wire.from ?? ""]
            const pin = (info?.outputs ?? []).find(entry => entry.name === (wire.fromPin ?? ""))
            const label = (pin?.label ?? "") !== "" ? pin.label : (info?.title ?? "")
            openPicker(viewportOf(menuAt), wire.from ?? "", wire.fromPin ?? "", label)
            pickerWire = wireKey
        }

        function openMenu(point: point, target: var) {
            const spot = viewport.mapToItem(canvas, point.x, point.y)
            menuAt = toCanvas(point)
            if (target === null || target.kind === "canvas") {
                if (!machinePage) {
                    openPicker(point, "", "", "")
                } else if (!canvas.readOnly) {
                    machineMenu.at = point
                    machineMenu.popup(spot.x, spot.y)
                }
            } else if (target.kind === "node") {
                if (machinePage) {
                    stateMenu.target = target.key
                    stateMenu.popup(spot.x, spot.y)
                } else {
                    nodeMenu.target = target.key
                    nodeMenu.referenceWhats = internal.referenceWhatsOf(target.key)
                    nodeMenu.popup(spot.x, spot.y)
                }
            } else if (target.kind === "wire") {
                wireMenu.target = target.key
                wireMenu.popup(spot.x, spot.y)
            } else if (target.kind === "comment") {
                commentMenu.target = target.key
                commentMenu.popup(spot.x, spot.y)
            } else if (target.kind === "pin") {
                if (!canvas.readOnly) {
                    const info = pinOf(target.node, target.pin, target.output)
                    pinMenu.node = target.node
                    pinMenu.pin = target.pin
                    pinMenu.output = target.output
                    pinMenu.exec = info !== null && info.type === "exec"
                    pinMenu.watched = (canvas.watchedPins ?? []).indexOf(target.node + "." + target.pin) >= 0
                    pinMenu.popup(spot.x, spot.y)
                }
            }
        }

        function nodePressed(key: string, button: int, modifiers: int, scene: point) {
            takeFocus(Qt.MouseFocusReason)
            const point = fromScene(scene)
            if (button === Qt.MiddleButton || (button === Qt.LeftButton && space)) {
                beginPan(point)
                return
            }
            if (button === Qt.RightButton) {
                if (selectedSet[key] !== true)
                    selectOnly(key)
                beginRight(point, { kind: "node", key: key })
                return
            }
            if (button !== Qt.LeftButton)
                return
            if (modifiers & (Qt.ControlModifier | Qt.ShiftModifier)) {
                toggle(key)
                gesture = "idle"
                return
            }
            if (selectedSet[key] !== true)
                selectOnly(key)
            else
                selectedWire = ""
            beginMove(point, key)
        }

        function commentPressed(key: string, button: int, modifiers: int, scene: point) {
            nodePressed(key, button, modifiers, scene)
            if (gesture === "right")
                rightTarget = { kind: "comment", key: key }
        }

        function pinPressed(node: string, pin: string, output: bool, button: int, modifiers: int, scene: point) {
            takeFocus(Qt.MouseFocusReason)
            if (button === Qt.RightButton) {
                beginRight(fromScene(scene), { kind: "pin", node: node, pin: pin, output: output })
                return
            }
            if (button !== Qt.LeftButton)
                return
            if (modifiers & Qt.AltModifier) {
                if (!canvas.readOnly)
                    canvas.disconnectRequested(node, pin)
                gesture = "idle"
                return
            }
            if (canvas.readOnly) {
                gesture = "idle"
                return
            }
            const info = pinOf(node, pin, output)
            beginLink(node, pin, output, (modifiers & Qt.ControlModifier) !== 0 && info !== null
                      && info.connected === true, fromScene(scene))
        }

        function backgroundPressed(point: point, button: int, modifiers: int) {
            takeFocus(Qt.MouseFocusReason)
            if (button === Qt.MiddleButton || (button === Qt.LeftButton && space)) {
                beginPan(point)
                return
            }
            if (button === Qt.LeftButton) {
                const hit = pinAround(point)
                if (hit !== null) {
                    const split = hit.pin.indexOf(":")
                    pinPressed(hit.node, hit.pin.substring(split + 1), hit.pin.substring(0, split) === "out", button,
                               modifiers, hit.scene)
                    return
                }
            }
            const at = toCanvas(point)
            const wire = wireAt(at)
            if (button === Qt.RightButton) {
                if (wire !== "")
                    selectWire(wire)
                beginRight(point, wire !== "" ? { kind: "wire", key: wire } : { kind: "canvas", key: "" })
                return
            }
            if (button !== Qt.LeftButton)
                return
            if (wire !== "") {
                selectWire(wire)
                gesture = "idle"
                return
            }
            beginMarquee(point, modifiers)
        }

        function backgroundDoubleClicked(point: point, button: int) {
            if (button !== Qt.LeftButton || canvas.readOnly)
                return
            const at = toCanvas(point)
            const wire = wireAt(at)
            if (wire !== "") {
                if (!machinePage) {
                    canvas.rerouteRequested(wire, at.x - Theme.size.bpReroute / 2, at.y - Theme.size.bpReroute / 2)
                } else {
                    const arrow = wireItems.get(wire)
                    if (arrow)
                        arrow.rename()
                }
                return
            }
            if (machinePage)
                addStateAt(point)
            else
                openPicker(point, "", "", "")
        }

        function pasteSpot(): point {
            const point = hoverHandler.hovered ? hoverHandler.point.position : center()
            return toCanvas(point)
        }

        function typing(): bool {
            const focus = canvas.Window.activeFocusItem
            return focus instanceof TextInput || focus instanceof TextEdit
        }

        function takeFocus(reason: int) {
            const chain = []
            let item = canvas.Window.activeFocusItem
            while (item !== null && item !== canvas) {
                chain.push(item)
                item = item.parent
            }
            if (item === canvas) {
                for (const entry of chain)
                    entry.focus = false
            }
            canvas.forceActiveFocus(reason)
        }

        function editingInside(): bool {
            let item = canvas.Window.activeFocusItem
            if (!(item instanceof TextInput || item instanceof TextEdit))
                return false
            while (item !== null && item !== canvas)
                item = item.parent
            return item === canvas
        }

        function restoreFocus() {
            if (!editingInside())
                takeFocus(Qt.PopupFocusReason)
        }

        function command(event: var): string {
            const control = (event.modifiers & Qt.ControlModifier) !== 0
            const plain = (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)) === 0
            switch (event.key) {
            case Qt.Key_Delete:
            case Qt.Key_Backspace:
                return plain ? "remove" : ""
            case Qt.Key_C:
                return control ? "copy" : plain && (event.modifiers & Qt.ShiftModifier) === 0 ? "comment" : ""
            case Qt.Key_V:
                if (control)
                    return "paste"
                return (event.modifiers & Qt.ShiftModifier) !== 0 && (event.modifiers & Qt.AltModifier) !== 0
                       ? "distributeV" : ""
            case Qt.Key_D:
                if (control)
                    return "duplicate"
                return (event.modifiers & Qt.ShiftModifier) !== 0 && (event.modifiers & Qt.AltModifier) === 0
                       ? "alignRight" : ""
            case Qt.Key_A:
                if (control)
                    return "all"
                return (event.modifiers & Qt.ShiftModifier) !== 0 && (event.modifiers & Qt.AltModifier) === 0
                       ? "alignLeft" : ""
            case Qt.Key_W:
                return (event.modifiers & Qt.ShiftModifier) !== 0 && (event.modifiers & Qt.AltModifier) === 0
                       && (event.modifiers & Qt.ControlModifier) === 0 ? "alignTop" : ""
            case Qt.Key_S:
                return (event.modifiers & Qt.ShiftModifier) !== 0 && (event.modifiers & Qt.AltModifier) === 0
                       && (event.modifiers & Qt.ControlModifier) === 0 ? "alignBottom" : ""
            case Qt.Key_H:
                return (event.modifiers & Qt.ShiftModifier) !== 0 && (event.modifiers & Qt.AltModifier) !== 0
                       && (event.modifiers & Qt.ControlModifier) === 0 ? "distributeH" : ""
            case Qt.Key_G:
                return (event.modifiers & Qt.AltModifier) !== 0
                       && (event.modifiers & (Qt.ControlModifier | Qt.MetaModifier)) === 0 ? "definition" : ""
            case Qt.Key_Q:
                return plain ? "straighten" : ""
            case Qt.Key_Z:
                if (!control)
                    return ""
                return (event.modifiers & Qt.ShiftModifier) !== 0 ? "redo" : "undo"
            case Qt.Key_Y:
                return control && (event.modifiers & Qt.ShiftModifier) === 0 ? "redo" : ""
            case Qt.Key_F9:
                return plain ? "breakpoint" : ""
            case Qt.Key_F:
                if (!control)
                    return plain ? "frame" : ""
                return (event.modifiers & Qt.ShiftModifier) !== 0 ? "profileFind" : "find"
            case Qt.Key_Home:
                return plain ? "fit" : ""
            case Qt.Key_Escape:
                return gesture !== "" || selectedWire !== "" || (canvas.selection ?? []).length > 0 ? "escape" : ""
            case Qt.Key_Space:
                return plain ? "space" : ""
            case Qt.Key_1:
            case Qt.Key_2:
            case Qt.Key_3:
            case Qt.Key_4:
            case Qt.Key_5:
            case Qt.Key_6:
            case Qt.Key_7:
            case Qt.Key_8:
            case Qt.Key_9:
                if (!plain || (event.modifiers & Qt.ShiftModifier) !== 0)
                    return ""
                return control ? "bookmarkSet" : "bookmarkJump"
            default:
                return ""
            }
        }

        function owns(event: var): bool {
            return !typing() && command(event) !== ""
        }

        function press(event: var) {
            if (typing()) {
                if (event.key === Qt.Key_Escape) {
                    takeFocus(Qt.OtherFocusReason)
                    event.accepted = true
                }
                return
            }
            const action = command(event)
            if (action === "")
                return
            event.accepted = true
            const keys = (canvas.selection ?? []).slice()
            switch (action) {
            case "undo":
                if (!canvas.readOnly)
                    canvas.undoRequested()
                break
            case "redo":
                if (!canvas.readOnly)
                    canvas.redoRequested()
                break
            case "space":
                if (!event.isAutoRepeat)
                    space = true
                break
            case "remove":
                if (canvas.readOnly)
                    break
                if (selectedWire !== "") {
                    const wire = selectedWire
                    selectedWire = ""
                    canvas.wireRemoved(wire)
                } else if (keys.length > 0) {
                    canvas.removeRequested(keys)
                }
                break
            case "copy":
                if (keys.length > 0)
                    canvas.copyRequested(keys)
                break
            case "paste":
                if (!canvas.readOnly) {
                    const spot = pasteSpot()
                    canvas.pasteRequested(spot.x, spot.y)
                }
                break
            case "duplicate":
                if (!canvas.readOnly && keys.length > 0)
                    canvas.duplicateRequested(keys)
                break
            case "all":
                selectedWire = ""
                setSelection([...nodeItems.keys(), ...commentItems.keys()])
                break
            case "breakpoint":
                if (!canvas.readOnly && !machinePage) {
                    for (const key of selectedNodes()) {
                        const kind = nodeData[key].kind ?? ""
                        if (kind !== "reroute" && kind !== "pure")
                            canvas.breakpointToggled(key)
                    }
                }
                break
            case "frame":
                canvas.frame(keys)
                break
            case "find":
                canvas.findRequested()
                break
            case "profileFind":
                canvas.profileFindRequested()
                break
            case "fit":
                canvas.fit()
                break
            case "comment":
                if (!canvas.readOnly && !machinePage)
                    canvas.commentRequested(keys)
                break
            case "bookmarkSet":
                canvas.bookmarkSetRequested(event.key - Qt.Key_1 + 1)
                break
            case "bookmarkJump":
                canvas.bookmarkJumpRequested(event.key - Qt.Key_1 + 1)
                break
            case "straighten":
                if (!canvas.readOnly)
                    straighten()
                break
            case "definition": {
                const chosen = selectedNodes()
                if (chosen.length === 1)
                    canvas.opened(chosen[0])
                break
            }
            case "alignLeft":
            case "alignRight":
            case "alignTop":
            case "alignBottom":
            case "distributeH":
            case "distributeV": {
                if (canvas.readOnly)
                    break
                const mode = action === "alignLeft" ? "left"
                             : action === "alignRight" ? "right"
                             : action === "alignTop" ? "top"
                             : action === "alignBottom" ? "bottom" : action
                alignSelected(mode)
                break
            }
            case "escape":
                if (gesture !== "") {
                    cancel()
                } else {
                    selectedWire = ""
                    setSelection([])
                }
                break
            }
        }
    }

    Timer {
        interval: Theme.motion.tick
        repeat: true // source-rule-allow R9: the canvas shows how long each running node has been active
        running: internal.ticking
        triggeredOnStart: true
        onTriggered: internal.now = Date.now()
    }

    ParallelAnimation {
        id: viewMotion

        onFinished: internal.commitView()

        NumberAnimation {
            id: glideX

            target: view
            property: "x"
            duration: Theme.motion.medium
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Theme.motion.standard
        }
        NumberAnimation {
            id: glideY

            target: view
            property: "y"
            duration: Theme.motion.medium
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Theme.motion.standard
        }
        NumberAnimation {
            id: glideZoom

            target: view
            property: "zoom"
            duration: Theme.motion.medium
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Theme.motion.standard
        }
    }

    Item {
        id: viewport

        anchors.fill: parent
        clip: true

        Rectangle {
            anchors.fill: parent
            color: Theme.colors.bpCanvas
        }

        GridDots {
            anchors.fill: parent
            viewX: view.x
            viewY: view.y
            zoom: view.zoom
        }

        HoverHandler {
            id: hoverHandler
        }

        T.AbstractButton {
            id: wirePlus

            readonly property var curve: internal.plusWire !== ""
                                         ? internal.wireItems.get(internal.plusWire)?.curve ?? null : null
            readonly property point middle: wirePlus.curve !== null
                                            ? Qt.point((wirePlus.curve.x0 + 3 * wirePlus.curve.c0x + 3 * wirePlus.curve.c1x
                                                        + wirePlus.curve.x1) / 8,
                                                       (wirePlus.curve.y0 + 3 * wirePlus.curve.c0y + 3 * wirePlus.curve.c1y
                                                        + wirePlus.curve.y1) / 8)
                                            : Qt.point(0, 0)
            readonly property point spot: internal.viewportOf(wirePlus.middle)

            objectName: "bpWirePlus"
            z: 3
            visible: wirePlus.curve !== null
            x: wirePlus.spot.x - width / 2
            y: wirePlus.spot.y - height / 2
            width: Theme.size.wirePlus
            height: width
            hoverEnabled: true
            focusPolicy: Qt.NoFocus
            Accessible.name: qsTr("Insert a block here…")
            onHoveredChanged: {
                if (!hovered && internal.wireUnderPointer === "")
                    internal.plusWire = ""
            }
            onClicked: {
                internal.menuAt = wirePlus.middle
                internal.insertHere(internal.plusWire)
            }

            contentItem: Icon {
                name: "plus"
                size: Theme.size.icon
                color: Theme.colors.knob
            }

            background: Item {
                Rectangle {
                    anchors.centerIn: parent
                    width: parent.width + 2 * Theme.space.xs
                    height: width
                    radius: width / 2
                    color: Theme.colors.accentRing
                }

                Rectangle {
                    anchors.fill: parent
                    radius: width / 2
                    color: Theme.colors.accent

                    StateLayer {
                        anchors.fill: parent
                        radius: parent.radius
                        hovered: wirePlus.hovered
                        pressed: wirePlus.down
                    }
                }
            }
        }

        WheelHandler {
            id: wheelHandler

            target: null
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: event => internal.wheel(event)
        }

        MouseArea {
            id: background

            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            preventStealing: true
            cursorShape: internal.gesture === "pan" || (internal.gesture === "right" && internal.travelled)
                         ? Qt.ClosedHandCursor : internal.space ? Qt.OpenHandCursor : Qt.ArrowCursor
            onPressed: mouse => internal.backgroundPressed(Qt.point(mouse.x, mouse.y), mouse.button, mouse.modifiers)
            onPositionChanged: mouse => internal.drag(Qt.point(mouse.x, mouse.y))
            onReleased: mouse => internal.release(Qt.point(mouse.x, mouse.y))
            onDoubleClicked: mouse => internal.backgroundDoubleClicked(Qt.point(mouse.x, mouse.y), mouse.button)
            onCanceled: internal.cancel()
        }

        Item {
            id: content

            objectName: "bpContent"
            x: -view.x * view.zoom
            y: -view.y * view.zoom
            scale: view.zoom
            transformOrigin: Item.TopLeft
            visible: canvas.problem === ""

            Repeater {
                model: commentRows

                onItemRemoved: (index, item) => internal.discard("comment", item)

                delegate: CommentBox {
                    id: note

                    readOnly: canvas.readOnly
                    selected: internal.selectedSet[note.key] === true
                    moveX: internal.movingSet[note.key] === true ? internal.moveX : 0
                    moveY: internal.movingSet[note.key] === true ? internal.moveY : 0
                    Component.onCompleted: internal.register("comment", note, internal.commentData)
                    onTitlePressed: (button, modifiers, scene) => internal.commentPressed(note.key, button, modifiers,
                                                                                          scene)
                    onTitleMoved: scene => internal.drag(internal.fromScene(scene))
                    onTitleReleased: scene => internal.release(internal.fromScene(scene))
                    onRenamed: title => canvas.commentEdited(note.key, { title: title })
                    onResized: (width, height) => canvas.commentEdited(note.key, { width: width, height: height })
                    onRenameFinished: internal.takeFocus(Qt.OtherFocusReason)
                }
            }

            Repeater {
                model: internal.machinePage ? null : wireRows

                onItemRemoved: (index, item) => internal.discard("wire", item)

                delegate: BlueprintWire {
                    id: line

                    readonly property var from: internal.holderOf(line.info.from ?? "")
                    readonly property var to: internal.holderOf(line.info.to ?? "")

                    visible: line.from !== null && line.from.held
                    start: line.from !== null && line.from.held ? Qt.point(line.from.x + line.from.outX,
                                                                          line.from.y + line.from.anchorY("out", line.info.fromPin ?? ""))
                                                                : Qt.point(0, 0)
                    end: line.to !== null && line.to.held ? Qt.point(line.to.x + line.to.inX,
                                                                     line.to.y + line.to.anchorY("in", line.info.toPin ?? ""))
                                                          : Qt.point(0, 0)
                    selected: internal.selectedWire === line.key
                    faded: canvas.debugging && !(internal.reachedSet[line.info.from ?? ""] === true
                                                 && internal.reachedSet[line.info.to ?? ""] === true)
                    Component.onCompleted: internal.register("wire", line, internal.wireData)
                }
            }

            Shape {
                id: insertWireHint

                readonly property var wireItem: internal.wireTarget !== "" ? internal.wireItems.get(internal.wireTarget) ?? null
                                                                           : null
                readonly property var curve: insertWireHint.wireItem !== null ? insertWireHint.wireItem.curve : null

                objectName: "bpInsertWire"
                visible: insertWireHint.curve !== null
                preferredRendererType: Shape.CurveRenderer

                ShapePath {
                    strokeColor: Theme.colors.accent
                    strokeWidth: Theme.size.bpWireSelected + Theme.size.stroke
                    strokeStyle: ShapePath.SolidLine
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    startX: insertWireHint.curve !== null ? insertWireHint.curve.x0 : 0
                    startY: insertWireHint.curve !== null ? insertWireHint.curve.y0 : 0

                    PathCubic {
                        control1X: insertWireHint.curve !== null ? insertWireHint.curve.c0x : 0
                        control1Y: insertWireHint.curve !== null ? insertWireHint.curve.c0y : 0
                        control2X: insertWireHint.curve !== null ? insertWireHint.curve.c1x : 0
                        control2Y: insertWireHint.curve !== null ? insertWireHint.curve.c1y : 0
                        x: insertWireHint.curve !== null ? insertWireHint.curve.x1 : 0
                        y: insertWireHint.curve !== null ? insertWireHint.curve.y1 : 0
                    }
                }
            }

            Repeater {
                model: internal.machinePage ? wireRows : null

                onItemRemoved: (index, item) => internal.discard("wire", item)

                delegate: TransitionWire {
                    id: arrow

                    readonly property var from: internal.holderOf(arrow.info.from ?? "")
                    readonly property var to: internal.holderOf(arrow.info.to ?? "")

                    visible: arrow.from !== null && arrow.from.held && arrow.to !== null && arrow.to.held
                    fromRect: arrow.from !== null && arrow.from.held ? Qt.rect(arrow.from.x, arrow.from.y,
                                                                              arrow.from.width, arrow.from.height)
                                                                     : Qt.rect(0, 0, 0, 0)
                    toRect: arrow.to !== null && arrow.to.held ? Qt.rect(arrow.to.x, arrow.to.y, arrow.to.width,
                                                                         arrow.to.height)
                                                               : Qt.rect(0, 0, 0, 0)
                    lane: internal.lanes[arrow.key] ?? 0
                    selected: internal.selectedWire === arrow.key
                    readOnly: canvas.readOnly
                    Component.onCompleted: internal.register("wire", arrow, internal.wireData)
                    onLabelPressed: (button, modifiers, scene) => internal.transitionPressed(arrow.key, button, scene)
                    onLabelMoved: scene => internal.drag(internal.fromScene(scene))
                    onLabelReleased: scene => internal.release(internal.fromScene(scene))
                    onRenamed: text => canvas.transitionLabelEdited(arrow.key, text)
                    onRenameFinished: internal.takeFocus(Qt.OtherFocusReason)
                }
            }

            Repeater {
                id: pulses

                model: 12

                delegate: WirePulse {}
            }

            Repeater {
                model: internal.machinePage ? null : nodeRows

                onItemRemoved: (index, item) => internal.discard("node", item)

                delegate: BlueprintNode {
                    id: block

                    readOnly: canvas.readOnly
                    selected: internal.selectedSet[block.key] === true
                    moveX: internal.movingSet[block.key] === true ? internal.moveX : 0
                    moveY: internal.movingSet[block.key] === true ? internal.moveY : 0
                    faded: canvas.debugging && internal.reachedSet[block.key] !== true
                    paused: canvas.pausedNode !== "" && canvas.pausedNode === block.key
                    values: canvas.pinValues ? canvas.pinValues[block.key] ?? null : null
                    targets: internal.targets === null ? null : internal.targets[block.key] ?? ({})
                    keyName: canvas.keyName
                    hintOf: canvas.describePin
                    acceptPin: (node, pin, output, scene) => internal.acceptPin(node, pin, output, scene)
                    pinNear: (node, scene) => internal.pinWithin(node, scene)
                    revealOptional: internal.link !== null && internal.hover !== null && internal.hover.node === block.key
                    Component.onCompleted: {
                        internal.register("node", block, internal.nodeData)
                        internal.noteSize(block.key, block.width, block.height)
                    }
                    onWidthChanged: internal.noteSize(block.key, block.width, block.height)
                    onHeightChanged: internal.noteSize(block.key, block.width, block.height)
                    onBodyPressed: (button, modifiers, scene) => internal.nodePressed(block.key, button, modifiers,
                                                                                      scene)
                    onBodyMoved: scene => internal.drag(internal.fromScene(scene))
                    onBodyReleased: scene => internal.release(internal.fromScene(scene))
                    onBodyDoubleClicked: button => {
                        if (button === Qt.LeftButton && !block.reroute)
                            canvas.opened(block.key)
                    }
                    onPinPressed: (pin, output, button, modifiers, scene) => internal.pinPressed(block.key, pin, output,
                                                                                                 button, modifiers, scene)
                    onPinMoved: scene => internal.drag(internal.fromScene(scene))
                    onPinReleased: scene => internal.release(internal.fromScene(scene))
                    onValueEdited: (pin, value) => canvas.valueEdited(block.key, pin, value)
                    onPickRequested: (pin, kind) => canvas.pickRequested(block.key, pin, kind)
                    onEditFinished: internal.takeFocus(Qt.OtherFocusReason)
                    onHintShown: (text, scene) => internal.hint = { text: text, at: internal.fromScene(scene) }
                    onHintHidden: internal.hint = null
                    onChoicesRequested: (pin, scene) => internal.openChoices(block.key, pin, scene)
                    onFixReplaceRequested: canvas.fixReplaceRequested(block.key, block.info.fixControl ?? "")
                    onFixDeleteRequested: canvas.fixDeleteRequested(block.key)
                }
            }

            Repeater {
                model: internal.machinePage ? nodeRows : null

                onItemRemoved: (index, item) => internal.discard("node", item)

                delegate: StateNode {
                    id: card

                    readOnly: canvas.readOnly
                    selected: internal.selectedSet[card.key] === true
                    target: internal.stateTarget === card.key
                    moveX: internal.movingSet[card.key] === true ? internal.moveX : 0
                    moveY: internal.movingSet[card.key] === true ? internal.moveY : 0
                    now: internal.now
                    Component.onCompleted: {
                        internal.register("node", card, internal.nodeData)
                        internal.noteSize(card.key, card.width, card.height)
                    }
                    onWidthChanged: internal.noteSize(card.key, card.width, card.height)
                    onHeightChanged: internal.noteSize(card.key, card.width, card.height)
                    onBodyPressed: (button, modifiers, scene) => internal.nodePressed(card.key, button, modifiers,
                                                                                     scene)
                    onBodyMoved: scene => internal.drag(internal.fromScene(scene))
                    onBodyReleased: scene => internal.release(internal.fromScene(scene))
                    onBodyDoubleClicked: button => {
                        if (button === Qt.LeftButton)
                            canvas.opened(card.key)
                    }
                    onRingPressed: (button, scene) => internal.ringPressed(card.key, button, scene)
                    onRingMoved: scene => internal.drag(internal.fromScene(scene))
                    onRingReleased: scene => internal.release(internal.fromScene(scene))
                    onRenamed: name => canvas.stateRenamed(card.key, name)
                    onRenameFinished: internal.takeFocus(Qt.OtherFocusReason)
                }
            }

            Shape {
                objectName: "bpDragWire"
                visible: internal.link !== null && internal.travelled
                preferredRendererType: Shape.CurveRenderer

                ShapePath {
                    strokeColor: BlueprintLook.pin(internal.link !== null ? internal.link.type : "")
                    strokeWidth: Theme.size.bpWire
                    strokeStyle: internal.link !== null && internal.link.rewire ? ShapePath.DashLine
                                                                                : ShapePath.SolidLine
                    dashPattern: [Theme.space.xxs, Theme.space.xxs]
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    startX: internal.linkCurve.x0
                    startY: internal.linkCurve.y0

                    PathCubic {
                        control1X: internal.linkCurve.c0x
                        control1Y: internal.linkCurve.c0y
                        control2X: internal.linkCurve.c1x
                        control2Y: internal.linkCurve.c1y
                        x: internal.linkCurve.x1
                        y: internal.linkCurve.y1
                    }
                }
            }

            Rectangle {
                id: bubble

                readonly property var item: {
                    const holder = canvas.pausedNode !== "" ? internal.holderOf(canvas.pausedNode) : null
                    return holder !== null && holder.held ? holder.item : null
                }
                readonly property var lines: {
                    const values = canvas.pinValues ? canvas.pinValues[canvas.pausedNode] ?? null : null
                    const info = internal.nodeData[canvas.pausedNode]
                    if (!values || !info)
                        return []
                    const pins = (info.inputs ?? []).concat(info.outputs ?? [])
                    return Object.keys(values).map(name => {
                        const pin = pins.find(entry => entry.name === name)
                        const label = pin && (pin.label ?? "") !== "" ? pin.label : name
                        return qsTr("%1 = %2").arg(label).arg(values[name])
                    })
                }

                objectName: "bpBubble"
                visible: item !== null && lines.length > 0
                x: item !== null ? item.x + Theme.size.bpBubbleIndent : 0
                y: item !== null ? item.y + item.height + Theme.space.sm : 0
                z: 2
                width: bubbleText.implicitWidth + 2 * (Theme.space.sm + Theme.space.xxs / 2)
                height: bubbleText.implicitHeight + 2 * Theme.space.xs + Theme.space.xxs
                radius: Theme.radius.md
                color: Theme.colors.bpBubble
                border.width: Theme.size.stroke
                border.color: Theme.colors.bpBubbleStroke

                Loader {
                    id: bubbleText

                    anchors.centerIn: parent
                    active: bubble.visible

                    sourceComponent: Text {
                        objectName: "bpBubbleText"
                        textFormat: Text.PlainText
                        text: bubble.lines.join("\n")
                        color: Theme.colors.textPrimary
                        font: Theme.type.mono.font
                    }
                }
            }
        }

        Rectangle {
            objectName: "bpMarquee"
            visible: internal.gesture === "marquee" && internal.travelled
            x: internal.marquee.x
            y: internal.marquee.y
            width: internal.marquee.width
            height: internal.marquee.height
            color: Theme.colors.accentSubtle
            border.width: Theme.size.stroke
            border.color: Theme.colors.accent
        }

        Item {
            objectName: "bpReason"
            visible: internal.reason !== "" && internal.link !== null
            x: Math.min(viewport.width - width - Theme.space.sm,
                        (internal.link !== null ? (internal.link.endX - view.x) * view.zoom : 0) + Theme.space.lg)
            y: Math.max(Theme.space.sm, (internal.link !== null ? (internal.link.endY - view.y) * view.zoom : 0)
                        - height - Theme.space.sm)
            width: reasonRow.implicitWidth + 2 * Theme.size.tipPaddingH
            height: reasonRow.implicitHeight + 2 * Theme.size.tipPaddingV

            PopupSurface {
                anchors.fill: parent
                radius: Theme.radius.tip
            }

            Row {
                id: reasonRow

                anchors.centerIn: parent
                spacing: Theme.space.sm

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: "xc"
                    size: Theme.size.iconSmall
                    color: Theme.colors.dangerText
                }

                Text {
                    id: reasonText

                    objectName: "bpReasonText"
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: internal.reason
                    color: Theme.colors.textPrimary
                    font: Theme.type.small.font
                }
            }
        }

        Item {
            objectName: "bpHint"
            visible: internal.hint !== null
            x: internal.hint !== null ? Math.max(Theme.space.sm, Math.min(viewport.width - width - Theme.space.sm,
                                                                          internal.hint.at.x - width / 2)) : 0
            y: internal.hint !== null ? Math.max(Theme.space.sm, internal.hint.at.y - height - Theme.space.xs) : 0
            width: Math.min(Theme.size.tipWidth, hintText.implicitWidth + 2 * Theme.size.tipPaddingH)
            height: hintText.height + 2 * Theme.size.tipPaddingV

            PopupSurface {
                anchors.fill: parent
                radius: Theme.radius.tip
            }

            Text {
                id: hintText

                objectName: "bpHintText"
                anchors.centerIn: parent
                width: Math.min(Theme.size.tipWidth - 2 * Theme.size.tipPaddingH, implicitWidth)
                textFormat: Text.PlainText
                text: internal.hint !== null ? internal.hint.text : ""
                wrapMode: Text.Wrap
                color: Theme.colors.textSecondary
                font: Theme.type.small.font
            }
        }

        Item {
            objectName: "bpInsertHint"
            visible: internal.insertHint !== null
            x: internal.insertHint !== null ? Math.max(Theme.space.sm, Math.min(viewport.width - width - Theme.space.sm,
                                                                          internal.insertHint.at.x - width / 2)) : 0
            y: internal.insertHint !== null ? Math.max(Theme.space.sm,
                                                       internal.insertHint.at.y + Theme.space.md) : 0
            width: insertHintText.implicitWidth + 2 * Theme.size.tipPaddingH
            height: insertHintText.height + 2 * Theme.size.tipPaddingV

            PopupSurface {
                anchors.fill: parent
                radius: Theme.radius.tip
            }

            Text {
                id: insertHintText

                objectName: "bpInsertHintText"
                anchors.centerIn: parent
                textFormat: Text.PlainText
                text: qsTr("Insert between")
                color: Theme.colors.textPrimary
                font: Theme.type.small.font
            }
        }

        DropArea {
            anchors.fill: parent
            keys: ["application/x-gamescrcpy-blueprint"]
            onDropped: drop => {
                if (canvas.readOnly)
                    return
                const source = drop.source
                const payload = source ? source["payload"] : null
                const at = internal.toCanvas(Qt.point(drop.x, drop.y))
                const key = internal.nodeAt(at, "")
                let pin = ""
                if (key !== "") {
                    const item = internal.nodeItems.get(key)
                    pin = item.pinAt(at.y - item.y, at.x - item.x < item.width / 2 ? "in" : "out")
                }
                drop.accept()
                const itemKey = payload ? (payload.item ?? "") : ""
                const isVariable = (payload !== null && payload !== undefined && (payload.placeSet ?? "") !== "")
                                   || itemKey.startsWith("variable:") || itemKey.startsWith("local:")
                if (isVariable && (payload.mode ?? "") === "") {
                    variableMenu.payload = payload
                    variableMenu.dropX = at.x
                    variableMenu.dropY = at.y
                    variableMenu.nodeKey = key
                    variableMenu.pinName = pin
                    const spot = viewport.mapToItem(canvas, drop.x, drop.y)
                    variableMenu.popup(spot.x, spot.y)
                    return
                }
                canvas.dropped(payload, at.x, at.y, key, pin)
            }
        }

        InlineAlert {
            objectName: "bpProblem"
            anchors.centerIn: parent
            width: Math.min(parent.width - 2 * Theme.space.xl, Theme.size.dialogWidth + Theme.size.sideNav)
            visible: canvas.problem !== ""
            tone: "bad"
            title: canvas.problem
            technicalDetail: canvas.problemDetail
        }

        InlineAlert {
            objectName: "bpAwaitingComponent"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: Theme.space.md
            width: Math.min(parent.width - 2 * Theme.space.xl, Theme.size.dialogWidth + Theme.size.sideNav)
            visible: canvas.awaitingComponent && canvas.problem === ""
            tone: "warn"
            title: qsTr("Reading the component information…")
        }

        Loader {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: Theme.space.md
            active: canvas.minimap && canvas.problem === ""
            sourceComponent: BlueprintMinimap {
                model: nodeRows
                itemOf: internal.itemOf
                viewRect: Qt.rect(view.x, view.y, viewport.width / view.zoom, viewport.height / view.zoom)
                onPanTo: (x, y) => {
                    viewMotion.stop()
                    view.x = x - viewport.width / (2 * view.zoom)
                    view.y = y - viewport.height / (2 * view.zoom)
                }
                onPanDone: internal.commitView()
            }
        }

        Item {
            id: tools

            objectName: "bpToolbar"
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            anchors.margins: Theme.space.md
            width: toolsRow.implicitWidth + 2 * Theme.space.xs
            height: Theme.size.canvasToolsSmall
            visible: canvas.problem === ""

            GlassPanel {
                anchors.fill: parent
                level: GlassPanel.Thick
                radius: height / 2
            }

            Row {
                id: toolsRow

                anchors.centerIn: parent
                spacing: Theme.space.xxs

                ToolbarButton {
                    objectName: "bpFit"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "fit"
                    text: qsTr("Fit everything")
                    onClicked: canvas.fit()
                }

                T.AbstractButton {
                    id: zoomLevel

                    objectName: "bpZoomReset"
                    anchors.verticalCenter: parent.verticalCenter
                    implicitWidth: zoomMetrics.advanceWidth + 2 * Theme.space.xs
                    implicitHeight: Theme.size.toolButton
                    hoverEnabled: true
                    focusPolicy: Qt.TabFocus
                    Accessible.name: qsTr("Zoom %1%, set to 100%").arg(Math.round(view.zoom * 100))
                    onClicked: internal.zoomAt(1, internal.center())

                    contentItem: Text {
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        textFormat: Text.PlainText
                        text: qsTr("%1%").arg(Math.round(view.zoom * 100))
                        color: zoomLevel.hovered ? Theme.colors.textPrimary : Theme.colors.textSecondary
                        font: Theme.type.cap.figures
                    }

                    background: StateLayer {
                        radius: Theme.radius.md
                        hovered: zoomLevel.hovered
                        pressed: zoomLevel.down
                    }

                    Tooltip {
                        y: zoomLevel.height + Theme.space.sm
                        text: qsTr("Zoom to 100%")
                        wanted: zoomLevel.hovered && !zoomLevel.down
                    }

                    TextMetrics {
                        id: zoomMetrics

                        font: Theme.type.cap.figures
                        text: qsTr("%1%").arg(200)
                    }
                }

                ToolbarButton {
                    objectName: "bpZoomIn"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "zoom-in"
                    text: qsTr("Zoom in")
                    enabled: view.zoom < canvas.maximumZoom
                    onClicked: internal.zoomAt(view.zoom * 1.25, internal.center())
                }

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !canvas.readOnly
                    width: Theme.size.stroke
                    height: Theme.size.toolbarSeparator - Theme.space.xxs
                    color: Theme.glass.divider
                }

                ToolbarButton {
                    objectName: "bpAddState"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !canvas.readOnly && internal.machinePage
                    iconName: "plus"
                    text: qsTr("Add a state")
                    onClicked: internal.addStateAt(internal.center())
                }

                ToolbarButton {
                    objectName: "bpCommentBox"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !canvas.readOnly && !internal.machinePage
                    iconName: "comment"
                    text: qsTr("Comment box")
                    shortcut: "C"
                    onClicked: canvas.commentRequested((canvas.selection ?? []).slice())
                }

                ToolbarButton {
                    objectName: "bpArrange"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !canvas.readOnly
                    iconName: "layout"
                    text: internal.machinePage ? qsTr("Tidy up") : qsTr("Arrange")
                    onClicked: canvas.arrangeRequested()
                }

                ToolbarButton {
                    id: toolsMore

                    objectName: "bpToolsMore"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "dots"
                    text: qsTr("More")
                    onClicked: toolsMenu.popup(toolsMore, 0, -toolsMenu.implicitHeight - Theme.space.xs)

                    Menu {
                        id: toolsMenu

                        MenuItem {
                            objectName: "bpZoomOut"
                            iconName: "minus"
                            text: qsTr("Zoom out")
                            enabled: view.zoom > canvas.minimumZoom
                            onTriggered: internal.zoomAt(view.zoom / 1.25, internal.center())
                        }

                        MenuSeparator {}

                        MenuItem {
                            objectName: "bpSnap"
                            iconName: "grip"
                            text: qsTr("Snap to the grid")
                            toggle: true
                            checked: canvas.snap
                            onTriggered: canvas.snap = !canvas.snap
                        }

                        MenuItem {
                            objectName: "bpMinimap"
                            iconName: "layout"
                            text: qsTr("Minimap")
                            toggle: true
                            checked: canvas.minimap
                            onTriggered: canvas.minimap = !canvas.minimap
                        }
                    }
                }
            }
        }
    }

    BlueprintPicker {
        id: picker

        catalog: canvas.catalog
        favorites: canvas.favorites
        onChosen: (id, x, y, node, pin) => {
            const wire = internal.pickerWire
            internal.pickerWire = ""
            if (wire !== "")
                canvas.insertBlockRequested(wire, id)
            else
                canvas.addChosen(id, x, y, node, pin)
        }
        onFavoriteToggled: id => canvas.favoriteToggled(id)
        onClosed: internal.restoreFocus()
    }

    TextMetrics {
        id: choiceMeasure

        font: Theme.type.text13.font
    }

    T.Popup {
        id: choiceMenu

        property string node: ""
        property string pin: ""
        property var raw: null
        property var choices: []
        readonly property PopupFollower follower: PopupFollower {
            target: choiceMenu
            dismissible: true
            pressOutside: PopupFollower.Closes
        }

        objectName: "bpChoices"
        width: Theme.size.menuWidth
        padding: Theme.space.xs + Theme.space.xxs
        margins: Theme.space.sm
        closePolicy: T.Popup.CloseOnEscape
        implicitHeight: choiceList.implicitHeight + topPadding + bottomPadding
        onClosed: internal.restoreFocus()

        background: PopupSurface {}

        contentItem: Column {
            id: choiceList

            Repeater {
                model: choiceMenu.choices

                delegate: T.ItemDelegate {
                    id: option

                    required property var modelData

                    objectName: "pinChoice_" + (modelData.value ?? "")
                    width: choiceMenu.availableWidth
                    implicitHeight: Theme.size.menuItem
                    hoverEnabled: true
                    horizontalPadding: Theme.space.sm
                    Accessible.name: modelData.text ?? ""
                    onClicked: {
                        const value = option.modelData.value
                        const node = choiceMenu.node
                        const pin = choiceMenu.pin
                        const before = choiceMenu.raw
                        choiceMenu.close()
                        if (value !== before)
                            canvas.valueEdited(node, pin, value)
                    }

                    contentItem: Item {
                        Text {
                            anchors.left: parent.left
                            anchors.right: mark.left
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: option.modelData.text ?? ""
                            elide: Text.ElideRight
                            color: Theme.colors.textPrimary
                            font: Theme.type.text13.font
                        }

                        Icon {
                            id: mark

                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            visible: option.modelData.value === choiceMenu.raw
                            name: "check"
                            size: Theme.size.iconSmall
                            color: Theme.colors.accentText
                        }
                    }

                    background: Rectangle {
                        radius: Theme.radius.sm
                        color: option.hovered ? Theme.colors.statePress : "transparent"
                    }
                }
            }
        }
    }

    Menu {
        id: nodeMenu

        property string target: ""
        property var referenceWhats: []
        property bool definable: false
        readonly property var info: internal.nodeData[target] ?? ({})
        readonly property string breakpoint: info.breakpoint ?? ""
        readonly property string kind: info.kind ?? ""
        readonly property bool several: internal.selectedNodes().length > 1

        objectName: "bpNodeMenu"
        onClosed: internal.restoreFocus()
        onAboutToShow: nodeMenu.definable = canvas.hasDefinition(nodeMenu.target)

        MenuItem {
            objectName: "bpMenuDelete"
            visible: !canvas.readOnly
            height: !canvas.readOnly ? implicitHeight : 0
            iconName: "trash-2"
            text: qsTr("Delete")
            shortcut: "Del"
            danger: true
            onTriggered: canvas.removeRequested((canvas.selection ?? []).slice())
        }
        MenuItem {
            objectName: "bpMenuReconnect"
            visible: !canvas.readOnly
            height: !canvas.readOnly ? implicitHeight : 0
            iconName: "unlink"
            text: qsTr("Delete and reconnect")
            onTriggered: canvas.reconnectRequested((canvas.selection ?? []).slice())
        }
        MenuItem {
            objectName: "bpMenuDuplicate"
            visible: !canvas.readOnly
            height: !canvas.readOnly ? implicitHeight : 0
            iconName: "copy"
            text: qsTr("Duplicate")
            shortcut: "Ctrl+D"
            onTriggered: canvas.duplicateRequested((canvas.selection ?? []).slice())
        }
        MenuItem {
            objectName: "bpMenuCopy"
            text: qsTr("Copy as text")
            shortcut: "Ctrl+C"
            onTriggered: canvas.copyRequested((canvas.selection ?? []).slice())
        }
        MenuSeparator {}
        MenuItem {
            objectName: "bpMenuStraighten"
            visible: internal.canStraighten()
            height: internal.canStraighten() ? implicitHeight : 0
            iconName: "workflow"
            text: qsTr("Straighten the connection")
            shortcut: "Q"
            onTriggered: internal.straighten()
        }
        Menu {
            id: alignMenu

            objectName: "bpMenuAlignment"
            title: qsTr("Alignment")
            iconName: "align-start-vertical"
            enabled: nodeMenu.several

            MenuItem {
                objectName: "bpMenuAlignLeft"
                iconName: "align-start-vertical"
                text: qsTr("Align left")
                shortcut: "Shift+A"
                onTriggered: internal.alignSelected("left")
            }
            MenuItem {
                objectName: "bpMenuAlignRight"
                iconName: "align-end-vertical"
                text: qsTr("Align right")
                shortcut: "Shift+D"
                onTriggered: internal.alignSelected("right")
            }
            MenuItem {
                objectName: "bpMenuAlignTop"
                iconName: "align-start-horizontal"
                text: qsTr("Align top")
                shortcut: "Shift+W"
                onTriggered: internal.alignSelected("top")
            }
            MenuItem {
                objectName: "bpMenuAlignBottom"
                iconName: "align-end-horizontal"
                text: qsTr("Align bottom")
                shortcut: "Shift+S"
                onTriggered: internal.alignSelected("bottom")
            }
            MenuSeparator {}
            MenuItem {
                objectName: "bpMenuDistributeH"
                iconName: "align-horizontal-distribute-center"
                text: qsTr("Distribute horizontally")
                shortcut: "Shift+Alt+H"
                onTriggered: internal.alignSelected("distributeH")
            }
            MenuItem {
                objectName: "bpMenuDistributeV"
                iconName: "align-vertical-distribute-center"
                text: qsTr("Distribute vertically")
                shortcut: "Shift+Alt+V"
                onTriggered: internal.alignSelected("distributeV")
            }
        }
        MenuItem {
            objectName: "bpMenuFindReferences"
            visible: !canvas.machine && (nodeMenu.referenceWhats ?? []).length > 0
            height: !canvas.machine && (nodeMenu.referenceWhats ?? []).length > 0 ? implicitHeight : 0
            iconName: "link"
            text: qsTr("Find references")
            onTriggered: canvas.findReferencesRequested(nodeMenu.referenceWhats)
        }
        MenuItem {
            objectName: "bpMenuCollapse"
            visible: !canvas.readOnly && nodeMenu.several
            height: !canvas.readOnly && nodeMenu.several ? implicitHeight : 0
            text: qsTr("Collapse into a function")
            onTriggered: canvas.collapseRequested(internal.selectedNodes())
        }
        MenuItem {
            objectName: "bpMenuCollapseGraph"
            visible: !canvas.readOnly && nodeMenu.several
            height: !canvas.readOnly && nodeMenu.several ? implicitHeight : 0
            text: qsTr("Collapse into a collapsed graph")
            onTriggered: canvas.collapseNodesRequested(internal.selectedNodes())
        }
        MenuItem {
            objectName: "bpMenuCollapseMacro"
            visible: !canvas.readOnly && nodeMenu.several
            height: !canvas.readOnly && nodeMenu.several ? implicitHeight : 0
            text: qsTr("Collapse into a macro")
            onTriggered: canvas.collapseToMacroRequested(internal.selectedNodes())
        }
        MenuItem {
            objectName: "bpMenuExpand"
            visible: !canvas.readOnly && nodeMenu.kind === "collapsed"
            height: !canvas.readOnly && nodeMenu.kind === "collapsed" ? implicitHeight : 0
            text: qsTr("Expand the collapsed graph")
            onTriggered: canvas.expandRequested(nodeMenu.target)
        }
        MenuSeparator {
            visible: !canvas.readOnly && nodeMenu.kind !== "reroute" && nodeMenu.kind !== "pure"
            height: !canvas.readOnly && nodeMenu.kind !== "reroute" && nodeMenu.kind !== "pure" ? implicitHeight : 0
        }
        MenuItem {
            objectName: "bpMenuBreakpoint"
            visible: !canvas.readOnly && nodeMenu.kind !== "reroute" && nodeMenu.kind !== "pure"
            height: !canvas.readOnly && nodeMenu.kind !== "reroute" && nodeMenu.kind !== "pure" ? implicitHeight : 0
            text: nodeMenu.breakpoint === "" ? qsTr("Set a breakpoint") : qsTr("Remove the breakpoint")
            shortcut: "F9"
            onTriggered: canvas.breakpointToggled(nodeMenu.target)
        }
        MenuItem {
            objectName: "bpMenuBreakpointEnable"
            visible: !canvas.readOnly && (nodeMenu.breakpoint === "on" || nodeMenu.breakpoint === "off")
            height: !canvas.readOnly && (nodeMenu.breakpoint === "on" || nodeMenu.breakpoint === "off") ? implicitHeight : 0
            text: nodeMenu.breakpoint === "off" ? qsTr("Enable the breakpoint") : qsTr("Disable the breakpoint")
            onTriggered: canvas.breakpointEnabled(nodeMenu.target, nodeMenu.breakpoint === "off")
        }
        MenuSeparator {}
        MenuItem {
            objectName: "bpMenuDefinition"
            visible: !nodeMenu.several
            height: !nodeMenu.several ? implicitHeight : 0
            iconName: "navigation"
            text: qsTr("Go to definition")
            shortcut: "Alt+G"
            enabled: nodeMenu.definable
            onTriggered: canvas.opened(nodeMenu.target)
        }
        MenuItem {
            objectName: "bpMenuComment"
            visible: !canvas.readOnly && !internal.machinePage
            height: !canvas.readOnly && !internal.machinePage ? implicitHeight : 0
            iconName: "panel-top"
            text: qsTr("Add a comment box")
            shortcut: "C"
            onTriggered: canvas.commentRequested((canvas.selection ?? []).slice())
        }
    }

    Menu {
        id: wireMenu

        property string target: ""

        objectName: "bpWireMenu"
        onClosed: internal.restoreFocus()

        MenuItem {
            objectName: "bpMenuInsert"
            visible: !internal.machinePage && (internal.wireData[wireMenu.target]?.type ?? "") === "exec"
            height: !internal.machinePage && (internal.wireData[wireMenu.target]?.type ?? "") === "exec" ? implicitHeight : 0
            enabled: !canvas.readOnly
            iconName: "plus"
            text: qsTr("Insert a block here…")
            onTriggered: Qt.callLater(() => internal.insertHere(wireMenu.target))
        }
        MenuItem {
            objectName: "bpMenuDisconnect"
            enabled: !canvas.readOnly
            iconName: internal.machinePage ? "trash-2" : "unlink"
            text: internal.machinePage ? qsTr("Remove the transition") : qsTr("Disconnect")
            danger: internal.machinePage
            onTriggered: canvas.wireRemoved(wireMenu.target)
        }
        MenuItem {
            objectName: "bpMenuTransitionLabel"
            visible: internal.machinePage
            height: internal.machinePage ? implicitHeight : 0
            enabled: !canvas.readOnly
            iconName: "pencil"
            text: qsTr("Edit the reason")
            onTriggered: {
                const arrow = internal.wireItems.get(wireMenu.target)
                if (arrow)
                    arrow.rename()
            }
        }
        MenuItem {
            objectName: "bpMenuReroute"
            visible: !internal.machinePage
            height: !internal.machinePage ? implicitHeight : 0
            enabled: !canvas.readOnly
            text: qsTr("Add a reroute point")
            onTriggered: canvas.rerouteRequested(wireMenu.target, internal.menuAt.x - Theme.size.bpReroute / 2,
                                                 internal.menuAt.y - Theme.size.bpReroute / 2)
        }
    }

    Menu {
        id: stateMenu

        property string target: ""
        property bool definable: false
        readonly property var info: internal.nodeData[target] ?? ({})

        objectName: "bpStateMenu"
        onClosed: internal.restoreFocus()
        onAboutToShow: stateMenu.definable = canvas.hasDefinition(stateMenu.target)

        MenuItem {
            objectName: "bpStateDefinition"
            iconName: "navigation"
            text: qsTr("Go to definition")
            shortcut: "Alt+G"
            enabled: stateMenu.definable
            onTriggered: canvas.opened(stateMenu.target)
        }
        MenuItem {
            objectName: "bpStateRename"
            visible: !canvas.readOnly
            height: !canvas.readOnly ? implicitHeight : 0
            iconName: "pencil"
            text: qsTr("Rename")
            onTriggered: {
                const card = internal.nodeItems.get(stateMenu.target)
                if (card)
                    card.rename()
            }
        }
        MenuItem {
            objectName: "bpStateStart"
            visible: !canvas.readOnly && stateMenu.info.start !== true
            height: !canvas.readOnly && stateMenu.info.start !== true ? implicitHeight : 0
            iconName: "play"
            text: qsTr("Set as the start state")
            onTriggered: canvas.startStateSet(stateMenu.target)
        }
        MenuItem {
            objectName: "bpStateCopy"
            iconName: "copy"
            text: qsTr("Copy as text")
            shortcut: "Ctrl+C"
            onTriggered: canvas.copyRequested((canvas.selection ?? []).slice())
        }
        MenuItem {
            objectName: "bpStateDelete"
            visible: !canvas.readOnly
            height: !canvas.readOnly ? implicitHeight : 0
            iconName: "trash-2"
            text: qsTr("Delete")
            shortcut: "Del"
            danger: true
            onTriggered: canvas.removeRequested((canvas.selection ?? []).slice())
        }
    }

    Menu {
        id: machineMenu

        property point at: Qt.point(0, 0)

        objectName: "bpMachineMenu"
        onClosed: internal.restoreFocus()

        MenuItem {
            objectName: "bpMenuAddState"
            iconName: "plus"
            text: qsTr("Add a state here")
            onTriggered: internal.addStateAt(machineMenu.at)
        }
        MenuItem {
            objectName: "bpMenuTidy"
            iconName: "layout-grid"
            text: qsTr("Tidy up")
            onTriggered: canvas.arrangeRequested()
        }
    }

    Menu {
        id: commentMenu

        property string target: ""
        readonly property string tint: internal.commentData[target]?.color ?? "neutral"

        objectName: "bpCommentMenu"
        onClosed: internal.restoreFocus()

        MenuItem {
            enabled: !canvas.readOnly
            iconName: "pencil"
            text: qsTr("Rename")
            onTriggered: {
                const box = internal.commentItems.get(commentMenu.target)
                if (box)
                    box.rename()
            }
        }
        MenuSeparator {}
        MenuItem {
            enabled: !canvas.readOnly
            choice: true
            chosen: commentMenu.tint === "neutral"
            text: qsTr("Gray")
            onTriggered: canvas.commentEdited(commentMenu.target, { color: "neutral" })
        }
        MenuItem {
            enabled: !canvas.readOnly
            choice: true
            chosen: commentMenu.tint === "blue"
            text: qsTr("Blue")
            onTriggered: canvas.commentEdited(commentMenu.target, { color: "blue" })
        }
        MenuItem {
            enabled: !canvas.readOnly
            choice: true
            chosen: commentMenu.tint === "green"
            text: qsTr("Green")
            onTriggered: canvas.commentEdited(commentMenu.target, { color: "green" })
        }
        MenuItem {
            enabled: !canvas.readOnly
            choice: true
            chosen: commentMenu.tint === "amber"
            text: qsTr("Amber")
            onTriggered: canvas.commentEdited(commentMenu.target, { color: "amber" })
        }
        MenuItem {
            enabled: !canvas.readOnly
            choice: true
            chosen: commentMenu.tint === "red"
            text: qsTr("Red")
            onTriggered: canvas.commentEdited(commentMenu.target, { color: "red" })
        }
        MenuItem {
            enabled: !canvas.readOnly
            choice: true
            chosen: commentMenu.tint === "purple"
            text: qsTr("Purple")
            onTriggered: canvas.commentEdited(commentMenu.target, { color: "purple" })
        }
        MenuSeparator {}
        MenuItem {
            enabled: !canvas.readOnly
            iconName: "trash-2"
            text: qsTr("Delete")
            danger: true
            onTriggered: canvas.removeRequested([commentMenu.target])
        }
    }

    Menu {
        id: variableMenu

        objectName: "bpVarMenu"
        property var payload: null
        property real dropX: 0
        property real dropY: 0
        property string nodeKey: ""
        property string pinName: ""

        MenuItem {
            objectName: "bpVarGet"
            iconName: "arrow-left"
            text: qsTr("Get")
            onTriggered: {
                const chosen = Object.assign({}, variableMenu.payload, { mode: "get" })
                canvas.dropped(chosen, variableMenu.dropX, variableMenu.dropY, variableMenu.nodeKey, variableMenu.pinName)
            }
        }

        MenuItem {
            objectName: "bpVarSet"
            iconName: "pencil"
            text: qsTr("Set")
            onTriggered: {
                const chosen = Object.assign({}, variableMenu.payload, { mode: "set" })
                canvas.dropped(chosen, variableMenu.dropX, variableMenu.dropY, variableMenu.nodeKey, variableMenu.pinName)
            }
        }
    }

    Menu {
        id: pinMenu

        objectName: "bpPinMenu"
        property string node: ""
        property string pin: ""
        property bool output: false
        property bool exec: false
        property bool watched: false

        MenuItem {
            objectName: "bpPinPromote"
            visible: !pinMenu.output && !pinMenu.exec
            height: !pinMenu.output && !pinMenu.exec ? implicitHeight : 0
            iconName: "sliders-horizontal"
            text: qsTr("Promote to variable")
            onTriggered: canvas.promoteRequested(pinMenu.node, pinMenu.pin)
        }
        MenuItem {
            objectName: "bpPinWatch"
            iconName: "eye"
            text: pinMenu.watched ? qsTr("Stop watching this value") : qsTr("Watch this value")
            onTriggered: canvas.watchToggled(pinMenu.node, pinMenu.pin)
        }
    }

    Toast {
        id: canvasToast

        objectName: "bpToast"
    }
}
