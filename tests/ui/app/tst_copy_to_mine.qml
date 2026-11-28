import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App

Item {
    id: root

    width: 900
    height: 700

    Loader {
        id: copyLoader

        source: "../../../src/app/qml/CopyToMineDialog.qml"
    }

    SignalSpy {
        id: copied

        signalName: "confirmed"
    }

    TestCase {
        name: "CopyToMine"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            const dialog = copyLoader.item
            verify(dialog !== null)
            dialog.close()
            dialog.nameEditable = true
            copied.target = dialog
            copied.clear()
        }

        function test_R12_aCopyStartsFromTheSourceNameMarkedAsMine() {
            const dialog = copyLoader.item
            dialog.ask("profile", "ext-racing", "Racing")
            tryVerify(() => dialog.opened)
            const field = findChild(dialog.contentItem, "copyToMineName")
            verify(field !== null)
            verify(field.visible)
            compare(field.text, "Racing (mine)")
            compare(dialog.subtitle, "Racing")
            dialog.close()
        }

        function test_R12_theCopyIsCreatedUnderTheTypedName() {
            const dialog = copyLoader.item
            dialog.ask("profile", "ext-racing", "Racing")
            tryVerify(() => dialog.opened)
            const field = findChild(dialog.contentItem, "copyToMineName")
            field.text = "  My Racing  "
            const accept = findChild(dialog.footer, "accept")
            verify(accept.enabled)
            dialog.accept()
            compare(copied.count, 1)
            compare(copied.signalArguments[0][0], "profile")
            compare(copied.signalArguments[0][1], "ext-racing")
            compare(copied.signalArguments[0][2], "My Racing")
        }

        function test_R12_anEmptyNameCannotBeCopied() {
            const dialog = copyLoader.item
            dialog.ask("profile", "ext-racing", "Racing")
            tryVerify(() => dialog.opened)
            const field = findChild(dialog.contentItem, "copyToMineName")
            const accept = findChild(dialog.footer, "accept")
            verify(accept.enabled)
            field.text = "   "
            verify(!accept.enabled)
            compare(copied.count, 0)
            compare(dialog.visible, true)
            dialog.close()
        }

        function test_R12_aComponentCopyKeepsTheSourceNameAndAsksNothing() {
            const dialog = copyLoader.item
            dialog.nameEditable = false
            dialog.ask("component", "ext-turbo", "Turbo")
            tryVerify(() => dialog.opened)
            const field = findChild(dialog.contentItem, "copyToMineName")
            verify(!field.visible)
            const accept = findChild(dialog.footer, "accept")
            verify(accept.enabled)
            dialog.accept()
            compare(copied.count, 1)
            compare(copied.signalArguments[0][2], "Turbo")
        }

        function test_R12_theNameLengthComesFromTheLibrary() {
            const dialog = copyLoader.item
            const limit = ProfileLibrary.nameLimit
            ProfileLibrary.nameLimit = 12
            try {
                dialog.ask("profile", "ext-racing", "Racing")
                tryVerify(() => dialog.opened)
                const field = findChild(dialog.contentItem, "copyToMineName")
                compare(field.maximumLength, 12)
            } finally {
                ProfileLibrary.nameLimit = limit
                dialog.close()
            }
        }

        function test_R12_theBodyFitsTheDialog() {
            const dialog = copyLoader.item
            dialog.ask("profile", "ext-racing", "Racing")
            tryVerify(() => dialog.opened)
            const body = findChild(dialog.contentItem, "copyToMineBody")
            verify(body !== null)
            const warning = findChild(dialog.contentItem, "copyToMineWarning")
            verify(warning !== null)
            tryVerify(() => body.implicitHeight > warning.height)
            tryCompare(dialog, "implicitContentHeight", body.implicitHeight)
            verify(dialog.availableHeight >= body.implicitHeight)
            compare(dialog.implicitWidth, Theme.size.smallDialog)
            dialog.close()
        }
    }
}
