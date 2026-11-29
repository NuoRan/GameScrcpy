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
        }
    }

    TestCase {
        name: "TabOrder"

        function init() {
            failOnWarning(/.?/)
        }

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

        function test_R12_relinkingLeavesInnerStopsAlone() {
            const header = leafMaker.createObject(root)
            const holder = holderMaker.createObject(root)
            const first = leafMaker.createObject(holder)
            const inner = leafMaker.createObject(holder)
            const last = leafMaker.createObject(holder)
            const footer = holderMaker.createObject(root)
            const footerName = leafMaker.createObject(footer)

            let chained = TabOrder.chain(header, [holder], footer, [])
            compare(inner.KeyNavigation.tab, null)
            compare(inner.KeyNavigation.backtab, null)
            for (let round = 0; round < 4; ++round)
                chained = TabOrder.chain(header, [holder], footer, chained)
            compare(inner.KeyNavigation.tab, null)
            compare(inner.KeyNavigation.backtab, null)
            compare(header.KeyNavigation.tab, first)
            compare(last.KeyNavigation.tab, footerName)
            compare(footerName.KeyNavigation.backtab, last)

            holder.destroy()
            footer.destroy()
            header.destroy()
        }

        function test_R11_theChainFollowsTheCardsThatAreThereNow() {
            const header = leafMaker.createObject(root)
            const first = holderMaker.createObject(root)
            const firstName = leafMaker.createObject(first)
            const firstLast = leafMaker.createObject(first)
            const second = holderMaker.createObject(root)
            const secondName = leafMaker.createObject(second)
            const secondLast = leafMaker.createObject(second)
            const footer = holderMaker.createObject(root)
            const footerName = leafMaker.createObject(footer)

            let chained = TabOrder.chain(header, [first, second], footer, [])
            compare(header.KeyNavigation.tab, firstName)
            compare(firstLast.KeyNavigation.tab, secondName)
            compare(secondName.KeyNavigation.backtab, firstLast)
            compare(secondLast.KeyNavigation.tab, footerName)
            compare(footerName.KeyNavigation.backtab, secondLast)

            secondLast.visible = false
            const shownLast = leafMaker.createObject(second)
            chained = TabOrder.chain(header, [first, second], footer, chained)
            compare(header.KeyNavigation.tab, firstName)
            compare(firstLast.KeyNavigation.tab, secondName)
            compare(shownLast.KeyNavigation.tab, footerName)
            verify(secondLast.KeyNavigation.tab === null || secondLast.KeyNavigation.tab === undefined)

            chained = TabOrder.chain(header, [second], footer, chained)
            compare(header.KeyNavigation.tab, secondName)
            compare(shownLast.KeyNavigation.tab, footerName)
            verify(firstLast.KeyNavigation.tab === null || firstLast.KeyNavigation.tab === undefined)
            verify(firstName.KeyNavigation.backtab === null || firstName.KeyNavigation.backtab === undefined)

            first.destroy()
            second.destroy()
            footer.destroy()
            header.destroy()
        }
    }
}
