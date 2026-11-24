import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 400
    height: 240

    Component {
        id: rowMaker

        Item {
            width: 400
            height: 120
        }
    }

    Flickable {
        id: view

        anchors.fill: parent
        contentWidth: width
        contentHeight: column.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        Column {
            id: column

            width: view.width
            spacing: 0
        }
    }

    ScrollReveal {
        id: revealer

        view: view
        margin: 0
    }

    SignalSpy {
        id: finished

        target: revealer
        signalName: "finished"
    }

    TestCase {
        name: "ScrollReveal"
        when: windowShown

        property var rows: []

        function init() {
            failOnWarning(/.?/)
            finished.clear()
            for (const row of rows)
                row.destroy()
            rows = []
            view.contentY = 0
        }

        function addRow(): var {
            const row = rowMaker.createObject(column, { objectName: "row" })
            rows = rows.concat([row])
            return row
        }

        function slotOf(row: var): real {
            return row.mapToItem(view.contentItem, 0, 0).y
        }

        function test_R11_aRequestedItemEndsUpInsideTheView() {
            for (let index = 0; index < 6; ++index)
                addRow()
            tryVerify(() => view.contentHeight > view.height)
            const last = rows[5]
            revealer.request(last)
            tryVerify(() => finished.count === 1)
            compare(finished.signalArguments[0][0], true)
            const top = slotOf(last)
            verify(top >= view.contentY)
            verify(top + last.height <= view.contentY + view.height)
        }

        function test_R11_aRequestWaitsForTheRowToHaveAHeight() {
            for (let index = 0; index < 6; ++index)
                addRow()
            const late = addRow()
            late.height = 0
            tryVerify(() => view.contentHeight > view.height)
            revealer.request(late)
            compare(finished.count, 0)
            late.height = 120
            tryVerify(() => finished.count === 1)
            compare(finished.signalArguments[0][0], true)
            const top = slotOf(late)
            verify(top + late.height <= view.contentY + view.height)
        }

        function test_R11_aHiddenRowDropsTheRequest() {
            for (let index = 0; index < 6; ++index)
                addRow()
            tryVerify(() => view.contentHeight > view.height)
            const hidden = rows[4]
            revealer.request(hidden)
            hidden.visible = false
            tryVerify(() => finished.count === 1)
            compare(finished.signalArguments[0][0], false)
            compare(view.contentY, 0)
        }

        function test_R11_aRowThatNeedsNoScrollingLeavesTheViewAlone() {
            const only = addRow()
            tryVerify(() => view.contentHeight <= view.height)
            revealer.request(only)
            tryVerify(() => finished.count === 1)
            compare(finished.signalArguments[0][0], true)
            compare(view.contentY, 0)
        }

        function test_R11_aCancelledRequestReportsThatItDidNotReach() {
            for (let index = 0; index < 6; ++index)
                addRow()
            tryVerify(() => view.contentHeight > view.height)
            revealer.request(rows[3])
            revealer.cancel()
            compare(finished.count, 1)
            compare(finished.signalArguments[0][0], false)
            compare(view.contentY, 0)
        }
    }
}
