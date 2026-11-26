import QtQuick

QtObject {
    property bool reduced: false

    readonly property int fast: reduced ? 0 : 120
    readonly property int base: reduced ? 0 : 200
    readonly property int medium: reduced ? 0 : 280
    readonly property int slow: reduced ? 0 : 400
    readonly property int fade: 160
    readonly property int ambientFade: reduced ? 0 : 600

    readonly property int pulse: 1000
    readonly property real pulseLow: 0.35
    readonly property int tick: 1000
    readonly property int tourRing: 1600
    readonly property int tourNudge: 320

    readonly property int tooltipDelay: 500
    readonly property int toastStay: 3000
    readonly property int undoStay: 6000
    readonly property int toolbarHideDelay: 2000
    readonly property int toolbarDwell: 400
    readonly property int toolbarCooldown: 500
    readonly property int capsuleStay: 3000
    readonly property int infoDelay: 400
    readonly property int scrollBarLinger: 700
    readonly property int hintIntro: 3000
    readonly property int guideStep: 5200
    readonly property int guideHold: 1400
    readonly property real enterScale: 0.98
    readonly property real popScale: 0.6
    readonly property real hoverScale: 1.06

    readonly property int snappy: reduced ? 0 : 240
    readonly property int smooth: reduced ? 0 : 340
    readonly property int bouncy: reduced ? 0 : 420
    readonly property real overshoot: 1.25
    readonly property real springStrength: 4.5
    readonly property real springDamping: 0.32
    readonly property real springSnapStrength: 6.0
    readonly property real springSnapDamping: 0.62
    readonly property int stagger: reduced ? 0 : 30
    readonly property int staggerCap: 6
    readonly property int riseDistance: reduced ? 0 : 8
    readonly property int lift: reduced ? 0 : 2
    readonly property real pressScale: reduced ? 1 : 0.97
    readonly property real dialogScale: reduced ? 1 : 0.95
    readonly property int breathe: 2400

    readonly property list<real> standard: [0.2, 0.0, 0.0, 1.0, 1.0, 1.0]
    readonly property list<real> emphasized: [0.05, 0.7, 0.1, 1.0, 1.0, 1.0]
    readonly property list<real> exit: [0.3, 0.0, 1.0, 1.0, 1.0, 1.0]
    readonly property list<real> snappyCurve: [0.22, 1.0, 0.36, 1.0, 1.0, 1.0]
}
