import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 640
    height: 480

    Loader {
        id: loader

        source: "../../../src/app/qml/RenameProfileDialog.qml"
    }

    TestCase {
        name: "RenameProfileDialog"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            ProfileLibrary.calls = []
            ProfileLibrary.entries = [{ id: "walk", name: "Walk" }]
            ProfileLibrary.renameProblem = ""
        }

        function cleanup() {
            loader.item.close()
            tryVerify(() => !loader.item.visible)
        }

        function test_R12_aRenameTheLibraryTurnsDownSaysWhy() {
            const dialog = loader.item
            dialog.start("walk", "Walk")
            tryVerify(() => dialog.opened)
            const field = findChild(dialog.contentItem, "renameProfileName")
            ProfileLibrary.renameProblem = "A profile from an extension cannot be renamed"
            field.text = "Run"
            dialog.submit()
            compare(ProfileLibrary.calls.length, 1)
            verify(dialog.visible)
            compare(dialog.problem, "A profile from an extension cannot be renamed")
            compare(field.errorText, "A profile from an extension cannot be renamed")
        }

        function test_R12_aRenameThatWorksCloses() {
            const dialog = loader.item
            dialog.start("walk", "Walk")
            tryVerify(() => dialog.opened)
            const field = findChild(dialog.contentItem, "renameProfileName")
            field.text = "Run"
            dialog.submit()
            tryVerify(() => !dialog.visible)
            compare(dialog.problem, "")
        }

        function test_R12_returnInTheNameFieldRenames() {
            const dialog = loader.item
            dialog.start("walk", "Walk")
            tryVerify(() => dialog.opened)
            const field = findChild(dialog.contentItem, "renameProfileName")
            field.text = "Run"
            verify(field.activeFocus)
            keyClick(Qt.Key_Return)
            compare(ProfileLibrary.calls.length, 1)
            compare(ProfileLibrary.calls[0].name, "Run")
            tryVerify(() => !dialog.visible)
        }

        function test_R12_returnWithTheSameNameDoesNothing() {
            const dialog = loader.item
            dialog.start("walk", "Walk")
            tryVerify(() => dialog.opened)
            const field = findChild(dialog.contentItem, "renameProfileName")
            verify(field.activeFocus)
            keyClick(Qt.Key_Return)
            compare(ProfileLibrary.calls.length, 0)
            verify(dialog.visible)
        }
    }
}
