pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.App

Item {
    id: hintLayer

    property var keyHints: []
    property var liveControls: []
    property var aimingControls: []
    property var actionWheel: ({})
    property rect pictureRect
    property bool hintsAllowed: false
    property string profileKey
    readonly property bool hintsShown: hintsAllowed && keyHints.length > 0
                                       && AppSettings.values["keymap.hints"] !== false

    objectName: "gridHints"
    enabled: false

    KeyHintLayer {
        objectName: "gridKeyHints"
        anchors.fill: parent
        hints: hintLayer.keyHints
        live: hintLayer.liveControls
        aiming: hintLayer.aimingControls
        picture: hintLayer.pictureRect
        shown: hintLayer.hintsShown
        restingOpacity: AppSettings.values["keymap.hintOpacity"] / 100
        intro: AppSettings.values["keymap.hintIntro"] !== false
        introDuration: AppSettings.values["keymap.hintIntroMs"]
        introKey: hintLayer.profileKey
    }

    ActionWheelView {
        wheel: hintLayer.actionWheel
        picture: hintLayer.pictureRect
    }
}
