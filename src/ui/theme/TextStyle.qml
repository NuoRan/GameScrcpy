import QtQuick

QtObject {
    id: style

    property string family: "Segoe UI"
    final required property real size
    final property real lineHeight: 0
    final property int weight: Font.Normal
    final property real tracking: 0
    readonly property real points: style.size * 0.75
    readonly property font font: TypeFace.font(style.family, style.size, style.weight, style.tracking, false)
    readonly property font figures: TypeFace.font(style.family, style.size, style.weight, style.tracking, true)
    readonly property real natural: style.metrics.ascent + style.metrics.descent
    readonly property real above: style.lineHeight > 0 ? (style.lineHeight - Math.round(style.natural)) / 2 : 0
    readonly property real below: style.lineHeight > 0
                                  ? -style.above - Math.max(0, Math.ceil(style.metrics.height) - style.lineHeight) : 0
    readonly property FontMetrics metrics: FontMetrics {
        font: style.font
    }
}
