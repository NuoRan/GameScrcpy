import QtQuick

QtObject {
    id: style

    property string family: "Segoe UI"
    final required property real size
    final property real lineHeight: 0
    final property int weight: Font.Normal
    final property real tracking: 0
    readonly property real points: style.size * 0.75
    readonly property font font: style.made(false)
    readonly property font figures: style.made(true)

    function made(tabular: bool): font {
        const shaped = tabular ? Qt.font({ family: style.family, weight: style.weight, kerning: true,
                                           features: { "tnum": 1 } })
                               : Qt.font({ family: style.family, weight: style.weight, kerning: true })
        shaped.pointSize = style.points
        shaped.letterSpacing = style.tracking
        shaped.hintingPreference = Font.PreferNoHinting
        shaped.variableAxes = { "wght": style.weight }
        return shaped
    }
}
