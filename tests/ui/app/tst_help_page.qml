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

        function tabbed(language) {
            const xx = language === "xx"
            return {
                slug: "a",
                title: xx ? "Alfa XX" : "Article A",
                layout: "guide",
                sections: xx ? [{ anchor: "j", title: "J" }, { anchor: "x", title: "X" }]
                             : [{ anchor: "k", title: "K" }, { anchor: "x", title: "X" }],
                blocks: [{ kind: "heading", anchor: xx ? "j" : "k", html: xx ? "<h2>JJ tall</h2>" : "<h2>K</h2>", level: 2 },
                         { kind: "tabs", tabs: [
                              { anchor: "x", title: "X", blocks: [{ kind: "paragraph", html: xx ? "<p>xx one</p>" : "<p>one</p>" }] },
                              { anchor: "x2", title: "X2", blocks: [{ kind: "paragraph", html: xx ? "<p>xx two</p>" : "<p>two</p>" }] }
                          ] }]
            }
        }

        function plain() {
            return {
                slug: "b",
                title: "Article B",
                layout: "guide",
                sections: [{ anchor: "m", title: "M" }],
                blocks: [{ kind: "heading", anchor: "m", html: "<h2>M</h2>", level: 2 },
                         { kind: "paragraph", html: "<p>bee paragraph</p>" }]
            }
        }

        function view() {
            return findChild(page, "helpArticleView")
        }

        function heading(anchor) {
            const blocks = findChild(page, "helpBlocks")
            return blocks === null ? null : blocks.find(anchor)
        }

        function headerText(name) {
            const list = view()
            if (list === null || list.headerItem === null)
                return null
            return findChild(list.headerItem, name)
        }

        function nearTop(item) {
            if (item === null || item === undefined)
                return false
            const y = item.mapToItem(page, 0, 0).y
            return y >= 0 && y < page.height / 2
        }

        function init() {
            failOnWarning(/.?/)
            HelpLibrary.query = ""
            HelpLibrary.language = "en"
            HelpLibrary.contents = [{ kind: "group", label: "Guides" }, { kind: "article", slug: "guide", title: "Guide" }]
            HelpLibrary.directory = [{ kind: "group", label: "Guides" }, { kind: "article", slug: "guide", title: "Guide" }]
            HelpLibrary.articles = { guide: article(40), a: tabbed("en"), "a.xx": tabbed("xx"), b: plain() }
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
            HelpLibrary.directory = []
            HelpLibrary.language = "en"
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

        function test_R12_theBlockModelKeepsItsRowsWhileNoArticleIsShown() {
            page.open("guide")
            tryVerify(() => heading("first") !== null)
            const count = view().count
            verify(count > 1)
            page.open("")
            compare(page.current, "")
            compare(view().count, count)
        }

        function test_R12_theArticleLeavesThePageWhenTheLibraryDropsIt() {
            page.open("guide#late")
            tryVerify(() => nearTop(heading("late")))
            compare(page.section, "late")
            const count = view().count
            HelpLibrary.articles = ({ a: tabbed("en") })
            HelpLibrary.contents = [{ kind: "group", label: "Guides" }, { kind: "article", slug: "a", title: "Article A" }]
            HelpLibrary.directory = [{ kind: "group", label: "Guides" }, { kind: "article", slug: "a", title: "Article A" }]
            compare(page.current, "")
            compare(page.section, "")
            compare(page.pendingAnchor, "")
            verify(page.pendingTarget === null)
            verify(!view().visible)
            verify(findChild(page, "helpHomeView").visible)
            compare(view().count, count)
        }

        function test_R12_switchingLanguageKeepsTheSameArticle() {
            page.open("a")
            tryVerify(() => heading("k") !== null)
            HelpLibrary.language = "xx"
            HelpLibrary.contents = [{ kind: "group", label: "Guides" }, { kind: "article", slug: "a", title: "Article A" }]
            HelpLibrary.directory = [{ kind: "group", label: "Guides" }, { kind: "article", slug: "a", title: "Article A" }]
            compare(page.current, "a")
            verify(view().visible)
            tryVerify(() => heading("j") !== null)
        }

        function test_R12_aTopicOpenedWhileHiddenIsShownAtItsSection() {
            page.visible = false
            page.open("guide#late")
            page.visible = true
            tryVerify(() => nearTop(heading("late")))
            compare(page.section, "late")
        }

        function test_R12_aSectionOfTheShownArticleOpenedWhileHiddenIsScrolledToOnReturn() {
            page.open("guide")
            tryVerify(() => heading("first") !== null)
            waitForRendering(page)
            page.visible = false
            page.open("guide#late")
            wait(0)
            page.visible = true
            tryVerify(() => nearTop(heading("late")))
            compare(page.section, "late")
        }

        function test_R12_returningToTheHelpPageKeepsWhereTheReaderWas() {
            page.open("guide")
            tryVerify(() => heading("first") !== null)
            waitForRendering(page)
            const list = view()
            verify(list !== null)
            list.contentY = list.contentHeight - list.height
            const end = list.contentY
            verify(end > 0)
            page.visible = false
            wait(0)
            page.visible = true
            waitForRendering(page)
            compare(list.contentY, end)
        }

        function test_R12_openingAnotherArticleWhileAnchorPendingKeepsPageQuiet() {
            page.visible = false
            page.open("a#k")
            compare(page.pendingAnchor, "k")
            verify(page.pendingTarget === null)
            page.open("b")
            verify(page.pendingTarget === null)
            compare(page.pendingAnchor, "")
            page.visible = true
            tryVerify(() => headerText("helpTitle") !== null)
            compare(page.current, "b")
            compare(view().shown.slug, "b")
        }

        function test_R12_switchingLanguageWhileAnchorPendingKeepsPageQuiet() {
            page.visible = false
            page.open("a#k")
            compare(page.pendingAnchor, "k")
            HelpLibrary.language = "xx"
            verify(page.pendingTarget === null)
            page.visible = true
            tryVerify(() => heading("j") !== null)
            compare(page.current, "a")
            verify(page.section !== "k")
        }

        function test_R12_theColumnListsTheWholeLibraryWhileSearchListsOnlyTheHits() {
            HelpLibrary.directory = [{ kind: "group", label: "Guides" },
                                     { kind: "article", slug: "guide", title: "Guide" },
                                     { kind: "article", slug: "b", title: "Article B" }]
            HelpLibrary.contents = [{ kind: "group", label: "Guides" },
                                    { kind: "article", slug: "b", title: "Article B" }]
            const listed = page.nav.filter(entry => entry.kind === "article").map(entry => entry.slug)
            compare(listed.join(" "), "guide b")
            HelpLibrary.query = "bee"
            const hits = page.nav.filter(entry => entry.kind === "article").map(entry => entry.slug)
            compare(hits.join(" "), "b")
        }

        function test_R12_aLongArticleBuildsOnlyTheBlocksNearTheViewport() {
            HelpLibrary.articles = { guide: article(400), a: tabbed("en"), "a.xx": tabbed("xx"), b: plain() }
            page.open("guide")
            tryVerify(() => heading("first") !== null)
            waitForRendering(page)
            const list = view()
            compare(list.count, 802)
            let built = 0
            for (let index = 0; index < list.count; ++index) {
                if (list.itemAtIndex(index) !== null)
                    built += 1
            }
            verify(built > 0, "nothing was built")
            verify(built <= 60, "the article built " + built + " of 802 blocks")
            verify(list.itemAtIndex(200) === null, "a block two screens down was built")
        }

        function test_R12_aSectionBeyondTheViewportCanBeReachedFromTheDirectory() {
            HelpLibrary.articles = { guide: article(400), a: tabbed("en"), "a.xx": tabbed("xx"), b: plain() }
            page.open("guide")
            tryVerify(() => heading("first") !== null)
            waitForRendering(page)
            verify(page.nav.some(entry => entry.kind === "toc" && entry.anchor === "late"))
            page.reveal("late")
            tryVerify(() => nearTop(heading("late")))
            compare(page.section, "late")
        }

        function test_R12_aSearchHitBeyondTheViewportOpensAtItsSection() {
            HelpLibrary.articles = { guide: article(400), a: tabbed("en"), "a.xx": tabbed("xx"), b: plain() }
            HelpLibrary.query = "late"
            HelpLibrary.contents = [{ kind: "section", of: "guide", anchor: "late", title: "Late" }]
            const hit = page.nav.find(entry => entry.kind === "section")
            verify(hit !== undefined)
            page.open(hit.of + "#" + hit.anchor)
            tryVerify(() => nearTop(heading("late")))
            compare(page.section, "late")
        }
    }
}
