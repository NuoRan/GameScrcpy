import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App

Item {
    id: root

    width: 1000
    height: 800

    Item {
        id: host

        width: 900
        height: 760
    }

    TestCase {
        name: "HelpHome"
        when: windowShown

        property var home: null

        function init() {
            failOnWarning(/.?/)
            HelpLibrary.query = ""
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/HelpHome.qml"))
            compare(component.status, Component.Ready, component.errorString())
            home = component.createObject(host, { width: host.width })
            verify(home !== null)
        }

        function cleanup() {
            HelpLibrary.query = ""
            home.destroy()
            home = null
        }

        function test_R12_typingInTheBigSearchKeepsTypingThere() {
            const search = findChild(home, "helpHomeSearch")
            home.focusSearch()
            verify(search.activeFocus)
            keyClick(Qt.Key_W)
            compare(HelpLibrary.query, "w")
            verify(home.searching)
            verify(search.visible)
            verify(search.activeFocus)
            keyClick(Qt.Key_I)
            compare(HelpLibrary.query, "wi")
            verify(!findChild(home, "helpHomeTitle").visible)
        }
    }
}
