import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App
import "../../../src/app/qml" as Real

Item {
    id: root

    width: 1200
    height: 700

    Item {
        id: slot

        x: 387
        y: 5
        width: Theme.size.searchMax
        height: Theme.size.searchHeight

        Real.GlobalSearchField {
            id: field

            anchors.fill: parent
        }
    }

    Real.CommandPalette {
        id: palette

        field: field
    }

    TestCase {
        name: "CommandPalette"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            palette.close()
            field.text = ""
            field.input.focus = false
            GlobalSearch.activated = []
            tryVerify(() => !palette.visible)
        }

        function typeQuery(text) {
            field.begin()
            tryVerify(() => palette.opened)
            for (const character of text)
                keyClick(character)
            compare(field.text, text)
            compare(GlobalSearch.count, 2)
        }

        function test_enterRunsTheChosenResultBeforeTheSearchIsCleared() {
            typeQuery("shot")
            keyClick(Qt.Key_Return)
            compare(GlobalSearch.activated.length, 1)
            compare(GlobalSearch.activated[0].row, 0)
            compare(GlobalSearch.activated[0].query, "shot")
            compare(field.text, "")
            tryVerify(() => !palette.visible)
        }

        function test_aClickedResultRunsWithItsQuery() {
            typeQuery("shot")
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Enter)
            compare(GlobalSearch.activated.length, 1)
            compare(GlobalSearch.activated[0].row, 1)
            compare(GlobalSearch.activated[0].query, "shot")
        }

        function test_theListSitsUnderTheFieldWhereverTheFieldIs() {
            slot.x = 120
            typeQuery("shot")
            const at = field.mapToItem(palette.parent, 0, field.height)
            compare(palette.x, Math.round(at.x) - Theme.size.menuPadding - Theme.size.stroke)
            compare(palette.y, Math.round(at.y) + Theme.space.xxs + Theme.size.stroke)
            slot.x = 387
            const moved = field.mapToItem(palette.parent, 0, field.height)
            compare(palette.x, Math.round(moved.x) - Theme.size.menuPadding - Theme.size.stroke)
        }

        function test_tabOnAResultWithoutChoicesKeepsTheSearchOpen() {
            typeQuery("shot")
            keyClick(Qt.Key_Tab)
            verify(field.searching)
            verify(palette.opened)
            compare(GlobalSearch.activated.length, 0)
        }

        function test_anEmptySearchOpensAndSaysWhatToType() {
            field.begin()
            tryVerify(() => palette.opened)
            compare(GlobalSearch.count, 0)
            verify(findChild(palette.contentItem, "searchEmpty").visible)
            compare(findChild(palette.contentItem, "searchEmpty").text,
                    "Type to search commands, settings, profiles, phones and help")
        }
    }
}
