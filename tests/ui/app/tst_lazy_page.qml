import QtQuick
import QtTest

Item {
    id: root

    width: 480
    height: 320

    Component {
        id: pageMaker

        Loader {
            width: root.width
            height: root.height
            source: "../../../src/app/qml/LazyPage.qml"
            onLoaded: item.page = madePage
        }
    }

    Component {
        id: madePage

        Rectangle {
            objectName: "lazyPageContent"
            color: "transparent"
        }
    }

    Component {
        id: spyMaker

        SignalSpy {}
    }

    TestCase {
        name: "LazyPage"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
        }

        function make() {
            const loader = pageMaker.createObject(root)
            wait(0)
            return loader.item
        }

        function test_R10_theCallbackRunsWithThePageItAskedFor() {
            const lazy = make()
            compare(lazy.ready, false)
            compare(lazy.item, null)
            const seen = []
            lazy.whenReady(item => seen.push(item))
            compare(lazy.ready, true)
            compare(seen.length, 1)
            compare(seen[0], lazy.item)
            compare(seen[0].objectName, "lazyPageContent")
            lazy.whenReady(item => seen.push(item))
            compare(seen.length, 2)
            compare(seen[1], seen[0])
            lazy.destroy()
        }

        function test_R10_thePageIsAnnouncedAsSoonAsItExists() {
            const lazy = make()
            const spy = spyMaker.createObject(root, { target: lazy, signalName: "itemReady" })
            lazy.ensure()
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], lazy.item)
            spy.destroy()
            lazy.destroy()
        }

        function test_R10_showingThePageMakesItWithoutBeingAsked() {
            const lazy = make()
            lazy.visible = false
            lazy.visible = true
            wait(0)
            compare(lazy.item !== null, true)
            compare(lazy.item.objectName, "lazyPageContent")
            lazy.destroy()
        }
    }
}
