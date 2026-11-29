pragma Singleton

import QtQuick

QtObject {
    id: theme

    property bool dark: true
    property string style: "blue"
    property string accentName: "ember"
    property bool reducedMotion: false
    property bool reducedTransparency: false
    property var palette: ({})

    readonly property var accentChoices: ({
        ember: "#FF6B3D",
        teal: "#22D3C5",
        azure: "#4C8DFF",
        lime: "#B8F34A",
        rose: "#FF4D8D",
        amber: "#FFB020"
    })
    readonly property var accentTones: ({
        ember: "orange",
        teal: "teal",
        azure: "azure",
        lime: "lime",
        rose: "rose",
        amber: "amber"
    })
    readonly property string accentTone: accentTones[accentName] ?? "orange"
    readonly property var accentTextDarkChoices: ({
        ember: "#FF7A4F",
        teal: "#4FDDD1",
        azure: "#6EA3FF",
        lime: "#C3F56A",
        rose: "#FF6E9F",
        amber: "#FFBE47"
    })
    readonly property var accentTextLightChoices: ({
        ember: "#C2461C",
        teal: "#0E7C74",
        azure: "#2F6BD9",
        lime: "#4D7A0A",
        rose: "#C21F5B",
        amber: "#A15C00"
    })
    readonly property var tones: ({
        orange: { fill: "#29FF7A45", dark: "#FF8A5B", light: "#C8501E" },
        azure: { fill: "#294C8DFF", dark: "#78A8FF", light: "#2F6BD9" },
        teal: { fill: "#262DD4BF", dark: "#4FD8C4", light: "#0F8A7A" },
        lime: { fill: "#2984CC16", dark: "#9BD84A", light: "#4D7C0F" },
        rose: { fill: "#26F43F5E", dark: "#FF7088", light: "#C41D45" },
        amber: { fill: "#29F59E0B", dark: "#FFBE4D", light: "#A15C00" },
        violet: { fill: "#2B8B5CF6", dark: "#A98BFF", light: "#6D3FE0" },
        danger: { fill: "#24FF5A5F", dark: "#FF6B70", light: "#C8323A" }
    })

    function toneFill(tone: string): color {
        if (tone === "accent")
            return Qt.rgba(colors.accent.r, colors.accent.g, colors.accent.b, 0.15)
        const found = tones[tone]
        return found !== undefined ? Qt.color(found.fill) : glass.chip
    }

    function toneInk(tone: string): color {
        if (tone === "accent")
            return colors.accentText
        const found = tones[tone]
        return found !== undefined ? Qt.color(dark ? found.dark : found.light) : colors.textSecondary
    }

    function alpha(base: color, amount: real): color {
        return Qt.rgba(base.r, base.g, base.b, amount)
    }

    final readonly property ColorTokens colors: ColorTokens {
        dark: theme.dark
        accent: theme.accentChoices[theme.accentName] ?? theme.accentChoices.ember
        accentTextDark: theme.accentTextDarkChoices[theme.accentName] ?? theme.accentTextDarkChoices.ember
        accentTextLight: theme.accentTextLightChoices[theme.accentName] ?? theme.accentTextLightChoices.ember
        overrides: (theme.dark ? theme.palette.dark : theme.palette.light) ?? ({})
    }
    final readonly property Glass glass: Glass {
        dark: theme.dark
        solid: theme.reducedTransparency
        accent: theme.colors.accent
    }
    final readonly property Typography type: Typography {}
    final readonly property Size size: Size {}
    final readonly property Spacing space: Spacing {}
    final readonly property Radius radius: Radius {}
    final readonly property HintGeometry hint: HintGeometry {}
    final readonly property Motion motion: Motion {
        reduced: theme.reducedMotion
    }
    readonly property real disabledOpacity: 0.42
    readonly property real fadedOpacity: 0.6
    readonly property real switchDisabledOpacity: 0.4
}
