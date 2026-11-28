import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App

Item {
    id: root

    width: 1100
    height: 800

    Item {
        id: host

        anchors.fill: parent
    }

    TestCase {
        name: "HelpPage"
        when: windowShown

        property var page: null

        function article(paragraphs) {
            const blocks = [{ kind: "heading", level: 2, anchor: "first", html: "First", text: "First" }]
            for (let i = 0; i < paragraphs; ++i)
                blocks.push({ kind: "paragraph", html: "Paragraph " + i })
            blocks.push({ kind: "heading", level: 2, anchor: "late", html: "Late", text: "Late" })
            for (let i = 0; i < paragraphs; ++i)
                blocks.push({ kind: "paragraph", html: "Closing paragraph " + i })
            return {
                slug: "guide",
                title: "Guide",
                layout: "guide",
                sections: [{ anchor: "first", title: "First" }, { anchor: "late", title: "Late" }],
                blocks: blocks
            }
        }

        function heading(anchor) {
            const blocks = findChild(page, "helpBlocks")
            return blocks === null ? null : blocks.find(anchor)
        }

        function scroller() {
            let at = findChild(page, "helpArticleView")
            while (at !== null && at.contentY === undefined)
                at = at.parent
            return at
        }

        function init() {
            failOnWarning(/.?/)
            HelpLibrary.query = ""
            HelpLibrary.contents = [{ kind: "group", label: "Guides" }, { kind: "article", slug: "guide", title: "Guide" }]
            HelpLibrary.articles = { guide: article(40) }
            HelpLibrary.reads.articles = 0
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/HelpPage.qml"))
            compare(component.status, Component.Ready, component.errorString())
            page = component.createObject(host, { width: host.width, height: host.height })
            verify(page !== null)
        }

        function cleanup() {
            page.destroy()
            page = null
            HelpLibrary.articles = ({})
            HelpLibrary.contents = []
        }

        function test_R12_returningToTheHelpPageKeepsTheArticleItBuilt() {
            page.open("guide")
            tryVerify(() => heading("first") !== null)
            const built = heading("first")
            const reads = HelpLibrary.reads.articles
            page.visible = false
            wait(0)
            page.visible = true
            wait(0)
            verify(heading("first") === built, "the article was built again after the page came back")
            compare(HelpLibrary.reads.articles, reads)
        }

        function test_R12_aTopicOpenedWhileHiddenIsShownAtItsSection() {
            page.visible = false
            page.open("guide#late")
            page.visible = true
            tryVerify(() => heading("late") !== null)
            const late = heading("late")
            tryVerify(() => {
                const y = late.mapToItem(page, 0, 0).y
                return y >= 0 && y < page.height / 2
            })
            compare(page.section, "late")
        }

        function test_R12_aSectionOfTheShownArticleOpenedWhileHiddenIsScrolledToOnReturn() {
            page.open("guide")
            tryVerify(() => heading("late") !== null)
            const late = heading("late")
            waitForRendering(page)
            page.visible = false
            page.open("guide#late")
            wait(0)
            page.visible = true
            tryVerify(() => {
                const y = late.mapToItem(page, 0, 0).y
                return y >= 0 && y < page.height / 2
            })
            compare(page.section, "late")
        }

        function test_R12_returningToTheHelpPageKeepsWhereTheReaderWas() {
            page.open("guide")
            tryVerify(() => heading("late") !== null)
            waitForRendering(page)
            const view = scroller()
            verify(view !== null)
            view.contentY = view.contentHeight - view.height
            const end = view.contentY
            verify(end > 0)
            page.visible = false
            wait(0)
            page.visible = true
            waitForRendering(page)
            compare(view.contentY, end)
        }
    }
}
