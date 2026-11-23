import QtQuick
import QtTest
import GameScrcpy.App
import "../../../src/app/qml" as Source

Item {
    id: root

    width: 700
    height: 900

    Component {
        id: bareCard

        Source.SettingCard {
            width: root.width
        }
    }

    Component {
        id: cardWithRow

        Source.SettingCard {
            width: root.width

            Source.SettingRow {
                path: "test.row"
            }
        }
    }

    TestCase {
        name: "SettingCard"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            SettingsCatalog.searching = false
            SettingsCatalog.hits = ({})
            SettingsCatalog.device = ""
        }

        function test_R10_aCardWithoutRowsIsNotShown() {
            const card = bareCard.createObject(root)
            wait(0)
            compare(card.visible, false)
            compare(card.matched, false)
            card.destroy()
        }

        function test_R10_aCardWithARowIsShown() {
            const card = cardWithRow.createObject(root)
            wait(0)
            compare(card.visible, true)
            compare(card.matched, true)
            card.destroy()
        }

        function test_R10_aCardSaysWhenItIsBuilt() {
            const card = bareCard.createObject(root)
            wait(0)
            card.custom = true
            card.built = false
            compare(card.visible, false)
            card.built = true
            compare(card.visible, true)
            card.custom = false
            compare(card.visible, false)
            card.destroy()
        }

        function test_R10_aSearchHidesTheRowsAndTheirCard() {
            const card = cardWithRow.createObject(root)
            wait(0)
            compare(card.visible, true)
            SettingsCatalog.searching = true
            compare(card.visible, false)
            SettingsCatalog.hits = ({ "test.row": true })
            tryVerify(() => card.visible)
            card.destroy()
        }
    }
}
