import QtQuick
import QtQuick.Templates as T
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: root

    width: 640
    height: 480

    property int areaPresses: 0
    property int areaRightPresses: 0
    property int areaDoubles: 0
    property int tapPresses: 0
    property int tapTaps: 0
    property int openerClicks: 0
    property int anchorPresses: 0
    property int overlayPresses: 0
    property int overlayReleases: 0
    property int spillPresses: 0
    property T.Popup opened: fading

    T.Overlay.onPressed: ++root.overlayPresses
    T.Overlay.onReleased: ++root.overlayReleases

    component Temporary: T.Popup {
        id: popup

        readonly property PopupFollower follower: PopupFollower {
            target: popup
            dismissible: true
            pressOutside: PopupFollower.Closes
        }

        x: 20
        y: 80
        width: 160
        height: 120
        modal: !follower.passesInput
        dim: false
        closePolicy: T.Popup.CloseOnEscape

        background: Rectangle {
            color: Theme.colors.bgElevated
        }
    }

    Button {
        id: opener

        x: 20
        y: 20
        text: "Open"
        onClicked: {
            ++root.openerClicks
            root.opened.open()
        }
    }

    Flickable {
        id: scroller

        x: 300
        y: 20
        width: 200
        height: 120
        clip: true
        contentHeight: 900

        Item {
            width: scroller.width
            height: scroller.contentHeight
        }
    }

    MouseArea {
        id: below

        x: 300
        y: 260
        width: 200
        height: 120
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: mouse => {
            if (mouse.button === Qt.RightButton)
                ++root.areaRightPresses
            else
                ++root.areaPresses
        }
        onDoubleClicked: ++root.areaDoubles
    }

    Item {
        id: tapZone

        x: 20
        y: 260
        width: 200
        height: 120

        TapHandler {
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onPressedChanged: {
                if (pressed)
                    ++root.tapPresses
            }
            onTapped: ++root.tapTaps
        }
    }

    Temporary {
        id: fading

        exit: Transition {
            NumberAnimation {
                property: "opacity"
                to: 0
                duration: 400
            }
        }
    }

    Temporary {
        id: instant
    }

    Temporary {
        id: spilling

        padding: 0

        contentItem: Item {
            MouseArea {
                id: spillArea

                x: 170
                y: 10
                width: 60
                height: 30
                onPressed: ++root.spillPresses
            }

            Rectangle {
                id: spillDecoration

                x: 0
                y: 130
                width: 80
                height: 30
                color: Theme.colors.bgElevated
            }
        }
    }

    T.Popup {
        id: loose

        readonly property PopupFollower follower: PopupFollower {
            target: loose
            dismissible: true
            pressOutside: PopupFollower.Closes
        }

        x: 20
        y: 80
        width: 160
        height: 120
        closePolicy: T.Popup.CloseOnEscape

        background: Rectangle {
            color: Theme.colors.bgElevated
        }
    }

    MouseArea {
        id: tipAnchor

        x: 240
        y: 200
        width: 40
        height: 40
        onPressed: ++root.anchorPresses
    }

    T.Popup {
        id: tip

        readonly property PopupFollower follower: PopupFollower {
            target: tip
            dismissible: true
            pressOutside: PopupFollower.ClosesOutsideParent
        }

        parent: tipAnchor
        x: -220
        y: -120
        width: 160
        height: 60
        dim: false
        closePolicy: T.Popup.CloseOnEscape

        background: Rectangle {
            color: Theme.colors.bgElevated
        }
    }

    T.Popup {
        id: stern

        x: 200
        y: 160
        z: 1
        width: 80
        height: 60
        modal: true
        dim: false
        closePolicy: T.Popup.CloseOnEscape

        background: Rectangle {
            color: Theme.colors.bgElevated
        }
    }

    T.Popup {
        id: notice

        x: 520
        y: 400
        z: 1
        width: 100
        height: 40
        closePolicy: T.Popup.NoAutoClose

        background: Rectangle {
            color: Theme.colors.bgElevated
        }
    }

    Menu {
        id: menu

        x: 20
        y: 80

        Menu {
            id: subMenu

            title: "More"

            MenuItem {
                text: "Deep"
            }
        }

        MenuItem {
            text: "Plain"
        }
    }

    TestCase {
        name: "PopupInput"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            root.areaPresses = 0
            root.areaRightPresses = 0
            root.areaDoubles = 0
            root.tapPresses = 0
            root.tapTaps = 0
            root.openerClicks = 0
            root.anchorPresses = 0
            root.spillPresses = 0
            root.opened = fading
        }

        function cleanup() {
            for (const popup of [fading, instant, spilling, loose, tip, stern, notice, subMenu, menu])
                popup.close()
            tryVerify(() => [fading, instant, spilling, loose, tip, stern, notice, subMenu, menu].every(popup => !popup.visible))
            scroller.contentY = 0
        }

        function show(popup) {
            popup.open()
            tryVerify(() => popup.opened)
            verify(!popup.follower.passesInput)
        }

        function startClosing() {
            show(fading)
            fading.close()
            verify(fading.visible)
            verify(!fading.opened)
        }

        function both_data() {
            return [
                { tag: "with an exit transition", popup: fading },
                { tag: "without an exit transition", popup: instant }
            ]
        }

        function test_R12_theClickThatClosesDoesNotReachBelow_data() {
            return [
                { tag: "left, with an exit transition", popup: fading, button: Qt.LeftButton },
                { tag: "left, without an exit transition", popup: instant, button: Qt.LeftButton },
                { tag: "right, with an exit transition", popup: fading, button: Qt.RightButton },
                { tag: "right, without an exit transition", popup: instant, button: Qt.RightButton }
            ]
        }

        function test_R12_theClickThatClosesDoesNotReachBelow(data) {
            show(data.popup)
            mouseClick(below, 20, 20, data.button)
            tryVerify(() => !data.popup.visible)
            compare(root.areaPresses, 0)
            compare(root.areaRightPresses, 0)
            show(data.popup)
            mouseClick(tapZone, 20, 20, data.button)
            tryVerify(() => !data.popup.visible)
            compare(root.tapPresses, 0)
            compare(root.tapTaps, 0)
        }

        function test_R12_whileClosingTheNextLeftClickReachesBelow() {
            startClosing()
            mouseClick(below, 20, 20, Qt.LeftButton)
            compare(root.areaPresses, 1)
            verify(fading.follower.passesInput)
            verify(!fading.modal)
            mouseClick(tapZone, 20, 20, Qt.LeftButton)
            compare(root.tapTaps, 1)
        }

        function test_R12_whileClosingTheNextRightClickReachesBelow() {
            startClosing()
            mouseClick(below, 20, 20, Qt.RightButton)
            compare(root.areaRightPresses, 1)
        }

        function test_R12_whileClosingTheNextDoubleClickReachesBelow() {
            startClosing()
            mouseDoubleClickSequence(below, 20, 20, Qt.LeftButton)
            compare(root.areaDoubles, 1)
        }

        function test_R12_whileClosingTheNextWheelScrollsBelow() {
            startClosing()
            mouseWheel(scroller, scroller.width / 2, scroller.height / 2, 0, -120)
            tryVerify(() => scroller.contentY > 0)
            verify(fading.follower.passesInput)
        }

        function test_R12_aClickOnTheOpenerOnlyClosesThePopup_data() {
            return both_data()
        }

        function test_R12_aClickOnTheOpenerOnlyClosesThePopup(data) {
            root.opened = data.popup
            mouseClick(opener)
            tryVerify(() => data.popup.opened)
            compare(root.openerClicks, 1)
            mouseClick(opener)
            tryVerify(() => !data.popup.visible)
            compare(root.openerClicks, 1)
        }

        function test_R12_aWheelOutsideOnlyClosesThePopup_data() {
            return both_data()
        }

        function test_R12_aWheelOutsideOnlyClosesThePopup(data) {
            show(data.popup)
            mouseWheel(scroller, scroller.width / 2, scroller.height / 2, 0, -120)
            verify(!scroller.moving)
            compare(scroller.contentY, 0)
            tryVerify(() => !data.popup.visible)
        }

        function test_R12_aWheelInsideKeepsThePopupOpen() {
            show(fading)
            mouseWheel(fading.contentItem, 10, 10, 0, -120)
            verify(fading.opened)
        }

        function test_R12_aWheelOutsideANonModalPopupScrollsBelowAndKeepsItOpen() {
            show(loose)
            mouseWheel(scroller, scroller.width / 2, scroller.height / 2, 0, -120)
            tryVerify(() => scroller.contentY > 0)
            verify(loose.opened)
        }

        function test_R12_reopeningWhileClosingHoldsInputAgain() {
            startClosing()
            mouseClick(below, 20, 20, Qt.LeftButton)
            compare(root.areaPresses, 1)
            verify(fading.follower.passesInput)
            fading.open()
            verify(!fading.follower.passesInput)
            verify(fading.modal)
            tryVerify(() => fading.opened)
            mouseClick(below, 20, 20, Qt.LeftButton)
            tryVerify(() => !fading.visible)
            compare(root.areaPresses, 1)
        }

        function test_R12_aRightClickOutsideClosesAfterAClickPassedThroughAClosingPopup() {
            startClosing()
            mouseClick(below, 20, 20, Qt.LeftButton)
            compare(root.areaPresses, 1)
            tryVerify(() => !fading.visible)
            show(fading)
            mouseClick(below, 20, 20, Qt.RightButton)
            tryVerify(() => !fading.visible)
            compare(root.areaRightPresses, 0)
        }

        function test_R12_aRightClickOutsideClosesAfterANonModalPopupClosed() {
            show(loose)
            mouseClick(below, 20, 20, Qt.LeftButton)
            tryVerify(() => !loose.visible)
            compare(root.areaPresses, 1)
            show(instant)
            mouseClick(below, 20, 20, Qt.RightButton)
            tryVerify(() => !instant.visible)
            compare(root.areaRightPresses, 0)
        }

        function test_R12_aRightClickOutsideClosesANonModalPopupEveryTime() {
            show(loose)
            mouseClick(below, 20, 20, Qt.RightButton)
            tryVerify(() => !loose.visible)
            compare(root.areaRightPresses, 1)
            show(loose)
            mouseClick(below, 20, 20, Qt.RightButton)
            tryVerify(() => !loose.visible)
            compare(root.areaRightPresses, 2)
        }

        function test_R12_aModalPopupAboveKeepsTheOneBelowOpen() {
            show(instant)
            stern.open()
            tryVerify(() => stern.opened)
            mouseClick(below, 20, 20, Qt.LeftButton)
            verify(stern.opened)
            verify(instant.opened)
            compare(root.areaPresses, 0)
        }

        function test_R12_aNonModalPopupAboveLetsTheOneBelowClose() {
            show(instant)
            notice.open()
            tryVerify(() => notice.opened)
            mouseClick(below, 20, 20, Qt.LeftButton)
            tryVerify(() => !instant.visible)
            verify(notice.opened)
            compare(root.areaPresses, 0)
        }

        function test_R12_aClickOutsideAMenuAndItsSubmenuClosesBoth() {
            menu.open()
            tryVerify(() => menu.opened)
            mouseClick(menu.itemAt(0))
            tryVerify(() => subMenu.opened)
            mouseClick(below, 20, 20, Qt.LeftButton)
            tryVerify(() => !menu.visible && !subMenu.visible)
            compare(root.areaPresses, 0)
        }

        function test_R12_aPressOnTheParentKeepsAnOutsideParentPopupOpen() {
            tip.open()
            tryVerify(() => tip.opened)
            mouseClick(tipAnchor)
            compare(root.anchorPresses, 1)
            verify(tip.opened)
            mouseClick(below, 20, 20, Qt.LeftButton)
            tryVerify(() => !tip.visible)
            compare(root.areaPresses, 1)
        }

        function test_R12_aTouchOutsideClosesAndDoesNotReachBelow_data() {
            return both_data()
        }

        function test_R12_aTouchOutsideClosesAndDoesNotReachBelow(data) {
            show(data.popup)
            touchEvent(below).press(0, below, 20, 20).commit()
            touchEvent(below).release(0, below, 20, 20).commit()
            tryVerify(() => !data.popup.visible)
            compare(root.areaPresses, 0)
            show(data.popup)
            touchEvent(tapZone).press(0, tapZone, 20, 20).commit()
            touchEvent(tapZone).release(0, tapZone, 20, 20).commit()
            tryVerify(() => !data.popup.visible)
            compare(root.tapPresses, 0)
            compare(root.tapTaps, 0)
        }

        function test_R12_theClickThatClosesReachesNothingBelowAsAWhole() {
            show(fading)
            root.overlayPresses = 0
            root.overlayReleases = 0
            mouseClick(below, 20, 20, Qt.LeftButton)
            verify(fading.visible)
            compare(root.overlayReleases, root.overlayPresses)
        }

        function test_R12_aPressOnContentSpillingOutOfThePopupKeepsItOpen() {
            show(spilling)
            mouseClick(spillArea, 10, 10, Qt.LeftButton)
            compare(root.spillPresses, 1)
            verify(spilling.opened)
        }

        function test_R12_aTouchOnContentSpillingOutOfThePopupKeepsItOpen() {
            show(spilling)
            touchEvent(spillArea).press(0, spillArea, 10, 10).commit()
            touchEvent(spillArea).release(0, spillArea, 10, 10).commit()
            compare(root.spillPresses, 1)
            verify(spilling.opened)
        }

        function test_R12_aWheelOnContentSpillingOutOfThePopupKeepsItOpen() {
            show(spilling)
            mouseWheel(spillDecoration, 10, 10, 0, -120)
            verify(spilling.opened)
        }

        function test_R12_aPressThatSpillingContentDoesNotTakeClosesThePopup() {
            show(spilling)
            mouseClick(spillArea, 10, 10, Qt.RightButton)
            tryVerify(() => !spilling.visible)
            compare(root.spillPresses, 0)
            show(spilling)
            mouseClick(spillDecoration, 10, 10, Qt.LeftButton)
            tryVerify(() => !spilling.visible)
        }
    }
}
