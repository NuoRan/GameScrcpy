import QtQuick

QtObject {
    id: glass

    property bool dark: true
    property bool solid: false
    property color accent: "#FF6B3D"

    final readonly property color base: dark ? "#0B0C10" : "#E9ECF1"
    final readonly property color island: solid ? islandSolid : islandClear
    final readonly property color islandClear: dark ? "#7512131A" : "#8FFFFFFF"
    final readonly property color islandSolid: dark ? "#16171C" : "#F3F4F7"
    final readonly property color card: solid ? cardSolid : cardClear
    final readonly property color cardClear: dark ? "#0DFFFFFF" : "#ADFFFFFF"
    final readonly property color cardSolid: dark ? "#1F2026" : "#FFFFFF"
    final readonly property color cardHover: solid ? cardHoverSolid : cardHoverClear
    final readonly property color cardHoverClear: dark ? "#15FFFFFF" : "#E0FFFFFF"
    final readonly property color cardHoverSolid: dark ? "#25262D" : "#FFFFFF"
    final readonly property color thick: solid ? thickSolid : thickClear
    final readonly property color thickClear: dark ? "#E61E2028" : "#F0FBFCFD"
    final readonly property color thickSolid: dark ? "#24262D" : "#FFFFFF"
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
    final readonly property color mirrorBar: solid ? thickSolid : dark ? "#F514151B" : thick
    final readonly property color capsule: solid ? thickSolid : dark ? "#E61A1C24" : thick
    final readonly property color statusPill: solid ? thickSolid : dark ? "#DB16181E" : thick
    final readonly property color onPicture: "#99080A0E"
    final readonly property color onPictureEdge: "#1FFFFFFF"
    final readonly property color onPictureText: "#EDEFF3"
    final readonly property color onPictureLive: "#FF8A62"
    final readonly property color onPictureOk: "#5BE3A8"
    final readonly property color onPictureWarn: "#FFC44D"
    final readonly property color onPictureBad: "#FF8589"
    final readonly property color pictureDim: "#59000000"
    final readonly property color popoverDim: "#80000000"
    final readonly property color noPicture: "#0B0C10"
    final readonly property color noPictureCard: "#08FFFFFF"
    final readonly property color noPictureEdge: "#1FFFFFFF"
    final readonly property color thumbDim: "#6106080C"
    final readonly property color thumbShade: "#6B000000"
    final readonly property color checkOnPicture: "#59000000"
    final readonly property color checkOnPictureEdge: "#8CFFFFFF"
    final readonly property color keyCap: "#9E12141A"
    final readonly property color keyCapEdge: "#38FFFFFF"
    final readonly property color joyEdge: "#47FFFFFF"
    final readonly property color joyFill: "#0FFFFFFF"
    final readonly property color joyFillEdge: "#05FFFFFF"
    final readonly property color camZone: "#59FFFFFF"
    final readonly property color select: Qt.rgba(accent.r, accent.g, accent.b, 0.75)
    final readonly property color focusGlow: Qt.rgba(accent.r, accent.g, accent.b, 0.22)
    final readonly property color spinnerTrack: Qt.rgba(accent.r, accent.g, accent.b, 0.25)
    final readonly property color accentWash: Qt.rgba(accent.r, accent.g, accent.b, 0.18)
    final readonly property color dangerGlow: "#29FF5A5F"
    final readonly property color closeHover: "#C42B1C"
    final readonly property color closePress: "#B22A1C"
    final readonly property color bannerWarn: "#1AFFB020"
    final readonly property color pillOk: "#1F3DDC97"
    final readonly property color pillWarn: "#21FFB020"
    final readonly property color pillBad: "#1FFF5A5F"
    final readonly property color bannerBad: "#1AFF5A5F"
    final readonly property color bannerInfo: "#1A4C8DFF"
    final readonly property color badgeShadow: "#2E000000"
    final readonly property color railDotRing: "#2E000000"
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

    final readonly property var backdropPalettes: ({
        blue: {
            base: "#9AC5E7",
            blobs: [
                { color: "#004AFF", alpha: 0.9993, rx: 0.3445, ry: 0.4730 },
                { color: "#000144", alpha: 0.9989, rx: 0.2488, ry: 0.3166 },
                { color: "#55B0F5", alpha: 0.9000, rx: 0.4467, ry: 0.1738 },
                { color: "#005EFF", alpha: 0.9996, rx: 0.2058, ry: 0.4153 },
                { color: "#0037C0", alpha: 0.9999, rx: 0.1837, ry: 0.3060 },
                { color: "#0042FF", alpha: 0.9956, rx: 0.2188, ry: 0.4386 }
            ]
        },
        "neutral-dark": {
            base: "#0E0F13",
            blobs: [
                { color: "#1B1E26", alpha: 0.6247, rx: 0.8332, ry: 0.4758 },
                { color: "#7683A5", alpha: 0.3068, rx: 0.5480, ry: 0.2845 },
                { color: "#7683A5", alpha: 0.2000, rx: 0.4000, ry: 0.2500 },
                { color: "#FF7948", alpha: 0.1000, rx: 0.4163, ry: 0.3353 }
            ]
        },
        "neutral-light": {
            base: "#E1E5EC",
            blobs: [
                { color: "#F1F3F6", alpha: 0.6545, rx: 0.6994, ry: 0.4818 },
                { color: "#FFFFFF", alpha: 0.9003, rx: 0.5430, ry: 0.3589 },
                { color: "#FFFFFF", alpha: 0.6000, rx: 0.4000, ry: 0.2800 },
                { color: "#FFA47F", alpha: 0.2000, rx: 0.4645, ry: 0.3708 }
            ]
        }
    })
    final readonly property var backdropShades: ({
        dark: { color: "#0A0B0F", stops: [[0, 0.68], [0.5, 0.65], [1, 0.72]] },
        light: { color: "#F0F3F8", stops: [[0, 0.66], [0.5, 0.60], [1, 0.70]] }
    })

    final readonly property real thickBlur: 24
    final readonly property real glintAngle: 140
    final readonly property real glintReach: 0.34
    final readonly property real buttonGlintAngle: 150
    final readonly property real buttonGlintReach: 0.42
    final readonly property real statusBlur: 20
    final readonly property real hintBlur: 10
    final readonly property color recordingHalo: "#4DFF5A5F"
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
    final readonly property var keyCapSelectedGlow: [shadow(Qt.rgba(accent.r, accent.g, accent.b, 0.7), 0, 0, 18, -2)]
    final readonly property var joySelectedGlow: [shadow(Qt.rgba(accent.r, accent.g, accent.b, 0.6), 0, 0, 22, -4)]
    final readonly property var aiBubbleGlow: [shadow(Qt.rgba(accent.r, accent.g, accent.b, 0.55), 0, 0, 24, -6)]
    final readonly property var aiBubbleHoverGlow: [shadow(Qt.rgba(accent.r, accent.g, accent.b, 0.75), 0, 0, 34, -4)]
    final readonly property var previewKeyGlow: [shadow(Qt.rgba(accent.r, accent.g, accent.b, 0.8), 0, 0, 16, 0)]
    final readonly property color previewDim: "#66000000"
    final readonly property color previewRailDark: "#14FFFFFF"
    final readonly property color previewRailLight: "#0F000000"
    final readonly property color previewPanelDark: "#0FFFFFFF"
    final readonly property color previewPanelLight: "#CCFFFFFF"
    final readonly property color maskOpaque: "#FF000000"
    final readonly property color helpArtRed: "#59B8322C"
    final readonly property color helpArtBlue: "#592F63C6"
    final readonly property color helpArtGreen: "#663C6E47"
    final readonly property color tourDim: "#8C040508"
    final readonly property color guideOk: "#403DDC97"
    final readonly property color tourDimLight: "#591C2030"
    final readonly property color tourGlow: Qt.rgba(accent.r, accent.g, accent.b, 0.5)
    final readonly property color codeBg: dark ? "#52000000" : "#0D141E32"
    final readonly property color conflictRing: "#80000000"
    final readonly property color grip: "#E01A1C24"
    final readonly property color gripEdge: "#1FFFFFFF"
    final readonly property var gripShadow: [shadow("#99000000", 0, 6, 14, -6)]
    final readonly property color revealGlow: Qt.rgba(accent.r, accent.g, accent.b, 0.9)
    final readonly property var annotationShadow: [shadow("#80000000", 0, 4, 12, -4)]
    final readonly property var systemToastShadow: [shadow("#99000000", 0, 14, 36, -10)]
    final readonly property var phoneShadow: [shadow("#B3000000", 0, 30, 70, -20)]
    final readonly property var appIconShadowSpec: [shadow("#80000000", 0, 6, 14, -8)]
    final readonly property var knobShadow: [shadow("#59000000", 0, 1, 4, 0)]
    final readonly property var gridChosenGlow: [shadow(Qt.rgba(accent.r, accent.g, accent.b, 0.6), 0, 0, 24, -6)]
    final readonly property var wheelShadow: [shadow("#B3000000", 0, 20, 50, -16)]
    final readonly property var nodeSelectedShadow: [shadow(Qt.rgba(accent.r, accent.g, accent.b, 0.65), 0, 0, 32, -6),
                                                     shadow("#99000000", 0, 14, 30, -12)]
    final readonly property var stateShadow: dark ? [shadow("#99000000", 0, 12, 28, -12)]
                                                  : [shadow("#4D1E243C", 0, 10, 24, -14)]
    final readonly property var stateCurrentShadow: [shadow(Qt.rgba(accent.r, accent.g, accent.b, 0.6), 0, 0, 30, -6),
                                                     shadow("#99000000", 0, 12, 28, -12)]
    final readonly property real bpHeadFade: 0.35
    final readonly property color bpHeadSheen: "#24FFFFFF"
    final readonly property color bpHeadSheenClear: "#00FFFFFF"
    final readonly property real bpHeadSheenReach: 0.6
    final readonly property color wheel: "#D1161820"
    final readonly property color wheelEdge: "#1FFFFFFF"
    final readonly property color wheelSlice: "#0FFFFFFF"
    final readonly property color wheelSliceEdge: "#1AFFFFFF"
    final readonly property color wheelHub: "#E60A0C12"
    final readonly property color wheelHubEdge: "#24FFFFFF"
    final readonly property color knobEdge: "#0F000000"
    final readonly property color visionChosen: Qt.rgba(accent.r, accent.g, accent.b, 0.12)
    final readonly property color visionDraft: Qt.rgba(accent.r, accent.g, accent.b, 0.1)
    final readonly property color visionHit: "#1F3DDC97"
    final readonly property color visionMark: "#B3FFFFFF"
    final readonly property color visionMarkSoft: "#99FFFFFF"
    final readonly property color timelineStep: Qt.rgba(accent.r, accent.g, accent.b, 0.55)
    final readonly property color timelineAction: "#8C4C8DFF"
    final readonly property color keymapDim: "#73000000"
    final readonly property real minimapNode: 0.7

    function shadow(tint: color, x: real, y: real, blur: real, spread: real): var {
        return { color: tint, x: x, y: y, blur: blur, spread: spread }
    }
}
