import QtQuick

QtObject {
    id: glass

    property bool dark: true
    property bool solid: false
    property color accent: "#FF6B3D"

    final readonly property color base: dark ? "#0B0C10" : "#E9ECF1"

    final readonly property color island: solid ? (dark ? "#16171C" : "#F3F4F7") : (dark ? "#7512131A" : "#8FFFFFFF")
    final readonly property color card: solid ? (dark ? "#1F2026" : "#FFFFFF") : (dark ? "#0DFFFFFF" : "#ADFFFFFF")
    final readonly property color cardHover: solid ? (dark ? "#25262D" : "#FFFFFF") : (dark ? "#15FFFFFF" : "#E0FFFFFF")
    final readonly property color thick: solid ? (dark ? "#24262D" : "#FFFFFF") : (dark ? "#E61E2028" : "#F0FBFCFD")
    final readonly property color bar: solid ? (dark ? "#16171C" : "#FFFFFF") : (dark ? "#F514151B" : "#F0FBFCFD")
    final readonly property color navPill: dark ? "#18FFFFFF" : "#B8FFFFFF"
    final readonly property color thumb: dark ? "#1FFFFFFF" : "#FFFFFFFF"
    final readonly property color chip: dark ? "#12FFFFFF" : "#0F141E32"
    final readonly property color control: dark ? "#11FFFFFF" : "#CCFFFFFF"
    final readonly property color controlHover: dark ? "#1AFFFFFF" : "#FFFFFFFF"
    final readonly property color controlEdge: dark ? "#00FFFFFF" : "#14141E32"
    final readonly property color primary: dark ? "#17FFFFFF" : "#EBFFFFFF"
    final readonly property color primaryHover: dark ? "#21FFFFFF" : "#FFFFFFFF"
    final readonly property color well: dark ? "#47000000" : "#0E141E32"
    final readonly property color wellStroke: dark ? "#12FFFFFF" : "#1A141E32"
    final readonly property color glint: dark ? "#26FFFFFF" : "#00FFFFFF"
    final readonly property color glintSoft: dark ? "#12FFFFFF" : "#00FFFFFF"
    final readonly property color glintControl: dark ? "#26FFFFFF" : "#00FFFFFF"
    final readonly property color select: Qt.rgba(glass.accent.r, glass.accent.g, glass.accent.b, 0.75)
    final readonly property color onPicture: "#99080A0E"
    final readonly property color onPictureEdge: "#1FFFFFFF"
    final readonly property color onPictureText: "#EDEFF3"

    final readonly property color shadePicture: dark ? "#08090C" : "#F4F6FA"
    final readonly property color shadeWallpaper: dark ? "#0A0B0F" : "#F0F3F8"
    final readonly property var shadePictureStops: dark ? [0.6, 0.56, 0.7] : [0.66, 0.6, 0.72]
    final readonly property var shadeWallpaperStops: dark ? [0.68, 0.65, 0.72] : [0.66, 0.6, 0.7]
    final readonly property real ambientSaturation: dark ? 0.3 : 0.15
    final readonly property real ambientBlurLevel: 1
    final readonly property real ambientBrightness: dark ? -0.08 : 0.04
    final readonly property color studioBase: dark ? "#191B22" : "#EEF0F4"
    final readonly property color studioEdge: dark ? "#0D0E12" : "#DFE3EA"
    final readonly property color studioKey: dark ? "#4D7684A8" : "#E6FFFFFF"
    final readonly property color studioWarm: dark ? "#29FF7848" : "#42FFA884"
    final readonly property color studioClear: dark ? "#007684A8" : "#00FFFFFF"
    final readonly property color studioWarmClear: dark ? "#00FF7848" : "#00FFA884"
    final readonly property var studioKeyAt: [dark ? 0.18 : 0.15, 0, 0.7, 0.6]
    final readonly property var studioWarmAt: [1, 1, 0.6, 0.7]
    final readonly property var studioBaseAt: [0.6, 0.4, 0.9, 0.9]
    final readonly property real studioReach: 0.7

    function shadeAt(wallpaper: bool, index: int, boost: real): color {
        const tone = wallpaper ? shadeWallpaper : shadePicture
        const stops = wallpaper ? shadeWallpaperStops : shadePictureStops
        return Qt.rgba(tone.r, tone.g, tone.b, Math.min(1, stops[index] + boost))
    }

    final readonly property ShadowSpec islandFar: ShadowSpec {
        color: glass.dark ? "#9E000000" : "#471E243C"
        blur: glass.dark ? 70 : 50
        offset: glass.dark ? 30 : 24
        spread: -30
    }
    final readonly property ShadowSpec islandNear: ShadowSpec {
        color: glass.dark ? "#66000000" : "#1A1E243C"
        blur: glass.dark ? 24 : 8
        offset: glass.dark ? 8 : 2
        spread: glass.dark ? -14 : -4
    }
    final readonly property ShadowSpec cardFar: ShadowSpec {
        color: glass.dark ? "#00000000" : "#241E243C"
        blur: 16
        offset: 6
        spread: -10
    }
    final readonly property ShadowSpec cardNear: ShadowSpec {
        color: glass.dark ? "#00000000" : "#0F1E243C"
        blur: 2
        offset: 1
    }
    final readonly property ShadowSpec cardHoverFar: ShadowSpec {
        color: glass.dark ? "#B3000000" : "#421E243C"
        blur: glass.dark ? 34 : 32
        offset: 16
        spread: glass.dark ? -18 : -16
    }
    final readonly property ShadowSpec cardHoverNear: ShadowSpec {
        color: glass.dark ? "#00000000" : "#0F1E243C"
        blur: 4
        offset: 2
    }
    final readonly property ShadowSpec floatFar: ShadowSpec {
        color: glass.dark ? "#B3000000" : "#571E243C"
        blur: 48
        offset: 22
        spread: glass.dark ? -16 : -18
    }
    final readonly property ShadowSpec floatNear: ShadowSpec {
        color: glass.dark ? "#80000000" : "#241E243C"
        blur: 14
        offset: 4
        spread: -6
    }
    final readonly property ShadowSpec primaryFar: ShadowSpec {
        color: Qt.rgba(glass.accent.r, glass.accent.g, glass.accent.b, glass.dark ? 0.55 : 0.45)
        blur: 16
        offset: 6
        spread: -10
    }
    final readonly property ShadowSpec primaryNear: ShadowSpec {
        color: glass.dark ? "#40000000" : "#141E243C"
        blur: 2
        offset: 1
    }
    final readonly property ShadowSpec controlNear: ShadowSpec {
        color: glass.dark ? "#40000000" : "#141E243C"
        blur: 2
        offset: 1
    }
    final readonly property ShadowSpec pillNear: ShadowSpec {
        color: glass.dark ? "#40000000" : "#141E243C"
        blur: 2
        offset: 1
    }

    final readonly property int islandGap: 8

    final readonly property color brandFrom: "#FF8A4C"
    final readonly property color brandMid: "#FF5A3C"
    final readonly property color brandTo: "#D93D6A"
    final readonly property color brandInk: "#EBFFFFFF"
    final readonly property color brandEdge: "#2EFFFFFF"
}
