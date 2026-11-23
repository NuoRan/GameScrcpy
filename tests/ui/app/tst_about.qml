import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 900
    height: 800

    Loader {
        id: loader

        width: parent.width
        height: parent.height
        source: "../../../src/app/qml/AboutPage.qml"
    }

    TestCase {
        name: "AboutPage"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            Commands.calls = []
        }

        function test_r10LinksToTheAuthorAndTheTerms() {
            const page = loader.item
            verify(page !== null)

            const author = findChild(page, "authorOnBilibili")
            verify(author !== null)
            compare(author.text, "Author on Bilibili")
            verify(author.visible)

            const terms = findChild(page, "termsOfUse")
            verify(terms !== null)
            compare(terms.text, "Terms of use")
            verify(terms.visible)

            mouseClick(terms)
            compare(Commands.calls.length, 1)
            compare(Commands.calls[0][0], "app.help")
            compare(Commands.calls[0][1], "disclaimer")
        }
    }
}
