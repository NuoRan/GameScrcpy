import QtQuick
import QtQuick.Templates as T
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: root

    width: 640
    height: 480

    Item {
        id: holder

        x: 120
        y: 100
        width: 200
        height: 40
        transform: Scale {
            id: zoom

            origin.x: holder.width / 2
            origin.y: holder.height / 2
        }

        Item {
            id: anchorItem

            anchors.fill: parent
        }
    }

    Menu {
        id: menu

        MenuItem {
            text: "One"
        }
    }

    T.Popup {
        id: plain

        readonly property PopupFollower follower: PopupFollower {
            target: plain
        }

        y: anchorItem.height
        width: 120
        height: 80

        background: Rectangle {
            color: Theme.colors.bgElevated
        }
    }

    TestCase {
        name: "PopupFollower"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
        }

        function surfaceAt(popup: var): point {
            verify(popup.background.parent === popup.contentItem.parent)
            return popup.contentItem.parent.mapToItem(null, 0, 0)
        }

        function shrink(how: string) {
            if (how === "scale")
                holder.scale = 0.5
            else
                zoom.xScale = zoom.yScale = 0.5
        }

        function settle(how: string) {
            if (how === "scale")
                holder.scale = 1
            else
                zoom.xScale = zoom.yScale = 1
        }

        function cleanup() {
            menu.close()
            plain.close()
            tryVerify(() => !menu.visible && !plain.visible)
            holder.scale = 1
            zoom.xScale = zoom.yScale = 1
        }

        function test_R12_aMenuFollowsItsAnchorWhenAnAncestorScales_data() {
            return [{ tag: "scale", how: "scale" }, { tag: "transform", how: "transform" }]
        }

        function test_R12_aMenuFollowsItsAnchorWhenAnAncestorScales(data) {
            shrink(data.how)
            menu.popup(anchorItem, 0, anchorItem.height)
            tryVerify(() => menu.opened)
            const squeezed = anchorItem.mapToItem(null, 0, anchorItem.height)
            fuzzyCompare(surfaceAt(menu).x, squeezed.x, 0.5)
            settle(data.how)
            const expected = anchorItem.mapToItem(null, 0, anchorItem.height)
            verify(Math.abs(expected.x - squeezed.x) > 10)
            tryVerify(() => Math.abs(surfaceAt(menu).x - expected.x) < 0.5 && Math.abs(surfaceAt(menu).y - expected.y) < 0.5)
        }

        function test_R12_aPopupFollowsItsAnchorWhenAnAncestorScales_data() {
            return [{ tag: "scale", how: "scale" }, { tag: "transform", how: "transform" }]
        }

        function test_R12_aPopupFollowsItsAnchorWhenAnAncestorScales(data) {
            plain.parent = anchorItem
            shrink(data.how)
            plain.open()
            tryVerify(() => plain.opened)
            settle(data.how)
            const expected = anchorItem.mapToItem(null, 0, anchorItem.height)
            tryVerify(() => Math.abs(surfaceAt(plain).x - expected.x) < 0.5 && Math.abs(surfaceAt(plain).y - expected.y) < 0.5)
        }
    }
}
