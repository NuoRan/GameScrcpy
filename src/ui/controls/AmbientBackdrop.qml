pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import QtQuick.Shapes
import GameScrcpy.Theme
import "Ambience.js" as Ambience

Item {
    id: backdrop

    property string kind: "studio"
    property url source
    property rect screenRect
    property color fill: Theme.glass.base
    property real brightest: -1

    readonly property bool solid: Theme.reducedTransparency
    readonly property bool wallpaper: kind === "wallpaper" || kind === "color"
    readonly property bool pictured: !solid && (kind === "picture" || kind === "wallpaper")
                                     && source.toString() !== ""
    readonly property bool showing: !solid && (kind === "color" || plates.some(plate => plate.opacity >= 1))
    readonly property real boost: {
        if (!Theme.dark)
            return 0
        const glass = Theme.glass
        const shade = wallpaper ? glass.shadeWallpaper : glass.shadePicture
        const stops = wallpaper ? glass.shadeWallpaperStops : glass.shadePictureStops
        const light = kind === "color" ? Ambience.luminance(fill) : brightest
        const needed = Math.max(
            Ambience.shadeFloor(light, shade, [glass.island], Theme.colors.textTertiary, contrastTarget),
            Ambience.shadeFloor(light, shade, [glass.island, glass.card], Theme.colors.textTertiary, contrastTarget))
        return Math.max(0, needed - stops[1])
    }
    readonly property real contrastTarget: 4.5
    readonly property var plates: [first, second]
    readonly property rect place: {
        if (backdrop.wallpaper && backdrop.screenRect.width > 0 && backdrop.Window.window !== null)
            return Qt.rect(backdrop.screenRect.x - backdrop.Window.window.x, backdrop.screenRect.y - backdrop.Window.window.y,
                           backdrop.screenRect.width, backdrop.screenRect.height)
        const bleedX = backdrop.width * Theme.size.ambientBleed
        const bleedY = backdrop.height * Theme.size.ambientBleed
        return Qt.rect(-bleedX, -bleedY, backdrop.width + 2 * bleedX, backdrop.height + 2 * bleedY)
    }
    property int front: 0
    property string wanted

    function present() {
        if (!backdrop.pictured) {
            first.shown = false
            second.shown = false
            return
        }
        const address = backdrop.source.toString()
        const current = backdrop.plates[backdrop.front]
        if (current.source.toString() === address) {
            current.shown = current.ready
            return
        }
        const back = backdrop.plates[1 - backdrop.front]
        backdrop.wanted = address
        back.source = backdrop.source
        if (back.ready)
            backdrop.swap(back)
    }

    function swap(plate: Plate) {
        if (!backdrop.pictured || plate.source.toString() !== backdrop.wanted)
            return
        backdrop.front = plate === first ? 0 : 1
        plate.shown = true
        backdrop.plates[1 - backdrop.front].shown = false
    }

    clip: true
    onSourceChanged: present()
    onPicturedChanged: present()

    Rectangle {
        anchors.fill: parent
        color: Theme.glass.base
    }

    Item {
        anchors.fill: parent
        visible: !backdrop.solid && !backdrop.showing

        Glow {
            at: Theme.glass.studioBaseAt
            inner: Theme.glass.studioBase
            outer: Theme.glass.studioEdge
            reach: 1
        }

        Glow {
            at: Theme.glass.studioKeyAt
            inner: Theme.glass.studioKey
            outer: Theme.glass.studioClear
            reach: Theme.glass.studioReach
        }

        Glow {
            at: Theme.glass.studioWarmAt
            inner: Theme.glass.studioWarm
            outer: Theme.glass.studioWarmClear
            reach: Theme.glass.studioReach
        }
    }

    Rectangle {
        anchors.fill: parent
        visible: !backdrop.solid && backdrop.kind === "color"
        color: backdrop.fill
    }

    Plate {
        id: first
    }

    Plate {
        id: second
    }

    Rectangle {
        anchors.fill: parent
        visible: !backdrop.solid && (backdrop.kind === "color" || first.opacity > 0 || second.opacity > 0)
        gradient: Gradient {
            GradientStop {
                position: 0
                color: Theme.glass.shadeAt(backdrop.wallpaper, 0, backdrop.boost)
            }
            GradientStop {
                position: 0.48
                color: Theme.glass.shadeAt(backdrop.wallpaper, 1, backdrop.boost)
            }
            GradientStop {
                position: 1
                color: Theme.glass.shadeAt(backdrop.wallpaper, 2, backdrop.boost)
            }
        }
    }

    component Plate: Item {
        id: plate

        property url source
        property bool shown: false
        readonly property bool ready: picture.status === Image.Ready

        anchors.fill: parent
        opacity: shown ? 1 : 0
        visible: opacity > 0
        onReadyChanged: {
            if (plate.ready)
                backdrop.swap(plate)
        }

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motion.ambientFade
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }

        Item {
            x: backdrop.place.x
            y: backdrop.place.y
            width: Theme.size.ambientSample
            height: backdrop.place.width > 0 ? Math.round(width * backdrop.place.height / backdrop.place.width) : 0
            transformOrigin: Item.TopLeft
            scale: backdrop.place.width / width
            layer.enabled: true
            layer.smooth: true
            layer.effect: MultiEffect {
                autoPaddingEnabled: false
                blurEnabled: true
                blur: Theme.glass.ambientBlurLevel
                blurMax: Theme.size.ambientBlur
                saturation: Theme.glass.ambientSaturation
                brightness: Theme.glass.ambientBrightness
            }

            Image {
                id: picture

                anchors.fill: parent
                source: plate.source
                asynchronous: true
                cache: false
                smooth: true
                fillMode: backdrop.wallpaper ? Image.Stretch : Image.PreserveAspectCrop
                sourceSize.width: 2 * Theme.size.ambientSample
            }
        }
    }

    component Glow: Shape {
        id: glow

        required property var at
        required property color inner
        required property color outer
        required property real reach
        readonly property real centerX: at[0] * width
        readonly property real centerY: at[1] * height
        readonly property real radiusX: Math.max(1, at[2] * width)
        readonly property real radiusY: Math.max(1, at[3] * height)
        readonly property real squash: radiusY / radiusX

        anchors.fill: parent
        transform: Scale {
            origin.x: glow.centerX
            origin.y: glow.centerY
            yScale: glow.squash
        }

        ShapePath {
            strokeWidth: -1
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: glow.centerX
                centerY: glow.centerY
                centerRadius: glow.radiusX
                focalX: glow.centerX
                focalY: glow.centerY

                GradientStop {
                    position: 0
                    color: glow.inner
                }
                GradientStop {
                    position: glow.reach
                    color: glow.outer
                }
            }

            PathRectangle {
                x: 0
                y: glow.centerY - glow.centerY / glow.squash
                width: glow.width
                height: glow.height / glow.squash
            }
        }
    }
}
