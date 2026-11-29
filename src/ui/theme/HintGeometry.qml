import QtQuick

QtObject {
    final readonly property real disc: 17
    final readonly property real discPad: 7
    final readonly property real tagPad: 6
    final readonly property real edge: 1
    final readonly property real graveDrop: 3.5

    final readonly property real rippleNear: 5.5
    final readonly property real rippleFar: 10
    final readonly property real rippleNearWidth: 1.3
    final readonly property real rippleFarWidth: 1.2

    final readonly property real holdEdge: 3

    final readonly property real track: 4.5
    final readonly property real trackWidth: 2.6
    final readonly property real trackSweep: 0.75

    final readonly property real ghostStep: 6
    final readonly property real ghostWidth: 1.2

    final readonly property real swipeDisc: 15
    final readonly property real swipeWidth: 1.7
    final readonly property var swipeDash: [4.5, 3.5]
    final readonly property real swipeArrow: 6
    final readonly property real swipeArrowWidth: 1.8
    final readonly property real chevronOpen: 140

    final readonly property real pinchCore: 16
    final readonly property real fingerX: 36
    final readonly property real fingerY: 20
    final readonly property real pinchFrom: 20.5
    final readonly property real pinchTo: 30
    final readonly property real pinchWidth: 1.6
    final readonly property real pinchArrow: 4.5
    final readonly property real fingerRadius: 5.5
    final readonly property real fingerWidth: 1.4
    final readonly property real fingerDot: 1.8
    final readonly property real discMouse: 1.2
    final readonly property real halfMouse: 0.8

    final readonly property real linkWidth: 1.3
    final readonly property var linkDash: [3, 3]
    final readonly property real placeRadius: 7.5
    final readonly property real placeWidth: 1.2
    final readonly property real pinRadius: 5
    final readonly property real pinDot: 3.6

    final readonly property real baseWidth: 1.3
    final readonly property real letterReach: 0.62
    final readonly property real letterRadius: 10
    final readonly property real stickArrowInset: 4.5
    final readonly property real stickArrow: 4
    final readonly property real stickArrowWidth: 1.8
    final readonly property real knob: 0.3
    final readonly property real gleamX: -0.07
    final readonly property real gleamY: -0.09
    final readonly property real gleam: 0.1
    final readonly property real walkMouse: 1.7
    final readonly property real capRadius: 14
    final readonly property real capInset: 4
    final readonly property real capRingWidth: 1

    final readonly property real dialInner: 0.64
    final readonly property real cellGap: 3
    final readonly property real cellWidth: 1
    final readonly property real dialCore: 16
    final readonly property real wheelInner: 22
    final readonly property real wheelBand: 18
    final readonly property real wheelDot: 2.6

    final readonly property real spin: 24
    final readonly property real spinGap: 8
    final readonly property real spinWidth: 1.7
    final readonly property real spinArrow: 4.5
    final readonly property var spinStarts: [20, 200]
    final readonly property real spinSweep: 120
    final readonly property real viewCore: 16
    final readonly property real zoneRadius: 10
    final readonly property real zoneWidth: 1.3
    final readonly property var zoneDash: [4, 4]

    final readonly property real eyeHalfWidth: 32
    final readonly property real eyeLift: 34
    final readonly property real eyeWidth: 1.6
    final readonly property real pupil: 12.5
    final readonly property real pupilWidth: 2

    final readonly property real cursorScale: 3
    final readonly property real cursorX: -14
    final readonly property real cursorY: -26
    final readonly property real cursorWidth: 1.5
    final readonly property var cursorPath: [[0, 0], [8.2, 7.6], [4.5, 8.1], [6.5, 12.3], [4.8, 13.1], [2.8, 8.9], [0, 11.4]]
    final readonly property real tagX: 2
    final readonly property real tagY: 6
    final readonly property real tagHeight: 20
    final readonly property real tagCorner: 6

    final readonly property real reach: 40
    final readonly property real reachWidth: 1.2
    final readonly property var reachDash: [4, 4]
    final readonly property real aimAngle: -40
    final readonly property real aimFrom: 20
    final readonly property real aimTo: 36
    final readonly property real aimTip: 37.5
    final readonly property real aimArrow: 5.5
    final readonly property real aimWidth: 2.2

    final readonly property real hexRadius: 19.5
    final readonly property real hexPad: 12

    final readonly property real mouseWidth: 10
    final readonly property real mouseHeight: 15
    final readonly property real mouseCorner: 5
    final readonly property real mouseEdge: 1.3
    final readonly property real mouseLine: 1.1
    final readonly property real mouseSplit: 6
    final readonly property real wheelWidth: 2.8
    final readonly property real wheelHeight: 4.2
    final readonly property real wheelTop: 1.7
    final readonly property real sideWidth: 1.8
    final readonly property real sideHeight: 3
    final readonly property real forwardTop: -3.5
    final readonly property real backTop: 0.5
    final readonly property real wheelReach: 2.5
    final readonly property real wheelArrow: 2.4

    final readonly property real thumbScale: 0.5
}
