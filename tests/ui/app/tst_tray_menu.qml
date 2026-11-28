import QtQuick
import QtTest

Item {
    id: root

    width: 900
    height: 800

    readonly property var sample: [
        { kind: "header", text: "GameScrcpy", detail: "2 mirroring" },
        { kind: "separator" },
        { kind: "open", text: "Show the main window", icon: "monitor", enabled: true },
        { kind: "heading", text: "Phones" },
        { kind: "phone", text: "Pixel 8 Pro · Mirroring", icon: "phone", enabled: true, serial: "pixel",
          name: "Pixel 8 Pro", mirrored: true, muted: false, audio: false },
        { kind: "phone", text: "Mi 13 · Online", icon: "phone", enabled: true, serial: "mi", name: "Mi 13",
          mirrored: false, muted: false, audio: false },
        { kind: "muteAll", text: "Mute all", icon: "volx", enabled: true, muted: false },
        { kind: "separator" },
        { kind: "tasks", text: "Scheduled tasks", icon: "bot", enabled: true },
        { kind: "extension", text: "Turbo", icon: "", enabled: false, logic: "7", group: "turbo", id: "on",
          checkable: true, checked: false },
        { kind: "separator" },
        { kind: "sponsor", text: "Sponsor", icon: "heart", enabled: true, command: "app.sponsor" },
        { kind: "help", text: "Help", icon: "help", enabled: true, command: "app.help" },
        { kind: "separator" },
        { kind: "quit", text: "Quit", icon: "power", enabled: true }
    ]

    Loader {
        id: loader

        source: "../../../src/app/qml/TrayMenuPanel.qml"
    }

    SignalSpy {
        id: chosenSpy

        signalName: "chosen"
    }

    SignalSpy {
        id: dismissedSpy

        signalName: "dismissed"
    }

    TestCase {
        name: "TrayMenuPanel"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            const panel = loader.item
            verify(panel !== null)
            mouseMove(root, 1, 1)
            panel.submenuLeft = false
            panel.reset(root.sample)
            panel.forceActiveFocus()
            chosenSpy.target = panel
            chosenSpy.clear()
            dismissedSpy.target = panel
            dismissedSpy.clear()
        }

        function test_upAndDownSkipSeparatorsHeadingsAndGreyedRows() {
            const panel = loader.item
            compare(panel.current, -1)
            keyClick(Qt.Key_Down)
            compare(panel.current, 2)
            keyClick(Qt.Key_Down)
            compare(panel.current, 4)
            keyClick(Qt.Key_Down)
            compare(panel.current, 5)
            keyClick(Qt.Key_Down)
            compare(panel.current, 6)
            keyClick(Qt.Key_Down)
            compare(panel.current, 8)
            keyClick(Qt.Key_Down)
            compare(panel.current, 11)
            keyClick(Qt.Key_Up)
            compare(panel.current, 8)
            panel.current = 2
            keyClick(Qt.Key_Up)
            compare(panel.current, 14)
            keyClick(Qt.Key_Down)
            compare(panel.current, 2)
        }

        function test_R12_theTrayRowsShowNoShortcuts() {
            const panel = loader.item
            const help = findChild(panel, "tray_help")
            verify(help !== null)
            compare(help.text, "Help")
            compare(help.shortcut, "")
        }

        function test_rightOpensThePhonesSubmenuAndLeftComesBack() {
            const panel = loader.item
            const submenu = findChild(panel, "traySubmenu")
            verify(submenu !== null)
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Down)
            compare(panel.current, 4)
            verify(!submenu.visible)
            keyClick(Qt.Key_Right)
            compare(panel.opened, 4)
            verify(panel.inSubmenu)
            verify(submenu.visible)
            compare(panel.actions.length, 3)
            compare(panel.subCurrent, 0)
            compare(panel.actions[0].kind, "phone.show")
            compare(panel.actions[1].kind, "phone.mute")
            compare(panel.actions[2].kind, "phone.disconnect")
            const mute = findChild(submenu, "traySub_mute")
            verify(mute !== null)
            verify(!mute.enabled)
            keyClick(Qt.Key_Down)
            compare(panel.subCurrent, 2)
            keyClick(Qt.Key_Left)
            compare(panel.opened, -1)
            verify(!panel.inSubmenu)
            compare(panel.current, 4)
            verify(!submenu.visible)
        }

        function test_escapeClosesTheSubmenuFirstThenTheMenu() {
            const panel = loader.item
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Right)
            compare(panel.opened, 4)
            keyClick(Qt.Key_Escape)
            compare(panel.opened, -1)
            compare(panel.current, 4)
            compare(dismissedSpy.count, 0)
            keyClick(Qt.Key_Escape)
            compare(dismissedSpy.count, 1)
            compare(chosenSpy.count, 0)
        }

        function test_enterRunsTheRowAndTheSubmenuRow() {
            const panel = loader.item
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Return)
            compare(chosenSpy.count, 1)
            compare(chosenSpy.signalArguments[0][0].kind, "open")

            panel.reset(root.sample)
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Return)
            compare(panel.opened, 4)
            verify(panel.inSubmenu)
            compare(chosenSpy.count, 1)
            keyClick(Qt.Key_Enter)
            compare(chosenSpy.count, 2)
            const action = chosenSpy.signalArguments[1][0]
            compare(action.kind, "phone.show")
            compare(action.serial, "pixel")
            compare(action.mirrored, true)
        }

        function test_aPhoneThatIsNotMirroringOffersMirroringOnly() {
            const panel = loader.item
            panel.current = 5
            keyClick(Qt.Key_Right)
            compare(panel.opened, 5)
            compare(panel.actions.length, 1)
            compare(panel.actions[0].kind, "phone.show")
            compare(panel.actions[0].mirrored, false)
            compare(panel.actions[0].text, "Mirror")
            keyClick(Qt.Key_Return)
            compare(chosenSpy.count, 1)
            compare(chosenSpy.signalArguments[0][0].serial, "mi")
        }

        function test_clickingARowChoosesItAndClickingOutsideDismisses() {
            const panel = loader.item
            const quit = findChild(panel, "tray_quit")
            verify(quit !== null)
            mouseClick(quit)
            compare(chosenSpy.count, 1)
            compare(chosenSpy.signalArguments[0][0].kind, "quit")

            const header = findChild(panel, "trayHeader")
            verify(header !== null)
            mouseClick(header)
            compare(dismissedSpy.count, 0)
            mouseClick(panel, 4, 4)
            compare(dismissedSpy.count, 1)
        }

        function test_hoveringAPhoneOpensItsSubmenuAndHoveringAnotherRowClosesIt() {
            const panel = loader.item
            const pixel = findChild(panel, "trayPhone_pixel")
            const open = findChild(panel, "tray_open")
            verify(pixel !== null && open !== null)
            mouseMove(open, open.width / 2, open.height / 2)
            compare(panel.current, 2)
            mouseMove(pixel, pixel.width / 2, pixel.height / 2)
            compare(panel.opened, 4)
            compare(panel.current, 4)
            verify(!panel.inSubmenu)
            mouseMove(open, open.width / 2, open.height / 2)
            compare(panel.opened, -1)
            compare(panel.current, 2)
        }

        function test_aRestingPointerDoesNotUndoTheKeyboard() {
            const panel = loader.item
            const open = findChild(panel, "tray_open")
            mouseMove(open, open.width / 2, open.height / 2)
            compare(panel.current, 2)
            keyClick(Qt.Key_Down)
            compare(panel.current, 4)
            keyClick(Qt.Key_Right)
            compare(panel.opened, 4)
            wait(50)
            compare(panel.opened, 4)
            compare(panel.current, 4)
            keyClick(Qt.Key_Left)
        }

        function test_theSubmenuSitsBesideTheMenuOnTheSideWithRoom() {
            const panel = loader.item
            const card = findChild(panel, "trayMenuCard")
            const submenu = findChild(panel, "traySubmenu")
            const pixel = findChild(panel, "trayPhone_pixel")
            panel.current = 4
            keyClick(Qt.Key_Right)
            compare(submenu.x, card.x + card.width + 6)
            compare(submenu.y, card.mapFromItem(pixel, 0, 0).y + card.y - 6)
            compare(submenu.width, 200)
            compare(card.width, 300)
            keyClick(Qt.Key_Left)

            panel.submenuLeft = true
            panel.current = 4
            keyClick(Qt.Key_Right)
            compare(submenu.x + submenu.width + 6, card.x)
            verify(submenu.x >= 0)
        }

        function test_everyRowHasAnAccessibleName() {
            const panel = loader.item
            const card = findChild(panel, "trayMenuCard")
            compare(card.Accessible.name, "GameScrcpy")
            compare(findChild(panel, "trayHeader").Accessible.name, "GameScrcpy, 2 mirroring")
            compare(findChild(panel, "tray_open").Accessible.name, "Show the main window")
            compare(findChild(panel, "trayPhone_pixel").Accessible.name, "Pixel 8 Pro · Mirroring")
            compare(findChild(panel, "tray_muteAll").Accessible.name, "Mute all")
            compare(findChild(panel, "tray_quit").Accessible.name, "Quit")
            panel.current = 4
            keyClick(Qt.Key_Right)
            compare(findChild(panel, "traySubmenu").Accessible.name, "Pixel 8 Pro")
            compare(findChild(panel, "traySub_show").Accessible.name, "Show window")
            compare(findChild(panel, "traySub_disconnect").Accessible.name, "Disconnect")
        }
    }
}
