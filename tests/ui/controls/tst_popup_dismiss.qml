import QtQuick
import QtQuick.Templates as T
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: root

    width: 640
    height: 480

    property int openerClicks: 0
    property int belowClicks: 0
    property int innerHits: 0

    Button {
        id: opener

        x: 20
        y: 20
        text: "Open"
        onClicked: {
            ++root.openerClicks
            menu.popup(opener, 0, opener.height)
        }
    }

    Button {
        id: below

        x: 20
        y: 360
        text: "Below"
        onClicked: ++root.belowClicks
    }

    Menu {
        id: menu

        MenuItem {
            text: "One"
        }
        MenuItem {
            text: "Two"
        }
        Menu {
            id: more

            title: "More"

            MenuItem {
                text: "Inner"
                onTriggered: ++root.innerHits
            }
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

        Button {
            id: deep

            x: 10
            y: 10
            text: "Deep"
        }
    }

    Menu {
        id: deepMenu

        MenuItem {
            text: "Here"
        }
    }

    Select {
        id: select

        x: 20
        y: 240
        width: 160
        model: ["One", "Two", "Three", "Four"]
        onActivated: index => currentIndex = index
    }

    TextField {
        id: field

        x: 300
        y: 240
        width: 160
    }

    InfoButton {
        id: firstInfo

        x: 20
        y: 420
        title: "First"
        info: "The first explanation"
    }

    InfoButton {
        id: secondInfo

        x: 80
        y: 420
        title: "Second"
        info: "The second explanation"
    }

    TestCase {
        name: "PopupDismiss"
        when: windowShown

        property int originalWidth: 0

        function init() {
            failOnWarning(/.?/)
            root.openerClicks = 0
            root.belowClicks = 0
            root.innerHits = 0
            originalWidth = root.Window.window.width
        }

        function cleanup() {
            menu.close()
            deepMenu.close()
            select.popup.close()
            if (firstInfo.pinned)
                firstInfo.toggle()
            if (secondInfo.pinned)
                secondInfo.toggle()
            tryVerify(() => !menu.visible && !more.visible && !deepMenu.visible && !select.popup.visible
                      && !firstInfo.shown && !secondInfo.shown)
            scroller.contentY = 0
            select.currentIndex = 0
            root.Window.window.width = originalWidth
        }

        function openMenu() {
            mouseClick(opener)
            tryVerify(() => menu.opened)
            compare(root.openerClicks, 1)
        }

        function test_R12_aClickOnTheButtonThatOpenedAMenuOnlyClosesIt() {
            openMenu()
            mouseClick(opener)
            tryVerify(() => !menu.visible)
            compare(root.openerClicks, 1)
        }

        function test_R12_theClickThatClosesAMenuDoesNotReachWhatIsBelow() {
            openMenu()
            mouseClick(below)
            tryVerify(() => !menu.visible)
            compare(root.belowClicks, 0)
            mouseClick(below)
            compare(root.belowClicks, 1)
        }

        function test_R12_aClickRightAfterChoosingFromAMenuReachesWhatIsBelow() {
            openMenu()
            mouseClick(menu.itemAt(0))
            verify(menu.visible)
            mouseClick(below)
            compare(root.belowClicks, 1)
            tryVerify(() => !menu.visible)
        }

        function test_R12_aWheelOutsideAMenuClosesItWithoutScrollingBelow() {
            openMenu()
            mouseWheel(scroller, scroller.width / 2, scroller.height / 2, 0, -120)
            verify(!scroller.moving)
            compare(scroller.contentY, 0)
            tryVerify(() => !menu.visible)
        }

        function test_R12_aWheelInsideAMenuKeepsItOpen() {
            openMenu()
            mouseWheel(menu.contentItem, menu.contentItem.width / 2, Theme.size.menuItem / 2, 0, -120)
            verify(menu.visible)
        }

        function test_R12_aMenuClosesWhenTheWindowChangesSize() {
            openMenu()
            root.Window.window.width = originalWidth + 40
            tryVerify(() => !menu.visible)
        }

        function test_R12_aMenuClosesWhenItsButtonScrollsOutOfView() {
            deepMenu.popup(deep, 0, deep.height)
            tryVerify(() => deepMenu.opened)
            scroller.contentY = 20
            verify(deepMenu.visible)
            scroller.contentY = 400
            tryVerify(() => !deepMenu.visible)
        }

        function test_R12_aSubmenuOpensAndItsItemsWork() {
            openMenu()
            const moreItem = menu.itemAt(2)
            compare(moreItem.subMenu, more)
            verify(more.cascaded)
            mouseClick(moreItem)
            tryVerify(() => more.opened)
            mouseClick(more.itemAt(0))
            compare(root.innerHits, 1)
            tryVerify(() => !menu.visible && !more.visible)
        }

        function test_R12_aClickOutsideAnOpenSubmenuClosesBothWithoutReachingBelow() {
            openMenu()
            mouseClick(menu.itemAt(2))
            tryVerify(() => more.opened)
            mouseClick(below)
            tryVerify(() => !menu.visible && !more.visible)
            compare(root.belowClicks, 0)
        }

        function test_R12_aPressOnTheItemThatOpenedASubmenuKeepsTheSubmenuOpen() {
            openMenu()
            const moreItem = menu.itemAt(2)
            mouseClick(moreItem)
            tryVerify(() => more.opened)
            mousePress(moreItem)
            verify(more.opened)
            mouseRelease(moreItem)
            verify(more.opened)
            verify(menu.opened)
        }

        function openSelectByKeys() {
            select.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Space)
            tryVerify(() => select.popup.opened)
        }

        function test_R12_returnChoosesTheKeyboardRowAfterThePointerLeaves() {
            openSelectByKeys()
            keyClick(Qt.Key_Down)
            compare(select.highlighted, 1)
            const list = select.popup.contentItem
            const third = list.itemAtIndex(2)
            mouseMove(third, third.width / 2, third.height / 2)
            tryVerify(() => select.highlighted === 2)
            mouseMove(root, root.width - 4, root.height - 4)
            tryVerify(() => select.highlighted === 1)
            keyClick(Qt.Key_Return)
            compare(select.currentIndex, 1)
        }

        function test_R12_aSelectTellsAssistiveToolsWhetherItIsOpen() {
            verify(select.Accessible.expandable)
            verify(!select.Accessible.expanded)
            openSelectByKeys()
            verify(select.Accessible.expanded)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !select.popup.visible)
            verify(!select.Accessible.expanded)
        }

        function test_R12_aSelectClosesWhenFocusMovesAway() {
            openSelectByKeys()
            field.forceActiveFocus(Qt.TabFocusReason)
            tryVerify(() => !select.popup.visible)
        }

        function test_R12_clickingARowOfAnOpenSelectChoosesIt() {
            mouseClick(select)
            tryVerify(() => select.popup.opened)
            const third = select.popup.contentItem.itemAtIndex(2)
            mouseClick(third)
            compare(select.currentIndex, 2)
            tryVerify(() => !select.popup.visible)
        }

        function test_R12_pinningAnotherExplanationByKeyClosesTheFirst() {
            mouseClick(firstInfo)
            verify(firstInfo.pinned)
            secondInfo.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Return)
            verify(secondInfo.pinned)
            verify(!firstInfo.pinned)
            tryVerify(() => !firstInfo.shown)
        }

        function test_R12_theClickThatClosesAPinnedExplanationDoesNotPinAnother() {
            mouseClick(firstInfo)
            verify(firstInfo.pinned)
            mouseClick(secondInfo)
            tryVerify(() => !firstInfo.shown)
            verify(!secondInfo.pinned)
        }

        function test_R12_aClickOnAPinnedExplanationButtonClosesIt() {
            mouseClick(firstInfo)
            verify(firstInfo.pinned)
            mouseClick(firstInfo)
            tryVerify(() => !firstInfo.shown)
            verify(!firstInfo.pinned)
        }
    }
}
