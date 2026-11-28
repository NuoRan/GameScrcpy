pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import "Ambience.js" as Ambience

Item {
    id: backdrop

    property real seed: BackdropClock.seed
    property real time: BackdropClock.now()
    property real pinnedTime: -1
    property bool solid: Theme.reducedTransparency
    property string style: Theme.style
    property bool dark: Theme.dark
    property bool frostSource: false

    readonly property bool still: Theme.reducedMotion || BackdropClock.fixed || pinnedTime >= 0
    readonly property real stillTime: pinnedTime >= 0 ? pinnedTime : BackdropClock.fixed ? BackdropClock.fixedTime : 0
    readonly property real at: still ? stillTime : time
    readonly property var window: backdrop.Window.window
    readonly property bool covered: BackdropClock.revision >= 0 && BackdropClock.covered(backdrop.window)
    readonly property bool shown: window !== null && window.visible && window.visibility !== Window.Minimized
                                  && window.visibility !== Window.Hidden && !covered
    readonly property bool moving: !solid && !still && shown
    readonly property var scene: {
        const theme = backdrop.dark ? "dark" : "light"
        const palette = Theme.glass.backdropPalettes[backdrop.style === "neutral" ? "neutral-" + theme : "blue"]
        const shade = backdrop.style === "neutral" ? null : Theme.glass.backdropShades[theme]
        return Ambience.scene(theme, backdrop.style, palette, shade, backdrop.seed)
    }
    readonly property var blobs: Ambience.blobsAt(backdrop.scene, backdrop.at)

    function place(index: int): vector4d {
        const blob = backdrop.blobs[index]
        return blob === undefined ? Qt.vector4d(0, 0, 1, 1) : Qt.vector4d(blob.x, blob.y, blob.rx, blob.ry)
    }

    function turn(index: int): vector4d {
        const blob = backdrop.blobs[index]
        return blob === undefined ? Qt.vector4d(1, 0, 0, 0) : Qt.vector4d(blob.cos, blob.sin, blob.a, 0)
    }

    function tint(index: int): vector4d {
        const blob = backdrop.blobs[index]
        return blob === undefined ? Qt.vector4d(0, 0, 0, 0) : Qt.vector4d(blob.c[0], blob.c[1], blob.c[2], 0)
    }

    function colorAt(x: real, y: real): var {
        return Ambience.colorAt(backdrop.scene, backdrop.blobs, x, y, backdrop.height > 0 ? backdrop.width / backdrop.height : 1)
    }

    clip: true

    FrostSource {
        item: backdrop.frostSource ? backdrop : null
    }

    Rectangle {
        objectName: "solidBackdrop"
        anchors.fill: parent
        visible: backdrop.solid
        color: Theme.glass.base
    }

    ShaderEffect {
        id: light

        readonly property var shade: backdrop.scene.shade

        objectName: "drawnBackdrop"
        anchors.fill: parent
        visible: !backdrop.solid
        blending: false
        fragmentShader: "shaders/backdrop.frag.qsb"

        property real aspect: backdrop.height <= 0 ? 1 : backdrop.width / backdrop.height
        property real grain: backdrop.at % Theme.motion.backdropGrainPeriod
        property vector4d base: Qt.vector4d(backdrop.scene.base[0], backdrop.scene.base[1], backdrop.scene.base[2], 1)
        property vector4d shadeTone: shade === null ? Qt.vector4d(0, 0, 0, 0)
                                                    : Qt.vector4d(shade.color[0], shade.color[1], shade.color[2], 1)
        property vector4d shadeAt: shade === null ? Qt.vector4d(0, 0.5, 1, 0)
                                                  : Qt.vector4d(shade.stops[0][0], shade.stops[1][0], shade.stops[2][0], 0)
        property vector4d shadeValue: shade === null ? Qt.vector4d(0, 0, 0, 0)
                                                     : Qt.vector4d(shade.stops[0][1], shade.stops[1][1], shade.stops[2][1], 1)
        property vector4d place0: backdrop.place(0)
        property vector4d turn0: backdrop.turn(0)
        property vector4d tint0: backdrop.tint(0)
        property vector4d place1: backdrop.place(1)
        property vector4d turn1: backdrop.turn(1)
        property vector4d tint1: backdrop.tint(1)
        property vector4d place2: backdrop.place(2)
        property vector4d turn2: backdrop.turn(2)
        property vector4d tint2: backdrop.tint(2)
        property vector4d place3: backdrop.place(3)
        property vector4d turn3: backdrop.turn(3)
        property vector4d tint3: backdrop.tint(3)
        property vector4d place4: backdrop.place(4)
        property vector4d turn4: backdrop.turn(4)
        property vector4d tint4: backdrop.tint(4)
        property vector4d place5: backdrop.place(5)
        property vector4d turn5: backdrop.turn(5)
        property vector4d tint5: backdrop.tint(5)
    }

    FrameAnimation {
        running: backdrop.moving
        onRunningChanged: {
            if (running)
                backdrop.time = BackdropClock.now()
        }
        onTriggered: {
            const now = BackdropClock.now()
            if (now - backdrop.time >= Theme.motion.backdropFrame / 1000)
                backdrop.time = now
        }
    }
}
