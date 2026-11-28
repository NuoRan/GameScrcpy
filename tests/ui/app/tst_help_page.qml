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
        name: "HelpPage"
        when: windowShown

        property Item page: null

        function init() {
            failOnWarning(/.?/)
            HelpLibrary.query = ""
            HelpLibrary.language = "en"
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/HelpPage.qml"))
            compare(component.status, Component.Ready, component.errorString())
            page = component.createObject(host, { width: host.width, height: host.height })
            verify(page !== null)
        }

        function cleanup() {
            HelpLibrary.query = ""
            HelpLibrary.language = "en"
            page.destroy()
            page = null
        }

        function test_R12_openingAnotherArticleWhileAnchorPendingKeepsPageQuiet() {
            page.open("a#k")
            verify(page.pendingTarget !== null)
            page.open("b")
            verify(page.pendingTarget === null)
            tryVerify(() => findChild(page, "helpTitle") !== null)
            compare(page.current, "b")
        }

        function test_R12_switchingLanguageWhileAnchorPendingKeepsPageQuiet() {
            page.open("a#k")
            verify(page.pendingTarget !== null)
            HelpLibrary.language = "xx"
            tryVerify(() => findChild(page, "helpHeading") !== null && page.pendingTarget === null)
            compare(page.current, "a")
        }

        function test_R12_leavingTabbedArticleKeepsTargetsUsable() {
            page.open("a")
            tryVerify(() => findChild(page, "helpTab") !== null)
            page.open("b")
            tryVerify(() => findChild(page, "helpTab") === null && findChild(page, "helpHeading") !== null)
            page.reveal("x")
            verify(page.pendingTarget === null)
        }

        function test_R12_tabsRememberSelectionAcrossArticleVisits() {
            page.open("a")
            tryVerify(() => findChild(page, "helpTab") !== null)
            page.reveal("x2")
            tryVerify(() => !findChild(page, "helpTab").selected)
            page.open("b")
            tryVerify(() => findChild(page, "helpTab") === null)
            page.open("a")
            tryVerify(() => findChild(page, "helpTab") !== null)
            verify(!findChild(page, "helpTab").selected)
        }
    }
}
