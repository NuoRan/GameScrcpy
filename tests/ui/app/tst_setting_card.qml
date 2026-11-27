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

    Component {
        id: cardWithTwoRows

        Source.SettingCard {
            width: root.width
            title: "Picture"

            Source.SettingRow {
                path: "test.row"
            }

            Source.SettingRow {
                path: "test.other"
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

        function test_R12_restoringACardRestoresItsChangedRowsAsOneStepThatCanBeUndone() {
            SettingsCatalog.restored = []
            SettingsCatalog.entries = ({
                "test.row": { title: "Row", description: "", defaultValue: 1 },
                "test.other": { title: "Other", description: "", defaultValue: 5 }
            })
            AppSettings.values = ({ "test.row": 2, "test.other": 5 })
            const card = cardWithTwoRows.createObject(root)
            wait(0)
            verify(card.restorable)
            const restore = findChild(card, "restoreGroup")
            verify(restore !== null)
            tryVerify(() => restore.visible)
            waitForItemPolished(restore)
            mouseClick(restore)
            compare(SettingsCatalog.restored.length, 1)
            compare(SettingsCatalog.restored[0].paths, ["test.row"])
            compare(SettingsCatalog.restored[0].title, "Picture")
            compare(AppSettings.values["test.row"], 2)
            card.destroy()
            SettingsCatalog.entries = ({})
            AppSettings.values = ({})
        }
    }
}
