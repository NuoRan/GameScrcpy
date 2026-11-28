import QtQuick
import QtTest
import GameScrcpy.Controls
import GameScrcpy.Theme

Item {
    id: root

    width: 800
    height: 600

    Toast {
        id: first

        text: "First"
        duration: 60000
    }

    Toast {
        id: second

        text: "Second"
        duration: 60000
    }

    TestCase {
        name: "ToastStack"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
        }

        function cleanup() {
            first.close()
            second.close()
            tryVerify(() => !first.visible && !second.visible)
        }

        function test_R12_twoToastsInOneWindowStackInsteadOfOverlapping() {
            first.open()
            tryVerify(() => first.opened)
            second.open()
            tryVerify(() => second.opened)
            verify(second.y + second.height <= first.y)
            first.close()
            tryVerify(() => !first.visible)
            tryCompare(second, "y", second.parent.height - second.height - Theme.space.xxl)
        }

        function test_R12_aToastShownAgainKeepsItsPlaceOnlyWhileItIsOpen() {
            second.open()
            tryVerify(() => second.opened)
            const alone = second.y
            first.open()
            tryVerify(() => first.opened)
            compare(second.y, alone)
            verify(first.y + first.height <= second.y)
        }
    }
}
