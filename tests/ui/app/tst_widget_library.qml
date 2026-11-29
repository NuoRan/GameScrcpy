import QtQuick
import QtTest
import GameScrcpy.Theme

Item {
    id: root

    width: 700
    height: 640

    readonly property real wideWindowWidth: 700
    readonly property real narrowWindowWidth: 288

    property real windowWidth: root.wideWindowWidth
    property var component: null
    property var panel: null

    Component.onCompleted: root.component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/WidgetLibrary.qml"))

    TestCase {
        name: "WidgetLibrary"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            compare(root.component.status, Component.Ready, root.component.errorString())
            root.windowWidth = root.wideWindowWidth
            root.panel = root.component.createObject(root, {
                x: 0,
                y: Theme.space.x4,
                windowWidth: root.windowWidth,
                wantedLeft: 200,
                most: root.height - Theme.space.x4 - Theme.space.lg,
                catalog: [
                    { key: "back", group: "phone", icon: "back", text: "Back" },
                    { key: "home", group: "phone", icon: "home", text: "Home" },
                    { key: "camera", group: "picture", icon: "camera", text: "Screenshot" },
                    { key: "record", group: "picture", icon: "record", text: "Start recording" },
                    { key: "layers", group: "tools", icon: "layers", text: "Show touches" },
                    { key: "bot", group: "tools", icon: "bot", text: "Run a script" },
                    { key: "house", group: "extensions", icon: "house", text: "Extension panel" },
                    { key: "cards", group: "extensions", icon: "cards", text: "Task library" },
                    { key: "search", group: "extensions", icon: "search", text: "Find on the phone" }
                ],
                groups: [
                    { key: "phone", text: "Phone" },
                    { key: "picture", text: "Picture" },
                    { key: "tools", text: "Tools" },
                    { key: "extensions", text: "Extensions" }
                ],
                chosen: ["back", "home", "camera"],
                tucked: ["cards"],
                fixedKeys: [],
                pinned: false,
                capsuleMode: "auto"
            })
            verify(root.panel !== null)
            place()
        }

        function cleanup() {
            if (root.panel === null)
                return
            root.panel.close()
            tryVerify(() => !root.panel.visible)
            root.panel.destroy()
            root.panel = null
        }

        function place() {
            root.panel.windowWidth = root.windowWidth
            root.panel.x = root.panel.placedLeft
        }

        function collect(item, name, found) {
            if (item.objectName === name)
                found.push(item)
            for (let index = 0; index < item.children.length; ++index)
                collect(item.children[index], name, found)
            return found
        }

        function all(name) {
            return collect(root.panel.contentItem, name, [])
        }

        function one(name) {
            const found = all(name)
            compare(found.length, 1)
            return found[0]
        }

        function rect(item, ancestor) {
            const at = item.mapToItem(ancestor, 0, 0)
            return Qt.rect(at.x, at.y, item.width, item.height)
        }

        function overlap(first, second) {
            return first.x < second.x + second.width - 0.5 && second.x < first.x + first.width - 0.5
                && first.y < second.y + second.height - 0.5 && second.y < first.y + first.height - 0.5
        }

        function openPanel() {
            root.panel.open()
            tryVerify(() => root.panel.opened)
        }

        function verifyInsideContent(item) {
            const panel = root.panel
            const box = rect(item, panel.contentItem)
            verify(item.visible)
            verify(box.x >= -0.5)
            verify(box.y >= -0.5)
            verify(box.x + box.width <= panel.availableWidth + 0.5)
            verify(box.y + box.height <= panel.availableHeight + 0.5)
        }

        function searchRowOf(field) {
            const row = field.parent
            for (let index = 0; index < row.children.length; ++index) {
                const child = row.children[index]
                if (child !== field && child.text !== undefined && child.text !== "")
                    return child
            }
            return null
        }

        function test_R12_aNarrowWindowShrinksTheLibraryIntoTheWindow() {
            const panel = root.panel
            root.windowWidth = root.narrowWindowWidth
            place()
            openPanel()
            tryVerify(() => Math.abs(panel.width - 256) < 0.5)
            compare(panel.availableWidth, 220)
            compare(panel.placedLeft + panel.width + Theme.space.lg, root.windowWidth)
            const at = panel.contentItem.mapToItem(null, 0, 0)
            const far = panel.contentItem.mapToItem(null, panel.availableWidth, panel.availableHeight)
            verify(at.x >= Theme.space.lg - 0.5)
            verify(far.x <= root.windowWidth - Theme.space.lg + 0.5)
            verify(at.x >= 0)
            verify(at.y >= 0)
            verify(far.y <= root.height + 0.5)
            verify(panel.height <= root.height - 2 * Theme.space.lg + 0.5)
            verify(panel.follower !== null)
        }

        function test_R12_theWidgetGridUsesOnlyTheColumnsThatFit() {
            const panel = root.panel
            root.windowWidth = root.narrowWindowWidth
            place()
            openPanel()
            tryVerify(() => Math.abs(panel.width - 256) < 0.5)
            compare(panel.columns, 3)
            fuzzyCompare(panel.tileWidth, (panel.availableWidth - 2 * Theme.space.sm) / 3, 0.01)
            const tiles = all("widgetTile")
            verify(tiles.length > 0)
            for (let index = 0; index < tiles.length; ++index) {
                const box = rect(tiles[index], panel.contentItem)
                fuzzyCompare(tiles[index].width, panel.tileWidth, 0.01)
                verify(box.x >= -0.5)
                verify(box.x + box.width <= panel.availableWidth + 0.5)
            }
            compare(all("chosenWidget").length, 3)
            compare(all("tuckedWidget").length, 1)
        }

        function test_R12_theSearchRowStacksInsteadOfOverlapping() {
            const panel = root.panel
            root.windowWidth = root.narrowWindowWidth
            place()
            openPanel()
            tryVerify(() => Math.abs(panel.width - 256) < 0.5)
            const search = one("widgetSearch")
            const row = search.parent
            const label = searchRowOf(search)
            verify(label !== null)
            compare(search.width, row.width)
            verify(label.y + label.height <= search.y + 0.5)
            verify(!overlap(rect(label, row), rect(search, row)))
            verifyInsideContent(search)
            verifyInsideContent(label)
        }

        function test_R12_theFooterControlsStayApartInsideTheLibrary() {
            const panel = root.panel
            root.windowWidth = root.narrowWindowWidth
            place()
            openPanel()
            tryVerify(() => Math.abs(panel.width - 256) < 0.5)
            const pin = one("pinToolbar")
            const capsule = one("capsuleMode")
            const more = one("moreActions")
            const reset = one("resetWidgets")
            const controls = [pin, capsule, more, reset]
            for (let index = 0; index < controls.length; ++index)
                verifyInsideContent(controls[index])
            for (let first = 0; first < controls.length; ++first) {
                for (let second = first + 1; second < controls.length; ++second)
                    verify(!overlap(rect(controls[first], panel.contentItem), rect(controls[second], panel.contentItem)))
            }
            const pinBox = rect(pin, panel.contentItem)
            const capsuleBox = rect(capsule, panel.contentItem)
            verify(pinBox.y + pinBox.height <= capsuleBox.y + 0.5)
            const resetBox = rect(reset, panel.contentItem)
            const moreBox = rect(more, panel.contentItem)
            const natural = more.implicitWidth + Theme.space.xxs + reset.implicitWidth
            if (natural <= panel.availableWidth) {
                fuzzyCompare(moreBox.y, resetBox.y, 0.5)
                verify(moreBox.x + moreBox.width <= resetBox.x + 0.5)
                fuzzyCompare(resetBox.x + resetBox.width, panel.availableWidth, 0.5)
            } else {
                verify(resetBox.y >= moreBox.y + moreBox.height - 0.5)
                verify(resetBox.x + resetBox.width <= panel.availableWidth + 0.5)
            }
        }

        function test_R12_aWideWindowKeepsTheDesignWidthAndTheSingleLineFooter() {
            const panel = root.panel
            place()
            openPanel()
            tryVerify(() => Math.abs(panel.width - 620) < 0.5)
            compare(panel.implicitWidth, 620)
            compare(panel.availableWidth, 584)
            compare(panel.placedLeft + panel.width + Theme.space.lg, root.windowWidth)
            compare(panel.columns, 7)
            fuzzyCompare(panel.tileWidth, (panel.availableWidth - 6 * Theme.space.sm) / 7, 0.01)
            const pin = one("pinToolbar")
            const capsule = one("capsuleMode")
            verifyInsideContent(pin)
            verifyInsideContent(capsule)
            const pinBox = rect(pin, panel.contentItem)
            const capsuleBox = rect(capsule, panel.contentItem)
            verify(!overlap(pinBox, capsuleBox))
            fuzzyCompare(pinBox.y + pinBox.height / 2, capsuleBox.y + capsuleBox.height / 2, 1)
            const search = one("widgetSearch")
            const label = searchRowOf(search)
            verify(label !== null)
            compare(search.width, Theme.size.widgetSearch)
            const labelBox = rect(label, search.parent)
            const searchBox = rect(search, search.parent)
            verify(!overlap(labelBox, searchBox))
            fuzzyCompare(labelBox.y + labelBox.height / 2, searchBox.y + searchBox.height / 2, 1)
        }

        function test_R12_goingBackToTheNarrowWindowShrinksAgain() {
            const panel = root.panel
            place()
            openPanel()
            tryVerify(() => Math.abs(panel.width - 620) < 0.5)
            panel.close()
            tryVerify(() => !panel.visible)
            root.windowWidth = root.narrowWindowWidth
            place()
            openPanel()
            tryVerify(() => Math.abs(panel.width - 256) < 0.5)
            compare(panel.availableWidth, 220)
            compare(panel.columns, 3)
            compare(panel.placedLeft + panel.width + Theme.space.lg, root.windowWidth)
            const far = panel.contentItem.mapToItem(null, panel.availableWidth, panel.availableHeight)
            verify(far.x <= root.windowWidth - Theme.space.lg + 0.5)
            const reset = one("resetWidgets")
            verifyInsideContent(reset)
        }
    }
}
