import QtQuick
import QtTest
import GameScrcpy.Theme

Item {
    id: root

    width: 700
    height: 900

    Component {
        id: faqMaker

        Loader {
            width: root.width
            height: root.height
            source: "../../../src/app/qml/HelpFaq.qml"
        }
    }

    readonly property var categories: [{
        title: "Before you start",
        questions: [
            { anchor: "one", title: "First question", blocks: [] },
            { anchor: "two", title: "Second question", blocks: [] }
        ]
    }]

    TestCase {
        name: "HelpFaq"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
        }

        function make(categories) {
            const loader = faqMaker.createObject(root)
            loader.item.categories = categories
            wait(0)
            return loader
        }

        function open(row) {
            mouseClick(row, row.width / 2, Theme.space.md)
        }

        function test_R10_aQuestionOpensFromTheOpenedMapAndClosesAgain() {
            const loader = make(root.categories)
            const faq = loader.item
            const row = findChild(faq, "helpQuestion")
            verify(row !== null)
            compare(row.open, false)
            open(row)
            compare(row.open, true)
            open(row)
            compare(row.open, false)
            loader.destroy()
        }

        function test_R10_newCategoriesStartWithEveryQuestionClosed() {
            const loader = make(root.categories)
            const row = findChild(loader.item, "helpQuestion")
            open(row)
            compare(row.open, true)
            loader.item.categories = [{
                title: "Later",
                questions: [{ anchor: "one", title: "First question", blocks: [] }]
            }]
            wait(0)
            const again = findChild(loader.item, "helpQuestion")
            verify(again !== null)
            compare(again.open, false)
            loader.destroy()
        }
    }
}
