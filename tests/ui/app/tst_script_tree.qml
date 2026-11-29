import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 420
    height: 640

    property var tree: null

    ScriptWorkbench {
        id: bench
    }

    Component.onCompleted: {
        const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/ScriptWorkbenchTree.qml"))
        tree = component.createObject(root, { width: root.width, height: root.height, bench: bench })
    }

    TestCase {
        name: "ScriptWorkbenchTree"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            verify(root.tree !== null)
            const fileMenu = findChild(root.tree, "fileMenu")
            const newMenu = findChild(root.tree, "newFileMenu")
            if (fileMenu.visible) {
                fileMenu.close()
                tryCompare(fileMenu, "visible", false)
            }
            if (newMenu.visible) {
                newMenu.close()
                tryCompare(newMenu, "visible", false)
            }
            bench.files = [
                { path: "library.ts", name: "library.ts", folder: false, depth: 0, open: true, kind: "code" },
                { path: "logic.gsbp", name: "logic.gsbp", folder: false, depth: 0, open: true, kind: "blueprint" }
            ]
            bench.currentPath = "library.ts"
            bench.renameCalls = []
            bench.notices = []
            bench.openFolderProblem = ""
            bench.openExternalProblem = ""
            bench.revealedFiles = []
            bench.revealFileProblem = ""
            root.tree.renaming = ""
            root.tree.renameProblem = ""
            const list = findChild(root.tree, "fileTree")
            tryCompare(list, "count", 2)
            tryVerify(() => list.itemAtIndex(0) !== null)
            list.forceActiveFocus()
        }

        function typeText(text) {
            for (const character of text)
                keyClick(character)
        }

        function test_R12_aKeyFileThatCannotBeReadIsToldApartFromOneNotOnDisk() {
            bench.files = [
                { path: "keys/F Fire.gsbp", name: "F Fire.gsbp", folder: false, depth: 0, open: false, kind: "blueprint",
                  keyFile: true, modified: false, default: false, onDisk: true, unreadable: true },
                { path: "keys/G Jump.gsbp", name: "G Jump.gsbp", folder: false, depth: 0, open: false, kind: "blueprint",
                  keyFile: true, modified: false, default: true, onDisk: false, unreadable: false }
            ]
            const list = findChild(root.tree, "fileTree")
            tryVerify(() => list.itemAtIndex(1) !== null)
            const broken = list.itemAtIndex(0)
            const pending = list.itemAtIndex(1)
            compare(broken.note, "Can't be read")
            compare(broken.iconName, "triangle-alert")
            compare(broken.Accessible.description, "Can't be read")
            compare(pending.note, "Default")
            verify(pending.iconName !== "triangle-alert")
            verify(broken.iconColor !== pending.iconColor)
        }

        function test_R12_anExternalEditorThatCannotOpenSaysSo() {
            bench.openExternalProblem = "The logic could not be opened in an external editor"
            const list = findChild(root.tree, "fileTree")
            const newMenu = findChild(root.tree, "newFileMenu")
            mouseClick(list, list.width / 2, list.height - 20, Qt.RightButton)
            tryCompare(newMenu, "visible", true)
            const footer = findChild(newMenu.contentItem, "openExternalFooter")
            verify(footer !== null)
            footer.triggered()
            tryVerify(() => bench.notices.length === 1)
            compare(bench.notices[0].message, "The logic could not be opened in an external editor")
            compare(bench.notices[0].tone, "bad")

            newMenu.close()
            tryCompare(newMenu, "visible", false)
            const fileMenu = findChild(root.tree, "fileMenu")
            mouseClick(list.itemAtIndex(0), 24, 10, Qt.RightButton)
            tryCompare(fileMenu, "visible", true)
            const external = findChild(fileMenu.contentItem, "fileMenuExternal")
            verify(external !== null)
            external.triggered()
            tryVerify(() => bench.notices.length === 2)
            compare(bench.notices[1].message, "The logic could not be opened in an external editor")
            compare(bench.notices[1].tone, "bad")

            bench.openExternalProblem = ""
            external.triggered()
            compare(bench.notices.length, 2)
        }

        function test_R12_aFileThatCannotBeShownInTheFolderSaysSo() {
            bench.revealFileProblem = "The file library.ts is no longer there"
            const list = findChild(root.tree, "fileTree")
            const fileMenu = findChild(root.tree, "fileMenu")
            mouseClick(list.itemAtIndex(0), 24, 10, Qt.RightButton)
            tryCompare(fileMenu, "visible", true)
            const reveal = findChild(fileMenu.contentItem, "fileMenuReveal")
            verify(reveal !== null)
            reveal.triggered()
            tryVerify(() => bench.notices.length === 1)
            compare(bench.notices[0].message, "The file library.ts is no longer there")
            compare(bench.notices[0].tone, "bad")
            compare(bench.revealedFiles, ["library.ts"])

            tryCompare(fileMenu, "visible", false)
            bench.revealFileProblem = ""
            mouseClick(list.itemAtIndex(0), 24, 10, Qt.RightButton)
            tryCompare(fileMenu, "visible", true)
            findChild(fileMenu.contentItem, "fileMenuReveal").triggered()
            compare(bench.notices.length, 1)
        }

        function test_R10_aRightClickOnAFileOpensOnlyItsMenu() {
            const list = findChild(root.tree, "fileTree")
            const row = list.itemAtIndex(0)
            verify(row !== null)
            mouseClick(row, 24, 10, Qt.RightButton)
            const fileMenu = findChild(root.tree, "fileMenu")
            tryCompare(fileMenu, "visible", true)
            compare(findChild(root.tree, "newFileMenu").visible, false)
            const rename = findChild(fileMenu.contentItem, "fileMenuRename")
            verify(rename !== null)
            compare(rename.text, "Rename")
        }

        function test_R10_aRightClickOnEmptySpaceOpensOnlyTheNewFileMenu() {
            const list = findChild(root.tree, "fileTree")
            mouseClick(list, list.width / 2, list.height - 20, Qt.RightButton)
            tryCompare(findChild(root.tree, "newFileMenu"), "visible", true)
            compare(findChild(root.tree, "fileMenu").visible, false)
        }

        function test_R12_aRightClickInTheBlankBelowTheFilesOpensTheNewFileMenu() {
            const list = findChild(root.tree, "fileTree")
            const last = list.itemAtIndex(1)
            verify(last !== null)
            const belowY = last.y + last.height + 8 - list.contentY
            verify(belowY < list.height)
            mouseClick(list, list.width / 2, belowY, Qt.RightButton)
            tryCompare(findChild(root.tree, "newFileMenu"), "visible", true)
            compare(findChild(root.tree, "fileMenu").visible, false)
            findChild(root.tree, "newFileMenu").close()
            tryCompare(findChild(root.tree, "newFileMenu"), "visible", false)
            mouseClick(list, list.width / 2, list.height - 12, Qt.RightButton)
            tryCompare(findChild(root.tree, "newFileMenu"), "visible", true)
            compare(findChild(root.tree, "fileMenu").visible, false)
            findChild(root.tree, "newFileMenu").close()
            tryCompare(findChild(root.tree, "newFileMenu"), "visible", false)
            mouseClick(list, list.width / 2, list.height - 12)
            wait(100)
            compare(findChild(root.tree, "newFileMenu").visible, false)
            compare(findChild(root.tree, "fileMenu").visible, false)
        }

        function test_R12_theFileMenuAskedToOpenWhileItClosesOpensAtTheNewRow() {
            const list = findChild(root.tree, "fileTree")
            const menu = findChild(root.tree, "fileMenu")
            const first = list.itemAtIndex(0)
            const second = list.itemAtIndex(1)
            verify(first !== null)
            verify(second !== null)
            mouseClick(second, 40, 12, Qt.RightButton)
            tryVerify(() => menu.opened)
            const spot = first.mapToItem(root.tree, 24, 10)
            menu.close()
            verify(menu.visible)
            verify(!menu.opened)
            mouseClick(first, 24, 10, Qt.RightButton)
            tryVerify(() => menu.opened)
            fuzzyCompare(menu.x, spot.x, 0.5)
            fuzzyCompare(menu.y, spot.y, 0.5)
            menu.close()
            tryVerify(() => !menu.visible)
        }

        function test_R10_F2RenamesTheCurrentFile() {
            const list = findChild(root.tree, "fileTree")
            const row = list.itemAtIndex(0)
            mouseClick(row, 24, 10)
            compare(bench.currentPath, "library.ts")
            keyClick(Qt.Key_F2)
            tryCompare(root.tree, "renaming", "library.ts")
            const field = findChild(list.contentItem, "renameFileName")
            verify(field !== null)
            tryCompare(field, "visible", true)
            verify(field.activeFocus)
            field.selectAll()
            typeText("mylib.ts")
            keyClick(Qt.Key_Return)
            tryCompare(root.tree, "renaming", "")
            compare(bench.renameCalls.length, 1)
            compare(bench.renameCalls[0].path, "library.ts")
            compare(bench.renameCalls[0].name, "mylib.ts")
            compare(bench.currentPath, "mylib.ts")
            tryCompare(list, "count", 2)
            tryVerify(() => list.itemAtIndex(0) !== null && list.itemAtIndex(0).modelData.name === "mylib.ts")
        }

        function test_R10_aSecondRenameNeedsNoSaveAndLeavesNoProblem() {
            const list = findChild(root.tree, "fileTree")
            mouseClick(list.itemAtIndex(0), 24, 10)
            keyClick(Qt.Key_F2)
            tryCompare(root.tree, "renaming", "library.ts")
            findChild(list.contentItem, "renameFileName").selectAll()
            typeText("mylib.ts")
            keyClick(Qt.Key_Return)
            tryCompare(root.tree, "renaming", "")
            tryVerify(() => list.itemAtIndex(0) !== null && list.itemAtIndex(0).modelData.name === "mylib.ts")
            mouseClick(list.itemAtIndex(0), 24, 10)
            keyClick(Qt.Key_F2)
            tryCompare(root.tree, "renaming", "mylib.ts")
            findChild(list.contentItem, "renameFileName").selectAll()
            typeText("library.ts")
            keyClick(Qt.Key_Return)
            tryCompare(root.tree, "renaming", "")
            compare(bench.renameCalls.length, 2)
            compare(bench.renameCalls[1].path, "mylib.ts")
            compare(bench.renameCalls[1].name, "library.ts")
            compare(root.tree.renameProblem, "")
            compare(bench.dirtyCount, 0)
        }
    }
}
