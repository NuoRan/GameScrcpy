import QtQuick

QtObject {
    property bool dark: true
    property bool solid: false
    property color accent: "#FF6B3D"

    final readonly property color base: dark ? "#06070B" : "#E9ECF2"
    final readonly property color glowA: accent
    final readonly property color glowB: dark ? "#7C5CFF" : "#9C86FF"
    final readonly property color glowC: dark ? "#19C3E6" : "#4FD3EE"
    final readonly property real glowStrength: solid ? (dark ? 0.16 : 0.2) : (dark ? 0.8 : 0.6)
    final readonly property color dim: dark ? "#2E060709" : "#30E9ECF2"
    final readonly property color vignette: dark ? "#5C060709" : "#55E9ECF2"

    final readonly property color nav: solid ? (dark ? "#0F1117" : "#E2E5EC") : (dark ? "#570C0D13" : "#8CFFFFFF")
    final readonly property color island: solid ? (dark ? "#15171F" : "#F3F4F8") : (dark ? "#8F14161F" : "#B8FFFFFF")
    final readonly property color card: solid ? (dark ? "#1B1E27" : "#FFFFFF") : (dark ? "#0BFFFFFF" : "#99FFFFFF")
    final readonly property color cardHover: solid ? (dark ? "#20242E" : "#FFFFFF") : (dark ? "#12FFFFFF" : "#CCFFFFFF")
    final readonly property color thick: solid ? (dark ? "#1B1E27" : "#FFFFFF") : (dark ? "#E0181A24" : "#E6FFFFFF")
    final readonly property color well: dark ? "#47000000" : "#0D000000"
    final readonly property color wellStroke: dark ? "#14FFFFFF" : "#1A000000"

    final readonly property color edge: dark ? "#14FFFFFF" : "#14000000"
    final readonly property color edgeStrong: dark ? "#24FFFFFF" : "#21000000"
    final readonly property color sheen: dark ? "#1FFFFFFF" : "#CCFFFFFF"
    final readonly property color sheenFade: dark ? "#00FFFFFF" : "#00FFFFFF"
    final readonly property color lightTop: solid ? "#00FFFFFF" : (dark ? "#0AFFFFFF" : "#33FFFFFF")
    final readonly property color lightClear: "#00FFFFFF"
    final readonly property real glowWeakWeight: 0.7
    final readonly property color spotlight: dark ? "#14FFFFFF" : "#59FFFFFF"
    final readonly property color islandShadow: dark ? "#8C000000" : "#24000000"
    final readonly property color floatShadow: dark ? "#A6000000" : "#33000000"
    final readonly property color accentGlow: Qt.rgba(accent.r, accent.g, accent.b, dark ? 0.55 : 0.35)
    final readonly property color accentWarm: Qt.hsla(accent.hslHue - 0.03 < 0 ? accent.hslHue + 0.97 : accent.hslHue - 0.03,
                                                      Math.min(1, accent.hslSaturation), Math.min(1, accent.hslLightness + 0.06), 1)

    final readonly property int islandGap: 10
    final readonly property int islandShadowBlur: 48
    final readonly property int islandShadowOffset: 18
    final readonly property int floatShadowBlur: 40
    final readonly property int floatShadowOffset: 14
}
