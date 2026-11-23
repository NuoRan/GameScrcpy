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

    function rowWithTitle(item, title) {
        if (item.title === title)
            return item
        for (let index = 0; index < item.children.length; ++index) {
            const found = rowWithTitle(item.children[index], title)
            if (found !== null)
                return found
        }
        return null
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
            compare(author.Accessible.name, "Author on Bilibili")

            const terms = findChild(page, "termsOfUse")
            verify(terms !== null)
            compare(terms.text, "Terms of use")
            verify(terms.visible)
            compare(terms.Accessible.name, "Terms of use")

            mouseClick(terms)
            compare(Commands.calls.length, 1)
            compare(Commands.calls[0][0], "app.help")
            compare(Commands.calls[0][1], "disclaimer")
        }

        function test_R10_everyRowReadsItsNameAndRole() {
            const page = loader.item
            verify(page !== null)

            const heading = findChild(page, "aboutTitle")
            verify(heading !== null)
            compare(heading.Accessible.role, Accessible.Heading)
            compare(heading.Accessible.name, "GameScrcpy")

            const version = findChild(page, "version")
            verify(version !== null)
            compare(version.Accessible.role, Accessible.StaticText)
            compare(version.Accessible.name, "Version 2.0.0 · 992648d6")

            const build = findChild(page, "build")
            verify(build !== null)
            compare(build.Accessible.role, Accessible.StaticText)
            compare(build.Accessible.name, "Build Debug · MSVC 19.44 · Qt 6.10.1")

            const intro = findChild(page, "aboutIntro")
            verify(intro !== null)
            compare(intro.Accessible.role, Accessible.StaticText)
            verify(intro.Accessible.name.startsWith("Android mirroring"))

            const license = root.rowWithTitle(page, "Qt")
            verify(license !== null)
            compare(license.Accessible.role, Accessible.Grouping)
            compare(license.Accessible.name, "Qt")
        }
    }
}
