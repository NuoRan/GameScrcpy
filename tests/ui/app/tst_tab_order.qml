import QtQuick
import QtTest
import "../../../src/app/qml/TabOrder.js" as TabOrder

Item {
    id: root

    width: 400
    height: 400

    Component {
        id: leafMaker

        Item {
            activeFocusOnTab: true
        }
    }

    Component {
        id: holderMaker

        Item {
            default property alias content: inside.data

            Item {
                id: inside
            }
        }
    }

    TestCase {
        name: "TabOrder"

        function test_R10_theStopsOfATreeAreFoundFromTopToBottom() {
            const holder = holderMaker.createObject(root)
            const first = leafMaker.createObject(holder)
            const skipped = leafMaker.createObject(holder, { visible: false })
            const disabled = leafMaker.createObject(holder, { enabled: false })
            const inner = holderMaker.createObject(holder)
            const last = leafMaker.createObject(inner)
            compare(TabOrder.firstStop(holder), first)
            compare(TabOrder.lastStop(holder), last)
            compare(TabOrder.firstStop(skipped), null)
            compare(TabOrder.firstStop(disabled), null)
            holder.destroy()
        }

        function test_R10_linkingTwoStopsSetsBothDirections() {
            const before = leafMaker.createObject(root)
            const after = leafMaker.createObject(root)
            verify(before.KeyNavigation.tab === null || before.KeyNavigation.tab === undefined)
            TabOrder.link(before, after)
            compare(before.KeyNavigation.tab, after)
            compare(after.KeyNavigation.backtab, before)
            TabOrder.link(null, after)
            verify(after.KeyNavigation.backtab === null || after.KeyNavigation.backtab === undefined)
            before.destroy()
            after.destroy()
        }
    }
}
