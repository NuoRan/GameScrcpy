import QtQuick

QtObject {
    property bool reduced: false

    readonly property int fast: reduced ? 0 : 120
    readonly property int base: reduced ? 0 : 200
    readonly property int snappy: reduced ? 0 : 240
    readonly property int medium: reduced ? 0 : 280
    readonly property int smooth: reduced ? 0 : 340
    readonly property int slow: reduced ? 0 : 400
    readonly property int bouncy: reduced ? 0 : 420
    readonly property int fadeIn: 120
    readonly property int backdropFrame: 33
    readonly property real backdropGrainPeriod: 61
    readonly property real overshoot: 1.25
    readonly property real springStrength: 4.5
    readonly property real springDamping: 0.32
    readonly property real dialogScale: reduced ? 1 : 0.94

    readonly property int hoverDelay: 500
    readonly property int infoDelay: 400
    readonly property int toastStay: 3000
    readonly property int undoStay: 6000
    readonly property int toolbarHideDelay: 2000
    readonly property int toolbarDwell: 2000
    readonly property int toolbarCooldown: 500
    readonly property int fullScreenHint: 2000
    readonly property int capsuleStay: 3000
    readonly property int volumeStay: 3000
    readonly property int scrollBarLinger: 700
    readonly property int pulse: 1000
    readonly property int hintIntro: 3000
    readonly property int tick: 1000
    readonly property int spin: 800

    readonly property real pressScale: reduced ? 1 : 0.96
    readonly property real hoverScale: reduced ? 1 : 1.06
    readonly property real enterScale: reduced ? 1 : 0.96
    readonly property real bubbleScale: reduced ? 1 : 0.2
    readonly property real pulseLow: 0.4
    readonly property int tourNudge: 320
    readonly property int guideStep: 2400
    readonly property int guideHold: 1400
    readonly property int tourRing: 1600

    readonly property list<real> standard: [0.2, 0.0, 0.0, 1.0, 1.0, 1.0]
    readonly property list<real> exit: [0.4, 0.0, 1.0, 1.0, 1.0, 1.0]
    readonly property list<real> spring: [0.34, 1.36, 0.64, 1.0, 1.0, 1.0]
    readonly property list<real> bouncyCurve: [0.34, 1.56, 0.64, 1.0, 1.0, 1.0]
}
