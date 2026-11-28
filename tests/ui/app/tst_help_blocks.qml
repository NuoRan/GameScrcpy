import QtQuick
import QtTest

Item {
    id: root

    width: 600
    height: 400

    Item {
        id: host

        width: 560
        height: 360
    }

    TestCase {
        name: "HelpBlocks"
        when: windowShown

        property Item blocks: null

        function tabsBlock(first: string, second: string): var {
            return {
                kind: "tabs",
                tabs: [
                    { anchor: first, title: first, blocks: [] },
                    { anchor: second, title: second, blocks: [] }
                ]
            }
        }

        function chips(): var {
            const found = []
            const walk = item => {
                for (const child of item.children) {
                    if (child.objectName === "helpTab")
                        found.push(child)
                    walk(child)
                }
            }
            walk(blocks)
            return found
        }

        function init() {
            failOnWarning(/.?/)
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/HelpBlocks.qml"))
            compare(component.status, Component.Ready, component.errorString())
            blocks = component.createObject(host, { width: host.width })
            verify(blocks !== null)
        }

        function cleanup() {
            blocks.destroy()
            blocks = null
        }

        function test_R12_tabMemoryKeysTravelWithTheContent() {
            blocks.model = [tabsBlock("x", "x2")]
            blocks.memoryKey = "a"
            compare(chips().length, 2)
            blocks.target("x2")
            verify(chips()[1].selected)

            blocks.model = [tabsBlock("x", "y2")]
            blocks.memoryKey = "b"
            const seen = chips()
            verify(seen[0].selected)

            blocks.model = [tabsBlock("x", "x2")]
            blocks.memoryKey = "a"
            const back = chips()
            verify(back[1].selected)
        }
    }
}
