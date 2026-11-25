import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Blueprint

Item {
    id: root

    width: 600
    height: 900

    BlueprintFileTree {
        id: tree

        objectName: "probeTree"
        width: Theme.size.workbenchLeft
        height: 520
        files: [
            { file: "全局/方案启动.gsbp", role: "start", control: "", title: "方案启动", shape: "", keys: [],
              default: false, nameOutdated: false, missing: false, unreadable: false },
            { file: "全局/共享变量.gsbp", role: "variables", control: "", title: "共享变量", shape: "", keys: [],
              default: false, nameOutdated: false, missing: false, unreadable: false },
            { file: "按键/F 开火.gsbp", role: "key", control: "fire", title: "F 开火", shape: "Hold",
              keys: [{ text: "F" }], default: false, nameOutdated: false, missing: false, unreadable: false },
            { file: "按键/Space Jump.gsbp", role: "key", control: "jump", title: "Space Jump", shape: "Tap",
              keys: [{ text: "Space" }], default: true, nameOutdated: false, missing: false, unreadable: false },
            { file: "函数库/瞄准.gsbp", role: "library", control: "", title: "瞄准", shape: "", keys: [],
              default: false, nameOutdated: false, missing: false, unreadable: false }
        ]
    }

    SignalSpy {
        id: chosen

        target: tree
        signalName: "fileChosen"
    }

    SignalSpy {
        id: restored

        target: tree
        signalName: "restoreRequested"
    }

    SignalSpy {
        id: located

        target: tree
        signalName: "locateRequested"
    }

    TestCase {
        name: "BlueprintFileTree"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            chosen.clear()
            restored.clear()
            located.clear()
            tree.current = ""
            const actions = findChild(tree, "bpFileActions")
            if (actions !== null && actions.visible)
                actions.close()
        }

        function test_r12_theFilesAreGroupedByTheirFolder() {
            verify(findChild(tree, "bpFileGroup_global") !== null)
            verify(findChild(tree, "bpFileGroup_key") !== null)
            verify(findChild(tree, "bpFileGroup_library") !== null)
            verify(findChild(tree, "bpFileGroup_unfiled") === null)
            verify(findChild(tree, "bpFile_全局/方案启动.gsbp") !== null)
            verify(findChild(tree, "bpFile_全局/共享变量.gsbp") !== null)
            verify(findChild(tree, "bpFile_按键/F 开火.gsbp") !== null)
            verify(findChild(tree, "bpFile_函数库/瞄准.gsbp") !== null)
        }

        function test_r12_aKeyFileThatWasChangedFromItsDefaultHasADot() {
            const changed = findChild(tree, "bpFileDot_按键/F 开火.gsbp")
            verify(changed !== null)
            verify(changed.visible)
            const fresh = findChild(tree, "bpFileDot_按键/Space Jump.gsbp")
            verify(fresh !== null)
            verify(!fresh.visible)
        }

        function test_r12_clickingAFileOpensIt() {
            const row = findChild(tree, "bpFile_按键/F 开火.gsbp")
            verify(row !== null)
            mouseClick(row, row.width / 2, row.height / 2)
            compare(chosen.count, 1)
            compare(chosen.signalArguments[0][0], "按键/F 开火.gsbp")
            tree.current = "按键/F 开火.gsbp"
            wait(0)
        }

        function test_r12_restoreIsOfferedOnlyForAChangedKeyFile() {
            const actions = findChild(tree, "bpFileActions")
            verify(actions !== null)
            const restore = findChild(actions, "bpFileRestore")
            verify(restore !== null)

            const fresh = findChild(tree, "bpFileMenu_按键/Space Jump.gsbp")
            verify(fresh !== null)
            mouseClick(fresh, fresh.width / 2, fresh.height / 2)
            tryCompare(actions, "visible", true)
            verify(!restore.enabled)
            actions.close()
            tryCompare(actions, "visible", false)

            const changed = findChild(tree, "bpFileMenu_按键/F 开火.gsbp")
            verify(changed !== null)
            mouseClick(changed, changed.width / 2, changed.height / 2)
            tryCompare(actions, "visible", true)
            verify(restore.enabled)
            waitForItemPolished(restore)
            mouseClick(restore, restore.width / 2, restore.height / 2)
            compare(restored.count, 1)
            compare(restored.signalArguments[0][0], "按键/F 开火.gsbp")
        }

        function test_r12_theButtonFindsTheOpenFileInTheKeymap() {
            const button = findChild(tree, "bpLocateInKeymap")
            verify(button !== null)
            mouseClick(button, button.width / 2, button.height / 2)
            compare(located.count, 1)
        }
    }
}