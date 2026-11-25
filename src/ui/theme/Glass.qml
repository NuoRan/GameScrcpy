import QtQuick

QtObject {
    id: glass

    property bool dark: true
    property bool solid: false

    final readonly property string backdrop: solid ? "" : dark ? "acrylic" : "mica"
    final readonly property color frame: dark ? "#1C1E24" : "#E7EAEE"
    final readonly property color frameTint: dark ? "#260E1016" : "#00FFFFFF"

    final readonly property color island: solid ? (dark ? "#131418" : "#F5F6F8") : (dark ? "#5C101117" : "#80FFFFFF")
    final readonly property color card: solid ? (dark ? "#202126" : "#FFFFFF") : (dark ? "#0FFFFFFF" : "#CCFFFFFF")
    final readonly property color cardHover: solid ? (dark ? "#26272C" : "#FFFFFF") : (dark ? "#18FFFFFF" : "#F2FFFFFF")
    final readonly property color thick: solid ? (dark ? "#1E2028" : "#FFFFFF") : (dark ? "#F51E2028" : "#F7FCFCFD")
    final readonly property color navPill: dark ? "#17FFFFFF" : "#A8FFFFFF"
    final readonly property color thumb: dark ? "#1CFFFFFF" : "#FFFFFFFF"
    final readonly property color chip: dark ? "#0AFFFFFF" : "#0E000000"
    final readonly property color control: dark ? "#0FFFFFFF" : "#C7FFFFFF"
    final readonly property color controlHover: dark ? "#1AFFFFFF" : "#FFFFFFFF"
    final readonly property color controlEdge: dark ? "#17FFFFFF" : "#17000000"
    final readonly property color primary: dark ? "#17FFFFFF" : "#EBFFFFFF"
    final readonly property color primaryHover: dark ? "#21FFFFFF" : "#FFFFFFFF"
    final readonly property color well: dark ? "#47000000" : "#0D000000"
    final readonly property color wellStroke: dark ? "#14FFFFFF" : "#1A000000"
    final readonly property color glint: dark ? "#17FFFFFF" : "#00FFFFFF"
    final readonly property color glintControl: dark ? "#1AFFFFFF" : "#00FFFFFF"

    final readonly property ShadowSpec islandFar: ShadowSpec {
        color: glass.dark ? "#73000000" : "#3310141E"
        blur: glass.dark ? 60 : 34
        offset: glass.dark ? 30 : 14
        spread: glass.dark ? -34 : -20
    }
    final readonly property ShadowSpec islandNear: ShadowSpec {
        color: glass.dark ? "#00000000" : "#0D10141E"
        blur: 22
    }
    final readonly property ShadowSpec cardFar: ShadowSpec {
        color: glass.dark ? "#00000000" : "#0A10141E"
        blur: 12
        offset: 4
    }
    final readonly property ShadowSpec cardNear: ShadowSpec {
        color: glass.dark ? "#00000000" : "#0A10141E"
        blur: 2
        offset: 1
    }
    final readonly property ShadowSpec cardHoverFar: ShadowSpec {
        color: glass.dark ? "#6B000000" : "#1410141E"
        blur: glass.dark ? 34 : 24
        offset: glass.dark ? 14 : 10
        spread: glass.dark ? -14 : 0
    }
    final readonly property ShadowSpec cardHoverNear: ShadowSpec {
        color: glass.dark ? "#00000000" : "#0D10141E"
        blur: 4
        offset: 2
    }
    final readonly property ShadowSpec floatFar: ShadowSpec {
        color: glass.dark ? "#A6000000" : "#3810141E"
        blur: glass.dark ? 60 : 40
        offset: glass.dark ? 24 : 16
        spread: -12
    }
    final readonly property ShadowSpec floatNear: ShadowSpec {
        color: glass.dark ? "#80000000" : "#1410141E"
        blur: glass.dark ? 18 : 8
        offset: glass.dark ? 6 : 2
        spread: glass.dark ? -6 : 0
    }
    final readonly property ShadowSpec primaryFar: ShadowSpec {
        color: glass.dark ? "#80000000" : "#2410141E"
        blur: glass.dark ? 16 : 12
        offset: glass.dark ? 6 : 4
        spread: glass.dark ? -10 : -6
    }
    final readonly property ShadowSpec primaryNear: ShadowSpec {
        color: glass.dark ? "#00000000" : "#1410141E"
        blur: 2
        offset: 1
    }
    final readonly property ShadowSpec controlNear: ShadowSpec {
        color: glass.dark ? "#00000000" : "#0F10141E"
        blur: 2
        offset: 1
    }
    final readonly property ShadowSpec pillNear: ShadowSpec {
        color: glass.dark ? "#00000000" : "#0D000000"
        blur: 2
        offset: 1
    }

    final readonly property int islandGap: 10
}
