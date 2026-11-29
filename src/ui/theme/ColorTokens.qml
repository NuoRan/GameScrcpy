import QtQuick

QtObject {
    property bool dark: true
    property color accent: "#FF6B3D"
    property color accentTextDark: "#FF7A4F"
    property color accentTextLight: "#C2461C"
    property var overrides: ({})

    final readonly property color bgBase: overrides.bgBase ?? (dark ? "#0B0C10" : "#E9ECF1")
    final readonly property color bgRaised: overrides.bgRaised ?? (dark ? "#16171C" : "#F3F4F7")
    final readonly property color bgOverlay: overrides.bgOverlay ?? (dark ? "#1F2026" : "#FFFFFF")
    final readonly property color bgElevated: overrides.bgElevated ?? (dark ? "#24262D" : "#FFFFFF")
    final readonly property color bgSunken: overrides.bgSunken ?? (dark ? "#0D0E12" : "#E4E7EC")
    final readonly property color bgFrosted: overrides.bgFrosted ?? (overrides.bgElevated !== undefined
                                                                     ? Qt.rgba(bgElevated.r, bgElevated.g, bgElevated.b,
                                                                               dark ? 0xE6 / 255 : 0xF0 / 255)
                                                                     : (dark ? "#E61E2028" : "#F0FBFCFD"))
    final readonly property color bgCode: overrides.bgCode ?? (dark ? overrides.bgSunken ?? "#52000000"
                                                                    : overrides.bgOverlay ?? "#0D141E32")
    final readonly property color bgEditor: overrides.bgEditor ?? (dark ? overrides.bgBase ?? "#0D0F13"
                                                                        : overrides.bgOverlay ?? "#EEF0F4")
    final readonly property color strokeSubtle: overrides.strokeSubtle ?? (dark ? "#0FFFFFFF" : "#14141E32")
    final readonly property color strokeDefault: overrides.strokeDefault ?? (dark ? "#1AFFFFFF" : "#1F141E32")
    final readonly property color strokeStrong: overrides.strokeStrong ?? (dark ? "#29FFFFFF" : "#2E141E32")
    final readonly property color stateHover: overrides.stateHover ?? (dark ? "#0BFFFFFF" : "#0A141E32")
    final readonly property color statePress: overrides.statePress ?? (dark ? "#14FFFFFF" : "#12141E32")
    final readonly property color stateSelected: overrides.stateSelected ?? (dark ? "#13FFFFFF" : "#0F141E32")
    final readonly property color highlight: overrides.highlight ?? (dark ? "#26FFFFFF" : "#00FFFFFF")
    final readonly property color knob: overrides.knob ?? "#FFFFFF"
    final readonly property color textPrimary: overrides.textPrimary ?? (dark ? "#EDEFF3" : "#111318")
    final readonly property color textSecondary: overrides.textSecondary ?? (dark ? "#B0B6C2" : "#39404E")
    final readonly property color textTertiary: overrides.textTertiary ?? (dark ? "#9EA4B0" : "#4C5361")
    final readonly property color textDisabled: overrides.textDisabled ?? (dark ? "#5F6570" : "#9AA1AD")
    final readonly property color textOnAccent: overrides.textOnAccent ?? (dark ? "#0B0C0F" : "#FFFFFF")
    final readonly property color accentSubtle: overrides.accentSubtle ?? Qt.rgba(accent.r, accent.g, accent.b, 0.14)
    final readonly property color accentLine: overrides.accentLine ?? Qt.rgba(accent.r, accent.g, accent.b, 0.45)
    final readonly property color accentText: overrides.accentText ?? (dark ? accentTextDark : accentTextLight)
    final readonly property color accentGlow: overrides.accentGlow ?? Qt.rgba(accent.r, accent.g, accent.b, 0.55)
    final readonly property color scrim: overrides.scrim ?? (dark ? "#7A040508" : "#381C2030")
    final readonly property color canvasDim: overrides.canvasDim ?? "#59000000"
    final readonly property color videoBackdrop: overrides.videoBackdrop ?? "#000000"
    final readonly property color success: overrides.success ?? "#3DDC97"
    final readonly property color warning: overrides.warning ?? "#FFB020"
    final readonly property color danger: overrides.danger ?? "#FF5A5F"
    final readonly property color info: overrides.info ?? "#4C8DFF"
    final readonly property color successText: overrides.successText ?? (dark ? "#3DDC97" : "#12805C")
    final readonly property color warningText: overrides.warningText ?? (dark ? "#FFB020" : "#A15C00")
    final readonly property color dangerText: overrides.dangerText ?? (dark ? "#FF6B70" : "#C8323A")
    final readonly property color infoText: overrides.infoText ?? (dark ? "#6EA3FF" : "#2F6BD9")
    final readonly property color successSubtle: overrides.successSubtle ?? "#213DDC97"
    final readonly property color warningSubtle: overrides.warningSubtle ?? "#24FFB020"
    final readonly property color dangerSubtle: overrides.dangerSubtle ?? "#21FF5A5F"
    final readonly property color infoSubtle: overrides.infoSubtle ?? "#214C8DFF"
    final readonly property color dangerLine: overrides.dangerLine ?? "#29FF5A5F"
    final readonly property color warningLine: overrides.warningLine ?? "#1AFFB020"
    final readonly property color accentRing: overrides.accentRing ?? Qt.rgba(accent.r, accent.g, accent.b, 0.22)
    final readonly property color accentEdge: overrides.accentEdge ?? Qt.rgba(accent.r, accent.g, accent.b, 0.75)
    final readonly property color accentHalo: overrides.accentHalo ?? Qt.rgba(accent.r, accent.g, accent.b, 0.13)
    final readonly property color accentClear: overrides.accentClear ?? Qt.rgba(accent.r, accent.g, accent.b, 0)
    final readonly property color keyHintFill: overrides.keyHintFill ?? "#9E12141A"
    final readonly property color keyHintStroke: overrides.keyHintStroke ?? "#38FFFFFF"
    final readonly property color keyHintText: overrides.keyHintText ?? "#FFFFFF"
    final readonly property color keyHintRing: overrides.keyHintRing ?? "#47FFFFFF"
    final readonly property color keyHintRingFill: overrides.keyHintRingFill ?? "#0FFFFFFF"
    final readonly property color keyHintFace: overrides.keyHintFace ?? "#A812141A"
    final readonly property color keyHintEdge: overrides.keyHintEdge ?? "#4DFFFFFF"
    final readonly property color keyHintInk: overrides.keyHintInk ?? "#F2FFFFFF"
    final readonly property color keyHintHalo: overrides.keyHintHalo ?? "#73000000"
    final readonly property color keyHintBold: overrides.keyHintBold ?? "#E6FFFFFF"
    final readonly property color keyHintEcho: overrides.keyHintEcho ?? "#7AFFFFFF"
    final readonly property color keyHintRim: overrides.keyHintRim ?? "#6BFFFFFF"
    final readonly property color keyHintGhost: overrides.keyHintGhost ?? "#5912141A"
    final readonly property color keyHintBase: overrides.keyHintBase ?? "#4712141A"
    final readonly property color keyHintCell: overrides.keyHintCell ?? "#6B12141A"
    final readonly property color keyHintFaint: overrides.keyHintFaint ?? "#57FFFFFF"
    final readonly property color keyHintLink: overrides.keyHintLink ?? "#99FFFFFF"
    final readonly property color keyHintGleam: overrides.keyHintGleam ?? "#29FFFFFF"
    final readonly property color keyHintPupil: overrides.keyHintPupil ?? "#EB12141A"
    final readonly property color keyHintShade: overrides.keyHintShade ?? "#80000000"
    final readonly property color keyHintZone: overrides.keyHintZone ?? "#0AFFFFFF"
    final readonly property color keyHintAim: overrides.keyHintAim ?? Qt.rgba(accent.r, accent.g, accent.b, 0.07)
    final readonly property color grip: overrides.grip ?? "#59FFFFFF"
    final readonly property color bpCanvas: overrides.bpCanvas ?? (dark ? "#0D0F13" : "#EEF0F4")
    final readonly property color bpGrid: overrides.bpGrid ?? (dark ? "#0EFFFFFF" : "#14141E32")
    final readonly property color bpNode: overrides.bpNode ?? (dark ? "#F0191C24" : "#F5FFFFFF")
    final readonly property color bpNodeStroke: overrides.bpNodeStroke ?? (dark ? "#1AFFFFFF" : "#1A141E32")
    final readonly property color bpChip: overrides.bpChip ?? (dark ? "#47000000" : "#0E141E32")
    final readonly property color bpEventTint: overrides.bpEventTint ?? "#B8322C"
    final readonly property color bpEventInk: overrides.bpEventInk ?? "#FFFFFF"
    final readonly property color bpActionTint: overrides.bpActionTint ?? "#2F63C6"
    final readonly property color bpActionInk: overrides.bpActionInk ?? "#FFFFFF"
    final readonly property color bpWaitTint: overrides.bpWaitTint ?? "#B07A12"
    final readonly property color bpWaitInk: overrides.bpWaitInk ?? "#FFFFFF"
    final readonly property color bpVisionTint: overrides.bpVisionTint ?? "#1F8A57"
    final readonly property color bpVisionInk: overrides.bpVisionInk ?? "#FFFFFF"
    final readonly property color bpFlowTint: overrides.bpFlowTint ?? "#4D5563"
    final readonly property color bpFlowInk: overrides.bpFlowInk ?? "#FFFFFF"
    final readonly property color bpCustomTint: overrides.bpCustomTint ?? "#138A8A"
    final readonly property color bpCustomInk: overrides.bpCustomInk ?? "#FFFFFF"
    final readonly property color bpCodeTint: overrides.bpCodeTint ?? "#A83A86"
    final readonly property color bpCodeInk: overrides.bpCodeInk ?? "#FFFFFF"
    final readonly property color bpExec: overrides.bpExec ?? (dark ? "#E8EAEE" : "#5B6372")
    final readonly property color bpBool: overrides.bpBool ?? "#FF6B6B"
    final readonly property color bpNumber: overrides.bpNumber ?? "#5ED39A"
    final readonly property color bpText: overrides.bpText ?? "#F472B6"
    final readonly property color bpPoint: overrides.bpPoint ?? "#F5C84B"
    final readonly property color bpRegion: overrides.bpRegion ?? "#A78BFA"
    final readonly property color bpImage: overrides.bpImage ?? "#60A5FA"
    final readonly property color bpColor: overrides.bpColor ?? "#A3E635"
    final readonly property color bpComponent: overrides.bpComponent ?? "#FB923C"
    final readonly property color bpKey: overrides.bpKey ?? "#2DD4BF"
    final readonly property color bpDuration: overrides.bpDuration ?? "#7DD3FC"
    final readonly property color bpList: overrides.bpList ?? "#E879F9"
    final readonly property color bpAny: overrides.bpAny ?? "#9CA3AF"
    final readonly property color bpTransition: overrides.bpTransition ?? bpExec
    final readonly property color bpComment: overrides.bpComment ?? (dark ? "#08FFFFFF" : "#80FFFFFF")
    final readonly property color bpCommentStroke: overrides.bpCommentStroke ?? (dark ? "#29FFFFFF" : "#2E141E32")
    final readonly property color bpCommentBlue: overrides.bpCommentBlue ?? "#144C8DFF"
    final readonly property color bpCommentBlueStroke: overrides.bpCommentBlueStroke ?? "#804C8DFF"
    final readonly property color bpCommentGreen: overrides.bpCommentGreen ?? "#143DDC97"
    final readonly property color bpCommentGreenStroke: overrides.bpCommentGreenStroke ?? "#803DDC97"
    final readonly property color bpCommentAmber: overrides.bpCommentAmber ?? "#14FFB020"
    final readonly property color bpCommentAmberStroke: overrides.bpCommentAmberStroke ?? "#80FFB020"
    final readonly property color bpCommentRed: overrides.bpCommentRed ?? "#14FF5A5F"
    final readonly property color bpCommentRedStroke: overrides.bpCommentRedStroke ?? "#80FF5A5F"
    final readonly property color bpCommentPurple: overrides.bpCommentPurple ?? "#14A78BFA"
    final readonly property color bpCommentPurpleStroke: overrides.bpCommentPurpleStroke ?? "#80A78BFA"
    final readonly property color bpBubble: overrides.bpBubble ?? (dark ? "#E61E2028" : "#F0FBFCFD")
    final readonly property color bpBubbleStroke: overrides.bpBubbleStroke ?? (dark ? "#1AFFFFFF" : "#1F141E32")
    final readonly property color bpLabel: overrides.bpLabel ?? (dark ? "#E61E2028" : "#F0FBFCFD")
    final readonly property color bpLatent: overrides.bpLatent ?? "#7DD3FC"
}
