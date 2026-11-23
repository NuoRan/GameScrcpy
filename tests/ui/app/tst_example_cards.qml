import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 900
    height: 900

    readonly property var taskExamples: [
        { id: "find-then-tap", name: "Find and tap", description: "Looks for a picture, then taps it.",
          icon: "search" },
        { id: "wait-then-tap", name: "Wait, then tap", description: "Waits for the picture, then taps.",
          icon: "timer" }
    ]

    function childNamed(item, name) {
        for (let index = 0; index < item.children.length; ++index) {
            const child = item.children[index]
            if (child.objectName === name)
                return child
            const found = childNamed(child, name)
            if (found !== null)
                return found
        }
        return null
    }

    function templateTiles(dialog) {
        const grid = childNamed(dialog.contentItem, "templates")
        if (grid === null)
            return []
        const made = []
        for (let index = 0; index < grid.children.length; ++index) {
            const child = grid.children[index]
            if (child.objectName === "templateTile")
                made.push(child)
        }
        return made
    }

    Loader {
        id: taskLoader

        source: "../../../src/app/qml/TaskExampleDialog.qml"
    }

    Loader {
        id: profileLoader

        source: "../../../src/app/qml/NewProfileDialog.qml"
    }

    SignalSpy {
        id: copied

        signalName: "copied"
    }

    TestCase {
        name: "ExampleCards"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            TaskLibrary.calls = []
            TaskLibrary.examples = root.taskExamples
            TaskLibrary.tasks = []
            ProfileLibrary.calls = []
            ProfileLibrary.entries = []
            ProfileLibrary.allTemplates = [
                { id: "blank", name: "Blank", controls: 0, includes: [], icon: "plus",
                  markers: [], portraitMarkers: [] },
                { id: "shooter", name: "Shooter", controls: 3, includes: ["View", "Fire"], icon: "target",
                  markers: [], portraitMarkers: [] }
            ]
            const taskDialog = taskLoader.item
            const profileDialog = profileLoader.item
            verify(taskDialog !== null)
            verify(profileDialog !== null)
            taskDialog.close()
            profileDialog.close()
            copied.target = taskDialog
            copied.clear()
        }

        function test_R10_taskExampleCardsReadTheirTitleAndDescription() {
            const dialog = taskLoader.item
            dialog.start()
            tryVerify(() => dialog.opened)
            const card = findChild(dialog.contentItem, "taskExample")
            verify(card !== null)
            compare(card.Accessible.role, Accessible.Button)
            compare(card.Accessible.name, "Find and tap")
            compare(card.Accessible.description, "Looks for a picture, then taps it.")
            const note = findChild(card, "taskExampleDescription")
            verify(note !== null)
            compare(note.Accessible.role, Accessible.StaticText)
            compare(note.Accessible.name, "Looks for a picture, then taps it.")
            dialog.close()
        }

        function test_R10_returnCopiesTheExampleUnderTheKeyboard() {
            const dialog = taskLoader.item
            dialog.start()
            tryVerify(() => dialog.opened)
            const card = findChild(dialog.contentItem, "taskExample")
            verify(card !== null)
            card.forceActiveFocus(Qt.TabFocusReason)
            keyClick(card, Qt.Key_Return)
            compare(copied.count, 1)
            compare(copied.signalArguments[0][0], "copied")
            compare(copied.signalArguments[0][1], "Find and tap")
            tryVerify(() => !dialog.visible)
        }

        function test_R10_profileExamplesReadTheirNameAndWhatTheyInclude() {
            const dialog = profileLoader.item
            dialog.start("")
            tryVerify(() => dialog.opened)
            tryVerify(() => root.templateTiles(dialog).length === 2)
            const tiles = root.templateTiles(dialog)
            const blank = tiles[0]
            compare(blank.Accessible.role, Accessible.RadioButton)
            compare(blank.Accessible.name, "Blank")
            compare(blank.Accessible.description, "No keys yet")
            verify(blank.checked)
            const shooter = tiles[1]
            compare(shooter.Accessible.name, "Shooter")
            compare(shooter.Accessible.description, "View · Fire")
            compare(shooter.Accessible.checked, false)
            dialog.close()
        }

        function test_R10_returnPicksTheProfileExampleUnderTheKeyboard() {
            const dialog = profileLoader.item
            dialog.start("")
            tryVerify(() => dialog.opened)
            tryVerify(() => root.templateTiles(dialog).length === 2)
            const shooter = root.templateTiles(dialog)[1]
            shooter.forceActiveFocus(Qt.TabFocusReason)
            keyClick(shooter, Qt.Key_Return)
            compare(dialog.chosen, 1)
            verify(shooter.checked)
            compare(shooter.Accessible.checked, true)
            dialog.close()
        }
    }
}
