import QtQuick
import QtTest
import GameScrcpy.Blueprint

Item {
    id: root

    width: 1280
    height: 800

    property var storedView: ({ x: 0, y: 0, zoom: 1 })

    BlueprintMock {
        id: mock
    }

    BlueprintCanvas {
        id: canvas

        anchors.fill: parent
        viewState: root.storedView
        check: mock.check
        catalog: mock.catalog
    }

    TestCase {
        name: "BlueprintPerformance"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
        }

        function test_aLargeGraphBuildsPansAndRestsIdle() {
            verify(ThreadCpu.usable())
            const small = mock.largeGraph(75, 100)
            const large = mock.largeGraph(300, 400)
            compare(small.nodes.length, 75)
            compare(large.nodes.length, 300)
            compare(large.wires.length, 400)

            const buildSmall = timeOf(() => canvas.graph = small)
            verify(buildSmall > 0)
            verify(findChild(canvas, "bpNode_n74") !== null)
            const panSmall = timeOf(() => pan(30))
            verify(panSmall > 0)
            const syncSmall = timeOf(() => canvas.graph = moved(small, 5))
            verify(syncSmall > 0)

            const buildLarge = timeOf(() => canvas.graph = large)
            verify(buildLarge > 0)
            verify(findChild(canvas, "bpNode_n299") !== null)
            verify(findChild(canvas, "bpWire_d114") !== null)
            const panLarge = timeOf(() => pan(120))
            verify(panLarge > 0)
            const movedLarge = moved(large, 20)
            const syncLarge = timeOf(() => canvas.graph = movedLarge)
            verify(syncLarge > 0)
            compare(findChild(canvas, "bpNode_n0").x, 16)

            const unchanged = timeOf(() => canvas.graph = JSON.parse(JSON.stringify(movedLarge)))
            verify(unchanged > 0)
            verify(!canvas.animating)

            const kept = findChild(canvas, "bpNode_n0")
            verify(kept !== null)
            compare(kept.x, 16)
            canvas.graph = JSON.parse(JSON.stringify(movedLarge))
            verify(findChild(canvas, "bpNode_n0") === kept)
            compare(kept.x, 16)
            canvas.graph = moved(movedLarge, 1)
            verify(findChild(canvas, "bpNode_n0") === kept)
            compare(kept.x, 32)
            verify(!canvas.animating)

            console.info("blueprint 75 nodes / 100 wires: build " + buildSmall + " ms, 30 view changes " + panSmall
                         + " ms, 5 moved nodes " + syncSmall + " ms")
            console.info("blueprint 300 nodes / 400 wires: build " + buildLarge + " ms, 120 view changes " + panLarge
                         + " ms, 20 moved nodes " + syncLarge + " ms, no change " + unchanged + " ms")

            verify(buildLarge < 6 * buildSmall)
            verify(panLarge < 5 * panSmall)
            verify(syncLarge < 6 * syncSmall)
            if (ThreadCpu.optimized) {
                verify(buildLarge < 30000)
                verify(panLarge < 2000)
                verify(syncLarge < 1100)
                verify(unchanged < 2400)
            }
        }

        function timeOf(work) {
            const started = ThreadCpu.microsNow()
            work()
            return (ThreadCpu.microsNow() - started) / 1000
        }

        function pan(steps) {
            for (let step = 0; step < steps; ++step)
                root.storedView = { x: step * 12, y: step * 6, zoom: 0.25 + step / 160 }
        }

        function moved(graph, count) {
            const next = JSON.parse(JSON.stringify(graph))
            for (let index = 0; index < count; ++index)
                next.nodes[index].x += 16
            return next
        }
    }
}