import QtQuick

QtObject {
    id: style

    property string family: "Segoe UI"
    final required property real size
    final property real lineHeight: 0
    final property int weight: Font.Normal
    final property real tracking: 0
    readonly property real points: style.size * 0.75
    readonly property font font: Qt.font({ family: style.family, pointSize: style.points, weight: style.weight,
                                           letterSpacing: style.tracking, kerning: true })
    readonly property font figures: Qt.font({ family: style.family, pointSize: style.points, weight: style.weight,
                                              letterSpacing: style.tracking, kerning: true,
                                              features: { "tnum": 1 } })
}
