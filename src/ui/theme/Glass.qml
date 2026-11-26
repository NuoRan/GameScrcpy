import QtQuick

QtObject {
    id: glass

    property bool dark: true
    property bool solid: false
    property color accent: "#FF6B3D"

    final readonly property color base: dark ? "#0B0C10" : "#E9ECF1"
    final readonly property color island: solid ? islandSolid : (dark ? "#7512131A" : "#8FFFFFFF")
    final readonly property color islandSolid: dark ? "#16171C" : "#F3F4F7"
    final readonly property color card: solid ? (dark ? "#1F2026" : "#FFFFFF") : (dark ? "#0DFFFFFF" : "#ADFFFFFF")
    final readonly property color cardHover: solid ? (dark ? "#25262D" : "#FFFFFF") : (dark ? "#15FFFFFF" : "#E0FFFFFF")
    final readonly property color thick: solid ? (dark ? "#24262D" : "#FFFFFF") : (dark ? "#E61E2028" : "#F0FBFCFD")
    final readonly property color control: dark ? "#11FFFFFF" : "#CCFFFFFF"
    final readonly property color controlHover: dark ? "#1AFFFFFF" : "#FFFFFFFF"
    final readonly property color primary: dark ? "#17FFFFFF" : "#EBFFFFFF"
    final readonly property color primaryHover: dark ? "#21FFFFFF" : "#FFFFFFFF"
    final readonly property color well: dark ? "#47000000" : "#0E141E32"
    final readonly property color wellStroke: dark ? "#12FFFFFF" : "#1A141E32"
    final readonly property color chip: dark ? "#12FFFFFF" : "#0F141E32"
    final readonly property color navPill: dark ? "#18FFFFFF" : "#B8FFFFFF"
    final readonly property color thumb: dark ? "#1FFFFFFF" : "#FFFFFFFF"
    final readonly property color glint: dark ? "#26FFFFFF" : "#00FFFFFF"
    final readonly property color glintSoft: dark ? "#12FFFFFF" : "#00FFFFFF"
    final readonly property color divider: dark ? "#0FFFFFFF" : "#14141E32"
    final readonly property color lightEdge: "#14141E32"
    final readonly property color lightThumbEdge: "#12141E32"
    final readonly property color winEdge: dark ? "#17FFFFFF" : "#24141E32"
    final readonly property color desk: dark ? "#101116" : "#C9CED7"
    final readonly property color docBg: dark ? "#0D0E12" : "#E4E7EC"
    final readonly property color docPanel: dark ? "#15161B" : "#F4F5F8"
    final readonly property color mirrorBar: dark ? "#F514151B" : thick
    final readonly property color capsule: dark ? "#E61A1C24" : thick
    final readonly property color statusPill: dark ? "#DB16181E" : thick
    final readonly property color onPicture: "#99080A0E"
    final readonly property color onPictureEdge: "#1FFFFFFF"
    final readonly property color onPictureText: "#EDEFF3"
    final readonly property color onPictureLive: "#FF8A62"
    final readonly property color onPictureOk: "#5BE3A8"
    final readonly property color onPictureWarn: "#FFC44D"
    final readonly property color onPictureBad: "#FF8589"
    final readonly property color pictureDim: "#59000000"
    final readonly property color keyCap: "#9E12141A"
    final readonly property color keyCapEdge: "#38FFFFFF"
    final readonly property color joyEdge: "#47FFFFFF"
    final readonly property color joyFill: "#0FFFFFFF"
    final readonly property color camZone: "#59FFFFFF"
    final readonly property color select: Qt.rgba(accent.r, accent.g, accent.b, 0.75)
    final readonly property color focusGlow: Qt.rgba(accent.r, accent.g, accent.b, 0.22)
    final readonly property color dangerGlow: "#29FF5A5F"
    final readonly property color bannerWarn: "#1AFFB020"
    final readonly property color bannerBad: "#1AFF5A5F"
    final readonly property color bannerInfo: "#1A4C8DFF"
    final readonly property color badgeShadow: "#2E000000"
    final readonly property color bpDefaultTint: "#3C6E47"
    final readonly property color bpDefaultTag: "#E63C6E47"
    final readonly property color bpHeaderSheen: "#24FFFFFF"
    final readonly property color annotation: "#7C5CFF"
    final readonly property color taskbar: dark ? "#D1202024" : "#DBEEF0F4"
    final readonly property color taskbarText: dark ? "#FFFFFF" : "#111111"
    final readonly property color systemToast: dark ? "#F528282C" : "#FAFAFAFC"
    final readonly property color systemToastText: dark ? "#FFFFFF" : "#111111"
    final readonly property color phoneBody: dark ? "#0B0C10" : "#F4F5F8"
    final readonly property color phoneBezel: "#1C1D22"
    final readonly property color phoneRim: "#2B2C33"
    final readonly property color qrInk: "#111111"
    final readonly property color qrPaper: "#FFFFFF"
    final readonly property color appIconShadow: "#80000000"

    final readonly property color brandFrom: "#FF8A4C"
    final readonly property color brandMid: "#FF5A3C"
    final readonly property color brandTo: "#D93D6A"
    final readonly property color brandInk: "#EBFFFFFF"
    final readonly property color brandEdge: "#2EFFFFFF"

    final readonly property real ambientBlur: 64
    final readonly property real ambientSaturation: dark ? 1.3 : 1.15
    final readonly property real ambientBrightness: dark ? 0.92 : 1.04
    final readonly property real ambientOverscan: 0.12
    final readonly property real ambientScale: 1.06
    final readonly property real wallBlur: 70
    final readonly property real wallSaturation: 1.4
    final readonly property color shadePicture: dark ? "#08090C" : "#F4F6FA"
    final readonly property var shadePictureStops: dark ? [0.6, 0.56, 0.7] : [0.66, 0.6, 0.72]
    final readonly property color shadeWallpaper: dark ? "#0A0B0F" : "#F0F3F8"
    final readonly property var shadeWallpaperStops: dark ? [0.68, 0.65, 0.72] : [0.66, 0.6, 0.7]
    final readonly property var shadeAt: [0, 0.46, 1]
    final readonly property var shadeWallAt: [0, 0.5, 1]
    final readonly property color studioKey: dark ? "#4D7684A8" : "#E6FFFFFF"
    final readonly property color studioWarm: dark ? "#29FF7848" : "#42FFA884"
    final readonly property color studioCenter: dark ? "#191B22" : "#EEF0F4"
    final readonly property color studioEdge: dark ? "#0D0E12" : "#DFE3EA"
    final readonly property var studioKeyAt: [dark ? 0.18 : 0.15, 0, 0.7, 0.6]
    final readonly property var studioWarmAt: [1, 1, 0.6, 0.7]
    final readonly property var studioCenterAt: [0.6, 0.4, 0.9, 0.9]
    final readonly property real studioReach: 0.7

    final readonly property real thickBlur: 24
    final readonly property real thickSaturation: 1.5
    final readonly property real dialogBlur: 30

    final readonly property var islandShadow: dark
        ? [shadow("#9E000000", 0, 30, 70, -30), shadow("#66000000", 0, 8, 24, -14)]
        : [shadow("#471E243C", 0, 24, 50, -30), shadow("#1A1E243C", 0, 2, 8, -4)]
    final readonly property var cardShadow: dark ? [] : [shadow("#0F1E243C", 0, 1, 2, 0), shadow("#241E243C", 0, 6, 16, -10)]
    final readonly property var cardHoverShadow: dark
        ? [shadow("#B3000000", 0, 16, 34, -18)]
        : [shadow("#0F1E243C", 0, 2, 4, 0), shadow("#421E243C", 0, 16, 32, -16)]
    final readonly property var floatShadow: dark
        ? [shadow("#B3000000", 0, 22, 48, -16), shadow("#80000000", 0, 4, 14, -6)]
        : [shadow("#571E243C", 0, 22, 48, -18), shadow("#241E243C", 0, 4, 14, -6)]
    final readonly property var controlShadow: dark ? [shadow("#40000000", 0, 1, 2, 0)] : [shadow("#141E243C", 0, 1, 2, 0)]
    final readonly property var primaryShadow: dark
        ? [shadow(Qt.rgba(accent.r, accent.g, accent.b, 0.55), 0, 6, 16, -10), shadow("#40000000", 0, 1, 2, 0)]
        : [shadow(Qt.rgba(accent.r, accent.g, accent.b, 0.45), 0, 6, 16, -10)]
    final readonly property var windowShadow: dark
        ? [shadow("#A6000000", 0, 30, 80, -20), shadow("#73000000", 0, 10, 30, -10)]
        : [shadow("#611E243C", 0, 30, 70, -24), shadow("#331E243C", 0, 8, 24, -12)]
    final readonly property var nodeShadow: dark ? [shadow("#99000000", 0, 14, 30, -12)] : [shadow("#4D1E243C", 0, 10, 24, -14)]
    final readonly property var keyCapShadow: [shadow("#99000000", 0, 4, 10, -4)]
    final readonly property var annotationShadow: [shadow("#80000000", 0, 4, 12, -4)]
    final readonly property var systemToastShadow: [shadow("#99000000", 0, 14, 36, -10)]
    final readonly property var phoneShadow: [shadow("#B3000000", 0, 30, 70, -20)]
    final readonly property var appIconShadowSpec: [shadow("#80000000", 0, 6, 14, -8)]
    final readonly property var knobShadow: [shadow("#59000000", 0, 1, 4, 0)]

    function shadow(tint: color, x: real, y: real, blur: real, spread: real): var {
        return { color: tint, x: x, y: y, blur: blur, spread: spread }
    }

    function shade(wallpaper: bool, index: int, boost: real): color {
        const tone = wallpaper ? shadeWallpaper : shadePicture
        const stops = wallpaper ? shadeWallpaperStops : shadePictureStops
        return Qt.rgba(tone.r, tone.g, tone.b, Math.min(1, stops[index] + boost))
    }
}
