import QtQuick
import QtTest

Item {
    id: root

    width: 480
    height: 360

    Loader {
        id: loader

        source: "../../../src/app/qml/TourMenu.qml"
    }

    TestCase {
        name: "TourMenu"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            loader.item.extensionTours = []
        }

        function test_R10_listsEveryBuiltInTourInOrder() {
            const menu = loader.item
            verify(menu !== null)
            compare(menu.entries.map(entry => entry.key), ["setup", "devices", "mirror", "keymap", "logic", "profiles",
                                                           "tasks", "extensions", "settings", "assistant"])
            for (let i = 0; i < menu.entries.length; ++i)
                verify(menu.entries[i].name !== "")
            tryCompare(menu, "count", 10)
        }

        function test_R10_choosingATourReportsThatTour() {
            const menu = loader.item
            const played = []
            const note = key => played.push(key)
            menu.chosen.connect(note)
            menu.itemAt(3).triggered()
            compare(played, ["keymap"])
            menu.itemAt(0).triggered()
            compare(played, ["keymap", "setup"])
            menu.chosen.disconnect(note)
        }

        function test_R10_extensionToursComeAfterTheBuiltInOnes() {
            const menu = loader.item
            menu.extensionTours = [
                { key: "ext/example.deck/intro", title: "A first look", extensionName: "Deck" }
            ]
            compare(menu.entries.length, 11)
            compare(menu.entries[10].key, "ext/example.deck/intro")
            compare(menu.entries[10].name, "A first look")
            compare(menu.entries[10].note, "Deck")
            tryCompare(menu, "count", 11)
            compare(menu.itemAt(10).description, "Deck")
        }
    }
}
