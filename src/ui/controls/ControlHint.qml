pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import QtQuick.Shapes
import GameScrcpy.Theme
import GameScrcpy.Icons

import "HintPaths.js" as HintPaths

Item {
    id: hint

    property string type
    property var keys: []
    property real rx: 0
    property real ry: 0
    property int cells: 0
    property real firstDeg: 0
    property var path: []
    property bool trackShown: true
    property var places: []
    property bool missing: false
    property bool keyless: false
    property string name
    property bool selected: false
    property bool conflict: false
    property color conflictTone: Theme.colors.danger
    property bool logic: false
    property bool shaded: true

    readonly property Drawing drawing: body.item as Drawing
    readonly property rect bounds: hint.drawing !== null ? hint.drawing.bounds : Qt.rect(0, 0, 0, 0)
    readonly property color outline: hint.selected ? Theme.colors.accent : Theme.colors.keyHintEdge
    readonly property real outlineWidth: hint.selected ? Math.max(Theme.hint.edge, Theme.size.focusRing) : Theme.hint.edge
    readonly property color rim: hint.selected ? Theme.colors.accent : Theme.colors.keyHintRim
    readonly property real rimWidth: hint.selected ? Math.max(Theme.hint.baseWidth, Theme.size.focusRing)
                                                   : Theme.hint.baseWidth
    readonly property string primary: ({ rightWalk: "walkTo", padStick: "stick", camera: "lockKey", freeLook: "hold",
                                         pinch: "zoomIn" })[hint.type] ?? "press"
    readonly property var lead: hint.keyOf(hint.primary) ?? (hint.keys.length > 0 ? hint.keys[0] : null)
    readonly property string leadText: hint.keyless && hint.name !== "" ? hint.name : hint.textOf(hint.lead)
    readonly property string leadGlyph: hint.keyless || hint.lead === null ? "" : hint.lead.glyph ?? ""
    readonly property var extras: hint.keys.filter(key => ["up", "down", "left", "right", hint.primary]
                                                   .indexOf(key.slot) < 0)
    readonly property var forms: ({
        tap: tapForm,
        hold: holdForm,
        longPress: longPressForm,
        turbo: turboForm,
        swipe: swipeForm,
        pinch: pinchForm,
        multiPress: multiPressForm,
        wasd: wasdForm,
        rightWalk: rightWalkForm,
        padStick: padStickForm,
        dial: dialForm,
        actionWheel: actionWheelForm,
        camera: cameraForm,
        padCamera: cameraForm,
        freeLook: freeLookForm,
        tempCursor: tempCursorForm,
        skill: skillForm,
        component: moduleForm,
        behavior: moduleForm
    })

    function keyOf(slot: string): var {
        return hint.keys.find(key => key.slot === slot) ?? null
    }

    function textOf(key: var): string {
        if (key === null || key === undefined)
            return ""
        return key.glyph ? key.prefix ?? "" : key.text ?? ""
    }

    function spots(points: var): var {
        return points.map(point => [point.x, point.y])
    }

    opacity: hint.keyless ? Theme.fadedOpacity : 1
    Accessible.role: Accessible.StaticText
    Accessible.name: hint.name !== "" ? hint.name : hint.leadText

    component Drawing: Item {
        id: drawing

        property rect bounds
        property rect paint: drawing.bounds
    }

    component Pen: Shape {
        id: pen

        property string d
        property color ink: "transparent"
        property real thickness: Theme.hint.edge
        property color tone: "transparent"
        property var dash: []
        property int cap: ShapePath.RoundCap

        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            fillColor: pen.tone
            strokeColor: pen.ink
            strokeWidth: pen.thickness
            strokeStyle: pen.dash.length > 0 ? ShapePath.DashLine : ShapePath.SolidLine
            dashPattern: pen.dash.length > 0 ? pen.dash.map(length => length / pen.thickness) : [1, 0]
            capStyle: pen.cap
            joinStyle: ShapePath.RoundJoin

            PathSvg {
                path: pen.d
            }
        }
    }

    component LeadDisc: HintDisc {
        key: hint.lead
        text: hint.leadText
        glyph: hint.leadGlyph
        selected: hint.selected
    }

    component HitZone: Item {
        property string slot
        property string label

        objectName: "hintKey"
    }

    component KeyRow: Item {
        id: row

        property var keys: []
        property real rowTop: 0
        readonly property rect frame: row.keys.length > 0 ? Qt.rect(row.x, row.y, row.width, row.height)
                                                          : Qt.rect(0, 0, 0, 0)

        visible: row.keys.length > 0
        x: -row.width / 2
        y: row.rowTop
        width: line.width
        height: line.height

        Row {
            id: line

            spacing: Theme.space.xs

            Repeater {
                model: row.keys

                delegate: Item {
                    id: holder

                    required property var modelData

                    width: cap.width
                    height: cap.height

                    HintDisc {
                        id: cap

                        key: holder.modelData
                        radius: Theme.hint.capRadius
                        face: Theme.type.hintCompact
                        cx: cap.width / 2
                        cy: cap.height / 2
                    }
                }
            }
        }
    }

    component Places: Item {
        id: places

        property var points: []
        property bool pinned: false

        Pen {
            d: places.points.map(point => "M0 0 L" + HintPaths.pair([point.x, point.y])).join(" ")
            ink: Theme.colors.keyHintLink
            thickness: Theme.hint.linkWidth
            dash: Theme.hint.linkDash
        }

        Repeater {
            model: places.points

            delegate: Item {
                id: place

                required property var modelData

                objectName: "placeDot"
                x: place.modelData.x
                y: place.modelData.y

                Rectangle {
                    visible: !places.pinned
                    x: -width / 2
                    y: -height / 2
                    width: 2 * Theme.hint.placeRadius
                    height: width
                    radius: width / 2
                    color: Theme.colors.keyHintFace
                    border.width: Theme.hint.placeWidth
                    border.color: Theme.colors.keyHintBold
                }

                HintLabel {
                    visible: !places.pinned
                    anchors.centerIn: parent
                    text: place.modelData.label ?? ""
                    face: Theme.type.hintIndex
                }

                Rectangle {
                    visible: places.pinned
                    x: -width / 2
                    y: -height / 2
                    width: 2 * Theme.hint.pinRadius
                    height: width
                    radius: width / 2
                    color: Theme.colors.keyHintShade
                }

                Rectangle {
                    visible: places.pinned
                    x: -width / 2
                    y: -height / 2
                    width: 2 * Theme.hint.pinDot
                    height: width
                    radius: width / 2
                    color: Theme.colors.keyHintInk
                }
            }
        }
    }

    Shape {
        objectName: "cameraZone"
        visible: (hint.type === "camera" || hint.type === "padCamera") && hint.rx > 0 && hint.ry > 0
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            fillColor: Theme.colors.keyHintZone
            strokeColor: Theme.colors.keyHintRim
            strokeWidth: Theme.hint.zoneWidth
            strokeStyle: ShapePath.DashLine
            dashPattern: Theme.hint.zoneDash.map(length => length / Theme.hint.zoneWidth)
            capStyle: ShapePath.FlatCap

            PathRectangle {
                x: -hint.rx
                y: -hint.ry
                width: 2 * hint.rx
                height: 2 * hint.ry
                radius: Theme.hint.zoneRadius
            }
        }
    }

    Shadows {
        objectName: "selectedGlow"
        visible: hint.selected
        x: hint.bounds.x
        y: hint.bounds.y
        width: hint.bounds.width
        height: hint.bounds.height
        radius: Math.min(width, height) / 2
        specs: Theme.glass.keyCapSelectedGlow
    }

    Item {
        id: canvas

        readonly property var shade: Theme.glass.hintShadow
        readonly property real margin: Math.ceil(canvas.shade.blur + Math.abs(canvas.shade.y) + Theme.hint.holdEdge)
        readonly property rect paint: hint.drawing !== null ? hint.drawing.paint : Qt.rect(0, 0, 0, 0)

        x: Math.floor(canvas.paint.x) - canvas.margin
        y: Math.floor(canvas.paint.y) - canvas.margin
        width: Math.ceil(canvas.paint.x + canvas.paint.width) + canvas.margin - canvas.x
        height: Math.ceil(canvas.paint.y + canvas.paint.height) + canvas.margin - canvas.y
        layer.enabled: hint.shaded
        layer.smooth: false
        layer.effect: MultiEffect {
            autoPaddingEnabled: false
            shadowEnabled: true
            shadowColor: canvas.shade.color
            shadowHorizontalOffset: canvas.shade.x
            shadowVerticalOffset: canvas.shade.y
            shadowBlur: 1
            blurMax: canvas.shade.blur
        }

        Loader {
            id: body

            x: -canvas.x
            y: -canvas.y
            sourceComponent: hint.forms[hint.type] ?? tapForm
        }
    }

    Rectangle {
        readonly property real reach: Math.min(hint.bounds.width, hint.bounds.height) / 2
        readonly property real corner: reach - reach * Math.SQRT1_2

        objectName: "conflict"
        visible: hint.conflict
        x: hint.bounds.x + corner - width / 2
        y: hint.bounds.y + corner - height / 2
        width: Theme.size.conflictDot
        height: width
        radius: width / 2
        color: hint.conflictTone

        Rectangle {
            z: -1
            anchors.centerIn: parent
            width: parent.width + 2 * Theme.size.focusRing
            height: width
            radius: width / 2
            color: Theme.glass.conflictRing
        }
    }

    Rectangle {
        readonly property real reach: Math.min(hint.bounds.width, hint.bounds.height) / 2
        readonly property real corner: reach - reach * Math.SQRT1_2

        objectName: "logicBadge"
        visible: hint.logic
        x: hint.bounds.x + hint.bounds.width - corner - width / 2
        y: hint.bounds.y + corner - height / 2
        width: Theme.size.badge
        height: width
        radius: width / 2
        color: Theme.colors.accent

        Icon {
            anchors.centerIn: parent
            name: "workflow"
            size: Theme.size.iconTiny
            color: Theme.colors.textOnAccent
        }
    }

    Component {
        id: tapForm

        Drawing {
            id: tap

            bounds: HintPaths.around(tapDisc, 0)
            paint: HintPaths.grown(tap.bounds, Theme.hint.rippleFar)

            Pen {
                d: HintPaths.capsule(tapDisc.width / 2 + Theme.hint.rippleFar, tapDisc.height / 2 + Theme.hint.rippleFar)
                ink: Theme.colors.keyHintStroke
                thickness: Theme.hint.rippleFarWidth
            }

            Pen {
                d: HintPaths.capsule(tapDisc.width / 2 + Theme.hint.rippleNear,
                                     tapDisc.height / 2 + Theme.hint.rippleNear)
                ink: Theme.colors.keyHintEcho
                thickness: Theme.hint.rippleNearWidth
            }

            LeadDisc {
                id: tapDisc
            }
        }
    }

    Component {
        id: holdForm

        Drawing {
            bounds: HintPaths.around(holdDisc, 0)

            LeadDisc {
                id: holdDisc

                edge: Theme.colors.keyHintBold
                edgeWidth: Theme.hint.holdEdge
            }
        }
    }

    Component {
        id: longPressForm

        Drawing {
            id: longPress

            readonly property real halfWidth: longPressDisc.width / 2 + Theme.hint.track
            readonly property real halfHeight: longPressDisc.height / 2 + Theme.hint.track

            bounds: HintPaths.around(longPressDisc, 0)
            paint: HintPaths.grown(longPress.bounds, Theme.hint.track)

            Pen {
                d: HintPaths.capsule(longPress.halfWidth, longPress.halfHeight)
                ink: Theme.colors.keyHintStroke
                thickness: Theme.hint.trackWidth
            }

            Pen {
                objectName: "holdTrack"
                d: HintPaths.capsuleRun(longPress.halfWidth, longPress.halfHeight, Theme.hint.trackSweep)
                ink: Theme.colors.accent
                thickness: Theme.hint.trackWidth
            }

            LeadDisc {
                id: longPressDisc
            }
        }
    }

    Component {
        id: turboForm

        Drawing {
            id: turbo

            bounds: HintPaths.around(turboDisc, 0)
            paint: HintPaths.union([turbo.bounds, Qt.rect(turbo.bounds.x + 2 * Theme.hint.ghostStep, turbo.bounds.y,
                                                         turbo.bounds.width, turbo.bounds.height)])

            Pen {
                x: 2 * Theme.hint.ghostStep
                d: HintPaths.capsule(turboDisc.width / 2, turboDisc.height / 2)
                ink: Theme.colors.keyHintStroke
                thickness: Theme.hint.ghostWidth
            }

            Pen {
                x: Theme.hint.ghostStep
                d: HintPaths.capsule(turboDisc.width / 2, turboDisc.height / 2)
                tone: Theme.colors.keyHintGhost
                ink: Theme.colors.keyHintRim
                thickness: Theme.hint.ghostWidth
            }

            LeadDisc {
                id: turboDisc
            }
        }
    }

    Component {
        id: swipeForm

        Drawing {
            id: swipe

            readonly property var points: hint.path.length >= 2
                                          ? hint.spots(hint.path)
                                          : [[0, 0], [Theme.hint.swipeDisc + Theme.size.keyHintReach, 0]]
            readonly property var end: swipe.points[swipe.points.length - 1]
            readonly property var before: swipe.points[swipe.points.length - 2]
            readonly property real heading: Math.atan2(swipe.end[1] - swipe.before[1], swipe.end[0] - swipe.before[0])
                                            * 180 / Math.PI

            bounds: HintPaths.around(swipeDisc, 0)
            paint: hint.trackShown
                   ? HintPaths.union([swipe.bounds,
                                      HintPaths.grown(HintPaths.extent(swipe.points), Theme.hint.swipeArrow)])
                   : swipe.bounds

            Pen {
                objectName: "swipeTrack"
                visible: hint.trackShown
                d: HintPaths.polyline(swipe.points, false)
                ink: Theme.colors.keyHintBold
                thickness: Theme.hint.swipeWidth
                dash: Theme.hint.swipeDash
            }

            Pen {
                visible: hint.trackShown
                d: HintPaths.chevron(swipe.end, swipe.heading, Theme.hint.swipeArrow, Theme.hint.chevronOpen)
                ink: Theme.colors.keyHintInk
                thickness: Theme.hint.swipeArrowWidth
            }

            LeadDisc {
                id: swipeDisc

                radius: Theme.hint.swipeDisc
            }
        }
    }

    Component {
        id: pinchForm

        Drawing {
            id: pinch

            readonly property var zoomIn: hint.keyOf("zoomIn")
            readonly property var zoomOut: hint.keyOf("zoomOut")
            readonly property bool rolling: pinch.zoomIn !== null && pinch.zoomOut !== null
                                            && pinch.zoomIn.glyph === "wheelUp" && pinch.zoomOut.glyph === "wheelDown"
                                            && !pinch.zoomIn.prefix && !pinch.zoomOut.prefix
            readonly property real spread: Math.atan2(-Theme.hint.fingerY, Theme.hint.fingerX) * 180 / Math.PI
            readonly property var fingers: [[Theme.hint.fingerX, -Theme.hint.fingerY],
                                            [-Theme.hint.fingerX, Theme.hint.fingerY]]

            bounds: HintPaths.around(pinchCore, 0)
            paint: HintPaths.union([pinch.bounds,
                                    HintPaths.grown(HintPaths.extent(pinch.fingers), Theme.hint.fingerRadius)])

            Pen {
                d: [pinch.spread, pinch.spread + 180].map(heading => {
                    const from = HintPaths.at(0, 0, Theme.hint.pinchFrom, Theme.hint.pinchFrom, heading)
                    const to = HintPaths.at(0, 0, Theme.hint.pinchTo, Theme.hint.pinchTo, heading)
                    return "M" + HintPaths.pair(from) + " L" + HintPaths.pair(to) + " "
                           + HintPaths.chevron(to, heading, Theme.hint.pinchArrow, Theme.hint.chevronOpen)
                }).join(" ")
                ink: Theme.colors.keyHintInk
                thickness: Theme.hint.pinchWidth
            }

            Pen {
                d: pinch.fingers.map(finger => HintPaths.circle(finger[0], finger[1], Theme.hint.fingerRadius)).join(" ")
                tone: Theme.colors.keyHintFace
                ink: Theme.colors.keyHintInk
                thickness: Theme.hint.fingerWidth
            }

            Pen {
                d: pinch.fingers.map(finger => HintPaths.circle(finger[0], finger[1], Theme.hint.fingerDot)).join(" ")
                tone: Theme.colors.keyHintInk
            }

            HintDisc {
                id: pinchCore

                keyed: false
                radius: Theme.hint.pinchCore
                selected: hint.selected
                text: ""
                glyph: pinch.rolling ? "wheel" : ""
                width: Math.max(2 * pinchCore.radius,
                                (pinch.rolling ? pinchCore.contentWidth
                                               : Math.max(upper.contentWidth, lower.contentWidth)) + 2 * pinchCore.pad)
            }

            HintDisc {
                id: upper

                visible: !pinch.rolling
                keyed: false
                shaped: false
                key: pinch.zoomIn
                radius: Theme.hint.pinchCore / 2
                pad: 0
                face: Theme.type.hintCompact
                mouseScale: Theme.hint.halfMouse
                cy: -upper.radius
            }

            HintDisc {
                id: lower

                visible: !pinch.rolling
                keyed: false
                shaped: false
                key: pinch.zoomOut
                radius: Theme.hint.pinchCore / 2
                pad: 0
                face: Theme.type.hintCompact
                mouseScale: Theme.hint.halfMouse
                cy: lower.radius
            }

            HitZone {
                slot: "zoomIn"
                label: pinch.zoomIn?.text ?? ""
                x: pinchCore.x
                y: pinchCore.y
                width: pinchCore.width
                height: pinchCore.height / 2
            }

            HitZone {
                slot: "zoomOut"
                label: pinch.zoomOut?.text ?? ""
                x: pinchCore.x
                y: pinchCore.y + pinchCore.height / 2
                width: pinchCore.width
                height: pinchCore.height / 2
            }
        }
    }

    Component {
        id: multiPressForm

        Drawing {
            id: multiPress

            bounds: HintPaths.around(multiPressDisc, 0)
            paint: HintPaths.union([multiPress.bounds,
                                    HintPaths.grown(HintPaths.extent(hint.spots(hint.places)), Theme.hint.placeRadius)])

            Places {
                points: hint.places
            }

            LeadDisc {
                id: multiPressDisc
            }
        }
    }

    Component {
        id: wasdForm

        Drawing {
            id: wasd

            readonly property var headings: [{ slot: "up", heading: -90 }, { slot: "left", heading: 180 },
                                             { slot: "down", heading: 90 }, { slot: "right", heading: 0 }]

            bounds: HintPaths.union([HintPaths.oval(hint.rx, hint.ry), wasdRow.frame])

            Pen {
                d: HintPaths.ellipse(0, 0, hint.rx, hint.ry)
                tone: Theme.colors.keyHintBase
                ink: hint.rim
                thickness: hint.rimWidth
            }

            Pen {
                d: wasd.headings.map(entry => HintPaths.chevron(
                                         HintPaths.at(0, 0, hint.rx - Theme.hint.stickArrowInset,
                                                      hint.ry - Theme.hint.stickArrowInset, entry.heading),
                                         entry.heading, Theme.hint.stickArrow, Theme.hint.chevronOpen)).join(" ")
                ink: Theme.colors.accent
                thickness: Theme.hint.stickArrowWidth
            }

            Pen {
                d: HintPaths.ellipse(0, 0, Theme.hint.knob * hint.rx, Theme.hint.knob * hint.ry)
                tone: Theme.colors.keyHintFace
                ink: Theme.colors.keyHintEdge
                thickness: Theme.hint.edge
            }

            Pen {
                d: HintPaths.ellipse(Theme.hint.gleamX * hint.rx, Theme.hint.gleamY * hint.ry, Theme.hint.gleam * hint.rx,
                                     Theme.hint.gleam * hint.ry)
                tone: Theme.colors.keyHintGleam
            }

            Repeater {
                model: wasd.headings

                delegate: HintDisc {
                    id: letter

                    required property var modelData
                    readonly property var spot: HintPaths.at(0, 0, Theme.hint.letterReach * hint.rx,
                                                             Theme.hint.letterReach * hint.ry, letter.modelData.heading)

                    key: hint.keyOf(letter.modelData.slot)
                    visible: letter.key !== null
                    shaped: false
                    radius: Theme.hint.letterRadius
                    pad: 0
                    face: Theme.type.hintCompact
                    cx: letter.spot[0]
                    cy: letter.spot[1]
                }
            }

            KeyRow {
                id: wasdRow

                keys: hint.extras
                rowTop: hint.ry + Theme.space.xs
            }
        }
    }

    Component {
        id: rightWalkForm

        Drawing {
            id: rightWalk

            readonly property bool clicking: hint.leadGlyph !== "" && hint.leadText === ""

            bounds: HintPaths.union([HintPaths.oval(hint.rx, hint.ry), stopRow.frame])

            Pen {
                d: HintPaths.ellipse(0, 0, hint.rx, hint.ry)
                tone: Theme.colors.keyHintBase
                ink: hint.rim
                thickness: hint.rimWidth
            }

            LeadDisc {
                shaped: !rightWalk.clicking
                radius: Theme.hint.capRadius
                inset: Theme.hint.capInset
                face: Theme.type.kbd
                mouseScale: rightWalk.clicking ? Theme.hint.walkMouse : Theme.hint.discMouse
            }

            KeyRow {
                id: stopRow

                keys: hint.extras
                rowTop: hint.ry + Theme.space.xs
            }
        }
    }

    Component {
        id: padStickForm

        Drawing {
            bounds: HintPaths.oval(hint.rx, hint.ry)

            Pen {
                d: HintPaths.ellipse(0, 0, hint.rx, hint.ry)
                tone: Theme.colors.keyHintBase
                ink: hint.rim
                thickness: hint.rimWidth
            }

            LeadDisc {
                radius: Theme.hint.capRadius
                inset: Theme.hint.capInset
                face: Theme.type.kbd
            }
        }
    }

    Component {
        id: dialForm

        Drawing {
            id: dial

            readonly property int count: Math.max(0, hint.cells)

            bounds: HintPaths.oval(hint.rx, hint.ry)

            Pen {
                objectName: "dialCells"
                visible: dial.count > 0
                d: Array.from({ length: dial.count }, (_, index) => {
                    const center = -90 + hint.firstDeg + index * 360 / dial.count
                    const half = 180 / dial.count - Theme.hint.cellGap
                    return HintPaths.sector(Theme.hint.dialInner * hint.rx, Theme.hint.dialInner * hint.ry, hint.rx,
                                            hint.ry, center - half, center + half)
                }).join(" ")
                tone: Theme.colors.keyHintCell
                ink: hint.selected ? Theme.colors.accent : Theme.colors.keyHintFaint
                thickness: Theme.hint.cellWidth
            }

            Pen {
                visible: dial.count === 0
                d: HintPaths.ellipse(0, 0, hint.rx, hint.ry)
                tone: Theme.colors.keyHintBase
                ink: hint.rim
                thickness: hint.rimWidth
            }

            LeadDisc {
                radius: Theme.hint.dialCore
                face: Theme.type.hintCompact
            }
        }
    }

    Component {
        id: actionWheelForm

        Drawing {
            id: actionWheel

            readonly property int count: Math.max(0, hint.cells)
            readonly property real outer: Theme.hint.wheelInner + Theme.hint.wheelBand
            readonly property var centers: Array.from({ length: actionWheel.count },
                                                      (_, index) => -90 + index * 360 / actionWheel.count)

            bounds: actionWheel.count > 0 ? HintPaths.oval(actionWheel.outer, actionWheel.outer)
                                          : HintPaths.around(actionWheelDisc, 0)
            paint: HintPaths.union([actionWheel.bounds,
                                    HintPaths.grown(HintPaths.extent(hint.spots(hint.places)), Theme.hint.placeRadius)])

            Places {
                points: hint.places
            }

            Pen {
                objectName: "wheelCells"
                visible: actionWheel.count > 0
                d: actionWheel.centers.map(center => {
                    const half = 180 / actionWheel.count - Theme.hint.cellGap
                    return HintPaths.sector(Theme.hint.wheelInner, Theme.hint.wheelInner, actionWheel.outer,
                                            actionWheel.outer, center - half, center + half)
                }).join(" ")
                tone: Theme.colors.keyHintCell
                ink: hint.selected ? Theme.colors.accent : Theme.colors.keyHintFaint
                thickness: Theme.hint.cellWidth
            }

            Pen {
                id: wheelDots

                readonly property real middle: Theme.hint.wheelInner + Theme.hint.wheelBand / 2

                d: actionWheel.centers.map(center => {
                    const dot = HintPaths.at(0, 0, wheelDots.middle, wheelDots.middle, center)
                    return HintPaths.circle(dot[0], dot[1], Theme.hint.wheelDot)
                }).join(" ")
                tone: Theme.colors.keyHintLink
            }

            LeadDisc {
                id: actionWheelDisc
            }
        }
    }

    Component {
        id: cameraForm

        Drawing {
            id: camera

            readonly property real spin: Math.max(Theme.hint.spin, cameraCore.width / 2 + Theme.hint.spinGap)

            bounds: HintPaths.grown(HintPaths.oval(camera.spin, camera.spin), Theme.hint.spinWidth / 2)
            paint: HintPaths.grown(camera.bounds, Theme.hint.spinArrow)

            Pen {
                d: Theme.hint.spinStarts.map(start => {
                    const end = start + Theme.hint.spinSweep
                    return HintPaths.arc(0, 0, camera.spin, start, end) + " "
                           + HintPaths.chevron(HintPaths.at(0, 0, camera.spin, camera.spin, end), end + 90,
                                               Theme.hint.spinArrow, Theme.hint.chevronOpen)
                }).join(" ")
                ink: Theme.colors.keyHintInk
                thickness: Theme.hint.spinWidth
            }

            LeadDisc {
                id: cameraCore

                radius: Theme.hint.viewCore
                inset: hint.type === "padCamera" ? Theme.hint.capInset : 0
                face: hint.type === "padCamera" ? Theme.type.kbd : Theme.type.monoKey
            }
        }
    }

    Component {
        id: freeLookForm

        Drawing {
            id: freeLook

            readonly property real half: Math.max(Theme.hint.eyeHalfWidth,
                                                  lookPupil.width / 2 + Theme.hint.eyeHalfWidth - Theme.hint.pupil)

            bounds: HintPaths.grown(Qt.rect(-freeLook.half, -Theme.hint.eyeLift / 2, 2 * freeLook.half,
                                            Theme.hint.eyeLift), Theme.hint.eyeWidth / 2)

            Pen {
                d: HintPaths.eye(freeLook.half, Theme.hint.eyeLift)
                tone: Theme.colors.keyHintFace
                ink: hint.selected ? Theme.colors.accent : Theme.colors.keyHintBold
                thickness: Theme.hint.eyeWidth
            }

            LeadDisc {
                id: lookPupil

                radius: Theme.hint.pupil
                fill: Theme.colors.keyHintPupil
                edge: Theme.colors.accent
                edgeWidth: Theme.hint.pupilWidth
                face: Theme.type.hintNarrow
            }
        }
    }

    Component {
        id: tempCursorForm

        Drawing {
            id: tempCursor

            readonly property var arrow: Theme.hint.cursorPath.map(
                point => [Theme.hint.cursorX + point[0] * Theme.hint.cursorScale,
                          Theme.hint.cursorY + point[1] * Theme.hint.cursorScale])

            bounds: HintPaths.union([HintPaths.extent(tempCursor.arrow), HintPaths.around(cursorTag, 0)])
            paint: HintPaths.grown(tempCursor.bounds, Theme.hint.cursorWidth)

            Pen {
                d: HintPaths.polyline(tempCursor.arrow, true)
                tone: Theme.colors.keyHintFace
                ink: hint.selected ? Theme.colors.accent : Theme.colors.keyHintBold
                thickness: Theme.hint.cursorWidth
            }

            LeadDisc {
                id: cursorTag

                radius: Theme.hint.tagHeight / 2
                corner: Theme.hint.tagCorner
                pad: Theme.hint.tagPad
                face: Theme.type.kbd
                cx: Theme.hint.tagX + cursorTag.width / 2
                cy: Theme.hint.tagY + Theme.hint.tagHeight / 2
            }
        }
    }

    Component {
        id: skillForm

        Drawing {
            id: skill

            readonly property real reachX: hint.rx > 0 ? hint.rx : Theme.hint.reach
            readonly property real reachY: hint.ry > 0 ? hint.ry : Theme.hint.reach
            readonly property real stretch: Math.min(skill.reachX, skill.reachY) / Theme.hint.reach

            function along(distance: real): var {
                const length = distance * skill.stretch
                return HintPaths.at(0, 0, length, length, Theme.hint.aimAngle)
            }

            bounds: HintPaths.oval(skill.reachX, skill.reachY)

            Pen {
                d: HintPaths.ellipse(0, 0, skill.reachX, skill.reachY)
                tone: Theme.colors.keyHintAim
                ink: hint.selected ? Theme.colors.accent : Theme.colors.keyHintRim
                thickness: Theme.hint.reachWidth
                dash: Theme.hint.reachDash
                cap: ShapePath.FlatCap
            }

            Pen {
                d: "M" + HintPaths.pair(skill.along(Theme.hint.aimFrom)) + " L"
                   + HintPaths.pair(skill.along(Theme.hint.aimTo)) + " "
                   + HintPaths.chevron(skill.along(Theme.hint.aimTip), Theme.hint.aimAngle, Theme.hint.aimArrow,
                                       Theme.hint.chevronOpen)
                ink: Theme.colors.accent
                thickness: Theme.hint.aimWidth
            }

            LeadDisc {}
        }
    }

    Component {
        id: moduleForm

        Drawing {
            id: hex

            readonly property real half: Math.max(Theme.hint.hexRadius, moduleLabel.contentWidth / 2 + Theme.hint.hexPad)
            readonly property real rise: Theme.hint.hexRadius * Math.sqrt(3) / 2

            bounds: Qt.rect(-hex.half, -hex.rise, 2 * hex.half, 2 * hex.rise)
            paint: HintPaths.union([hex.bounds,
                                    HintPaths.grown(HintPaths.extent(hint.spots(hint.places)), Theme.hint.pinRadius)])

            Places {
                points: hint.places
                pinned: true
            }

            Pen {
                d: HintPaths.hexagon(hex.half, Theme.hint.hexRadius)
                tone: Theme.colors.keyHintFace
                ink: hint.outline
                thickness: hint.outlineWidth
            }

            LeadDisc {
                id: moduleLabel

                shaped: false
                icon: hint.missing ? "alert" : ""
            }
        }
    }
}
