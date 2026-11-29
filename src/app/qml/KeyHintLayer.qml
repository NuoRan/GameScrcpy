pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: hintLayer

    property var hints: []
    property var live: []
    property var aiming: []
    property var chosen: []
    property rect picture
    property bool shown: false
    property bool marks: true
    property bool names: false
    readonly property var conflictPalette: [Theme.colors.danger, Theme.accentChoices.azure, Theme.accentChoices.lime,
                                            Theme.accentChoices.amber, Theme.accentChoices.teal,
                                            Theme.accentChoices.rose, Theme.accentChoices.ember]
    readonly property var selectedGroups: (hintLayer.hints ?? []).filter(hint => hintLayer.chosen.indexOf(hint.id) >= 0
                                                                         && hint.conflict === true)
                                                                 .map(hint => hint.conflictGroup ?? -1)
    property real restingOpacity: 0.6
    property bool revealed: false
    property bool intro: true
    property int introDuration: Theme.motion.hintIntro
    property string introKey
    property real dimmedOpacity: 0.45
    property var flashStarts: ({})
    property real flashClock: 0
    property var flashSerials: ({})

    readonly property bool introducing: internal.introducing

    function selectedOf(hint: var): bool {
        return hintLayer.chosen.indexOf(hint.id) >= 0
    }

    function startFlash(control: int, serial: int) {
        if (serial <= 0 || hintLayer.flashSerials[control] === serial)
            return
        hintLayer.flashSerials[control] = serial
        const now = Date.now()
        const starts = Object.assign({}, hintLayer.flashStarts)
        starts[control] = now
        hintLayer.flashClock = now
        hintLayer.flashStarts = starts
        flashFrames.start()
    }

    function liveAt(item: var): bool {
        const flag = hintLayer.live[item.control]
        return flag === undefined ? item.live : flag
    }

    function conflictColor(group: int): color {
        const palette = hintLayer.conflictPalette
        return palette[Math.max(0, group) % palette.length]
    }

    function isStick(type: string): bool {
        return type === "wasd" || type === "rightWalk" || type === "padStick"
    }

    function frameOf(index: int): rect {
        const spot = spots.itemAt(index) as Spot
        if (spot === null)
            return Qt.rect(0, 0, 0, 0)
        return Qt.rect(spot.x + spot.frame.x, spot.y + spot.frame.y, spot.frame.width, spot.frame.height)
    }

    function keyIn(item: var, px: real, py: real): var {
        for (const child of item.children) {
            if (!child.visible)
                continue
            if (child.objectName === "hintKey") {
                const local = child.mapFromItem(hintLayer, px, py)
                if (local.x >= 0 && local.y >= 0 && local.x <= child.width && local.y <= child.height)
                    return child
            }
            const nested = keyIn(child, px, py)
            if (nested !== null)
                return nested
        }
        return null
    }

    function keyAt(px: real, py: real): var {
        for (let i = spots.count - 1; i >= 0; --i) {
            const spot = spots.itemAt(i)
            if (spot === null || !spot.visible)
                continue
            const key = keyIn(spot, px, py)
            if (key !== null)
                return { index: i, slot: key.slot, text: key.label }
        }
        return null
    }

    component Spot: Item {
        id: spot

        required property var modelData

        readonly property string type: modelData.type
        readonly property int flash: modelData.flash ?? 0
        readonly property bool stick: hintLayer.isStick(type)
        readonly property bool chosen: hintLayer.marks && hintLayer.selectedOf(modelData)
        readonly property bool clashing: hintLayer.marks && modelData.conflict === true
        readonly property bool module: type === "component" || type === "behavior"
        readonly property var places: {
            const points = spot.modelData.points ?? []
            const placed = (point, label) => ({ x: point.x - spot.modelData.x, y: point.y - spot.modelData.y, label })
            if (spot.module)
                return points.map(point => placed(point, ""))
            if (spot.type === "multiPress")
                return points.map((point, index) => placed(point, String(index + 1)))
            if (spot.type === "actionWheel" && hintLayer.marks)
                return points.map(point => {
                    const name = point.name ?? ""
                    return placed(point, name.startsWith("cells.") ? String(Number(name.slice(6)) + 1) : "")
                })
            return []
        }
        readonly property var track: type === "swipe"
                                     ? (modelData.path ?? []).map(point => Qt.point(point.x - modelData.x,
                                                                                    point.y - modelData.y))
                                     : []
        readonly property rect frame: control.bounds

        x: hintLayer.picture.x + modelData.x
        y: hintLayer.picture.y + modelData.y
        visible: hintLayer.liveAt(modelData)
        onFlashChanged: hintLayer.startFlash(spot.modelData.control, spot.flash)
        Component.onCompleted: hintLayer.startFlash(spot.modelData.control, spot.flash)

        Item {
            opacity: spot.modelData.ghost === true ? Theme.disabledOpacity
                     : spot.modelData.dim === true ? hintLayer.dimmedOpacity : 1

            Item {
                objectName: "castRange"
                visible: spot.modelData.castRx !== undefined && hintLayer.aiming[spot.modelData.control] === true
                x: (spot.modelData.castX ?? 0) - spot.modelData.x
                y: (spot.modelData.castY ?? 0) - spot.modelData.y

                Rectangle {
                    x: -width / 2
                    y: -height / 2
                    width: 2 * (spot.modelData.castRx ?? 0)
                    height: 2 * (spot.modelData.castRy ?? 0)
                    radius: Math.min(width, height) / 2
                    color: Theme.colors.keyHintRingFill
                    border.width: Theme.size.strokeBold
                    border.color: Theme.colors.keyHintRing
                }

                Rectangle {
                    x: -width / 2
                    y: -height / 2
                    width: Theme.size.keyHintDot
                    height: width
                    radius: width / 2
                    color: Theme.colors.keyHintText
                }
            }

            ControlHint {
                id: control

                type: spot.type
                keys: spot.modelData.keys ?? []
                rx: spot.modelData.rx ?? 0
                ry: spot.modelData.ry ?? 0
                cells: spot.modelData.cells ?? 0
                firstDeg: spot.modelData.firstDeg ?? 0
                path: spot.track
                trackShown: !spot.chosen
                places: spot.places
                missing: spot.modelData.missing === true
                keyless: spot.modelData.unbound === true
                name: spot.modelData.name ?? ""
                selected: spot.chosen
                conflict: spot.clashing
                conflictTone: hintLayer.conflictColor(spot.modelData.conflictGroup ?? 0)
                logic: hintLayer.marks && spot.modelData.logicKey === true
            }

            Shape {
                id: sprintRing

                readonly property real reach: spot.modelData.sprint ?? 0

                objectName: "sprintRing"
                visible: hintLayer.marks && spot.stick && sprintRing.reach > 1
                preferredRendererType: Shape.CurveRenderer

                ShapePath {
                    fillColor: "transparent"
                    strokeColor: Theme.colors.keyHintRing
                    strokeWidth: Theme.size.strokeBold
                    strokeStyle: ShapePath.DashLine
                    dashPattern: Theme.size.camZoneDash

                    PathAngleArc {
                        radiusX: spot.modelData.rx * sprintRing.reach
                        radiusY: spot.modelData.ry * sprintRing.reach
                        startAngle: 0
                        sweepAngle: 360
                    }
                }
            }
        }

        Rectangle {
            readonly property color tone: hintLayer.conflictColor(spot.modelData.conflictGroup ?? 0)
            readonly property bool grouped: hintLayer.selectedGroups.indexOf(spot.modelData.conflictGroup ?? -1) >= 0

            objectName: "conflictOutline"
            visible: spot.clashing && !spot.chosen && grouped
            x: spot.frame.x - Theme.space.xs
            y: spot.frame.y - Theme.space.xs
            width: spot.frame.width + 2 * Theme.space.xs
            height: spot.frame.height + 2 * Theme.space.xs
            radius: Math.min(width, height) / 2
            color: Theme.alpha(tone, 0.18)
            border.width: Theme.size.focusRing
            border.color: tone
        }

        Rectangle {
            readonly property string diffMark: spot.modelData.diff ?? ""

            objectName: "diffOutline"
            visible: hintLayer.marks && diffMark !== ""
            x: spot.frame.x - Theme.space.xs
            y: spot.frame.y - Theme.space.xs
            width: spot.frame.width + 2 * Theme.space.xs
            height: spot.frame.height + 2 * Theme.space.xs
            radius: Math.min(width, height) / 2
            color: "transparent"
            border.width: diffMark === "removed" ? Theme.size.stroke : Theme.size.focusRing
            border.color: diffMark === "added" ? Theme.colors.success
                        : diffMark === "changed" ? Theme.colors.warning : Theme.colors.danger
            opacity: diffMark === "removed" ? Theme.fadedOpacity : 1
        }

        Text {
            objectName: "hintName"
            visible: hintLayer.marks && hintLayer.names && spot.modelData.unbound !== true
                     && (spot.modelData.name ?? "") !== ""
            x: -width / 2
            y: spot.frame.y + spot.frame.height + Theme.space.xxs
            width: Math.min(implicitWidth, Theme.size.fieldWidth)
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            textFormat: Text.PlainText
            text: spot.modelData.name ?? ""
            color: Theme.colors.keyHintText
            style: Text.Outline
            styleColor: Theme.colors.keyHintFill
            font: Theme.type.capMedium.font
        }

        Rectangle {
            readonly property int pad: Theme.space.sm
            readonly property real phase: {
                const start = hintLayer.flashStarts[spot.modelData.control]
                return start === undefined ? 2 : (hintLayer.flashClock - start) / (Theme.motion.pulse / 2)
            }

            objectName: "flashRing"
            x: spot.frame.x - pad
            y: spot.frame.y - pad
            width: spot.frame.width + 2 * pad
            height: spot.frame.height + 2 * pad
            radius: Math.min(width, height) / 2
            color: "transparent"
            border.width: Theme.size.focusRing
            border.color: Theme.colors.accent
            opacity: phase >= 0 && phase < 2 ? 1 - phase % 1 : 0
            visible: opacity > 0
        }
    }

    opacity: shown ? (internal.introducing || revealed ? 1 : restingOpacity) : 0
    visible: opacity > 0

    onIntroKeyChanged: internal.introduce()

    Behavior on opacity {
        NumberAnimation {
            duration: Theme.motion.slow
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Theme.motion.standard
        }
    }

    QtObject {
        id: internal

        property bool introducing: false

        function introduce() {
            introducing = hintLayer.intro && hintLayer.introKey !== ""
            if (introducing)
                introTimer.restart()
            else
                introTimer.stop()
        }
    }

    FrameAnimation {
        id: flashFrames

        onTriggered: {
            const now = Date.now()
            const starts = hintLayer.flashStarts
            hintLayer.flashClock = now
            if (!Object.keys(starts).some(key => now - starts[key] < Theme.motion.pulse)) {
                hintLayer.flashStarts = ({})
                flashFrames.stop()
            }
        }
    }

    Timer {
        id: introTimer

        interval: hintLayer.introDuration
        onTriggered: internal.introducing = false
    }

    Repeater {
        id: spots

        model: hintLayer.hints

        delegate: Spot {}
    }
}
