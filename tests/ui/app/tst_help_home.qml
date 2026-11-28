import QtQuick
import QtTest
import GameScrcpy.Theme

Item {
    id: root

    property var home: null

    width: 900
    height: 900

    Component.onCompleted: {
        const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/HelpHome.qml"))
        root.home = component.createObject(root, {
            width: root.width,
            homeData: {
                guides: [
                    { slug: "space", title: "Space", summary: "A guide whose summary runs over two lines so the card is full",
                      icon: "info", tile: "slate", count: 5, minutes: 4 },
                    { slug: "faq", layout: "faq", title: "Questions", summary: "Short", icon: "info", tile: "slate",
                      count: 12, groups: 3 }
                ]
            }
        })
    }

    TestCase {
        name: "HelpHome"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            verify(root.home !== null)
        }

        function test_aGuideCardIsTallEnoughForItsArtAndItsText() {
            waitForRendering(root)
            const card = findChild(root.home, "helpGuideCard")
            verify(card !== null)
            const body = findChild(card, "guideBody")
            verify(body !== null)
            verify(body.y + body.height <= card.height,
                   "the card is " + card.height + " tall but its text ends at " + (body.y + body.height))
            compare(card.implicitHeight, body.y + body.implicitHeight)
        }
    }
}
