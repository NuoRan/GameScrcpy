import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App

Item {
    id: root

    width: 900
    height: 900

    readonly property var taskExamples: [
        { id: "find-then-tap", name: "Find and tap", description: "Looks for a picture, then taps it.",
          icon: "search", steps: ["Find the Start button", "Tap it"], materials: ["Start button"],
          paramHints: [{ name: "times", hint: "How many rounds" }] },
        { id: "wait-then-tap", name: "Wait, then tap", description: "Waits for the picture, then taps.",
          icon: "timer", steps: [], materials: [], paramHints: [] }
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
            compare(card.Accessible.role, Accessible.RadioButton)
            compare(card.Accessible.name, "Find and tap")
            compare(card.Accessible.description, "Looks for a picture, then taps it.")
            verify(card.Accessible.checked)
            const note = findChild(card, "taskExampleDescription")
            verify(note !== null)
            compare(note.Accessible.role, Accessible.StaticText)
            compare(note.Accessible.name, "Looks for a picture, then taps it.")
            dialog.close()
        }

        function test_R12_lookShowsWhatAnExampleDoesAndUsesIt() {
            const dialog = taskLoader.item
            dialog.start()
            tryVerify(() => dialog.opened)
            const look = findChild(dialog.contentItem, "taskExampleLook")
            verify(look !== null)
            compare(look.Accessible.name, "Look at Find and tap")
            look.clicked()
            compare(dialog.title, "Example: Find and tap")
            compare(dialog.subtitle, "Example · 2 step(s)")
            const preview = findChild(dialog.contentItem, "taskExamplePreview")
            verify(preview.visible)
            compare(findChild(preview, "taskExampleMaterials").text, "Pictures it needs: Start button")
            compare(findChild(preview, "taskExampleParam").text, "times: How many rounds")
            dialog.alternativeChosen()
            verify(dialog.previewing === null)
            verify(!preview.visible)
            look.clicked()
            dialog.acceptWanted()
            compare(copied.count, 1)
            tryVerify(() => !dialog.visible)
        }

        function test_R12_theNewTaskBodyIsAsTallAsWhatItShows() {
            const dialog = taskLoader.item
            dialog.start()
            tryVerify(() => dialog.opened)
            const body = findChild(dialog.contentItem, "taskExampleBody")
            verify(body !== null)
            const name = findChild(dialog.contentItem, "newTaskName")
            tryVerify(() => body.implicitHeight > name.height)
            verify(dialog.implicitContentHeight >= body.implicitHeight)
            const look = findChild(dialog.contentItem, "taskExampleLook")
            look.clicked()
            const preview = findChild(dialog.contentItem, "taskExamplePreview")
            tryVerify(() => preview.implicitHeight > 0)
            tryCompare(dialog, "implicitContentHeight", body.implicitHeight)
            verify(dialog.availableHeight >= preview.implicitHeight)
            dialog.close()
        }

        function test_R10_returnCopiesTheExampleUnderTheKeyboard() {
            const dialog = taskLoader.item
            dialog.start()
            tryVerify(() => dialog.opened)
            const card = findChild(dialog.contentItem, "taskExample")
            verify(card !== null)
            card.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Return)
            compare(copied.count, 1)
            compare(copied.signalArguments[0][0], "copied")
            compare(copied.signalArguments[0][1], "Find and tap")
            tryVerify(() => !dialog.visible)
        }

        function test_R12_aDoubleClickOnAnExampleOnlyPicksIt() {
            const dialog = taskLoader.item
            dialog.start()
            tryVerify(() => dialog.opened)
            const card = findChild(dialog.contentItem, "taskExample")
            verify(card !== null)
            mouseDoubleClickSequence(card)
            verify(card.chosen)
            compare(copied.count, 0)
            verify(dialog.visible)
            dialog.close()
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
            compare(blank.Accessible.checked, false)
            const shooter = tiles[1]
            compare(shooter.Accessible.name, "Shooter")
            compare(shooter.Accessible.description, "View · Fire")
            verify(shooter.checked)
            dialog.close()
        }

        function test_R10_returnPicksTheProfileExampleUnderTheKeyboard() {
            const dialog = profileLoader.item
            dialog.start("")
            tryVerify(() => dialog.opened)
            tryVerify(() => root.templateTiles(dialog).length === 2)
            const blank = root.templateTiles(dialog)[0]
            blank.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Return)
            compare(dialog.chosen, 0)
            verify(blank.checked)
            compare(blank.Accessible.checked, true)
            verify(findChild(dialog.contentItem, "sourceBlank").Accessible.selected)
            dialog.close()
        }

        function test_newProfileUsesItOnThePhoneWhenAsked() {
            DeviceManager.mirrors = [{ serial: "p1", name: "Pixel", app: "com.game", profileId: "" }]
            const dialog = profileLoader.item
            dialog.start("com.game")
            tryVerify(() => dialog.opened)
            const apply = findChild(dialog.contentItem, "applyAfterCreate")
            verify(apply.visible)
            verify(apply.checked)
            dialog.create()
            const call = ProfileLibrary.calls.find(each => each.call === "createAndApply")
            verify(call !== undefined)
            compare(call.serial, "p1")
            compare(call.template, "shooter")
            DeviceManager.mirrors = []
        }

        function test_newProfileWithoutApplyingOnlyCreates() {
            DeviceManager.mirrors = [{ serial: "p1", name: "Pixel", app: "", profileId: "" }]
            const dialog = profileLoader.item
            dialog.start("")
            tryVerify(() => dialog.opened)
            dialog.applyAfter = false
            dialog.create()
            compare(ProfileLibrary.calls.filter(each => each.call === "createAndApply").length, 0)
            compare(ProfileLibrary.calls.filter(each => each.call === "createFromTemplate").length, 1)
            DeviceManager.mirrors = []
        }

        function test_aiDraftAsksForAModelInPlace() {
            AiProfileDraft.ready = false
            AiProfileDraft.calls = []
            const dialog = profileLoader.item
            dialog.start("")
            tryVerify(() => dialog.opened)
            findChild(dialog.contentItem, "sourceAi").clicked()
            compare(dialog.source, "ai")
            verify(findChild(dialog.contentItem, "aiDraftSetup").visible)
            verify(!findChild(dialog.contentItem, "templates").visible)
            dialog.close()
        }
        function test_R12_returnInTheNameFieldStartsTheAiDraft() {
            AiProfileDraft.ready = false
            AiProfileDraft.calls = []
            AiProfileDraft.state = "idle"
            const dialog = profileLoader.item
            dialog.start("")
            tryVerify(() => dialog.opened)
            findChild(dialog.contentItem, "sourceAi").clicked()
            compare(dialog.source, "ai")
            findChild(dialog.contentItem, "newProfileName").text = "Drafted"
            findChild(dialog.contentItem, "aiDraftWish").text = "Tap the coin"
            findChild(dialog.contentItem, "aiDraftModel").text = "m1"
            const name = findChild(dialog.contentItem, "newProfileName")
            name.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Return)
            const call = AiProfileDraft.calls.find(each => each.call === "draft")
            verify(call !== undefined)
            compare(call.description, "Tap the coin")
            compare(call.name, "Drafted")
            dialog.close()
            AiProfileDraft.state = "idle"
            AiProfileDraft.calls = []
        }

        function test_R12_aModelsReplyAfterTheDialogClosesDoesNotOpenTheMenu() {
            const dialog = profileLoader.item
            dialog.start("")
            tryVerify(() => dialog.opened)
            findChild(dialog.contentItem, "sourceAi").clicked()
            dialog.modelsAsked = true
            dialog.close()
            tryVerify(() => !dialog.visible)
            const menu = findChild(dialog.contentItem, "aiDraftModels")
            verify(menu !== null)
            AiAssistant.models = ["m1"]
            AiAssistant.modelsState = "ready"
            AiAssistant.modelsChanged()
            compare(menu.visible, false)
            compare(dialog.modelsAsked, false)
            AiAssistant.models = []
            AiAssistant.modelsState = ""
        }

        function test_R12_aModelsReplyWhileTheDialogIsOpenStillOpensTheMenu() {
            const dialog = profileLoader.item
            dialog.start("")
            tryVerify(() => dialog.opened)
            findChild(dialog.contentItem, "sourceAi").clicked()
            dialog.fetchModels()
            compare(dialog.modelsAsked, true)
            const menu = findChild(dialog.contentItem, "aiDraftModels")
            AiAssistant.models = ["m1"]
            AiAssistant.modelsState = "ready"
            AiAssistant.modelsChanged()
            tryVerify(() => menu.visible)
            dialog.close()
            tryVerify(() => !menu.visible)
            AiAssistant.models = []
            AiAssistant.modelsState = ""
        }

        function test_R12_theExamplePreviewUsesItsOwnWidth() {
            const dialog = taskLoader.item
            dialog.start()
            tryVerify(() => dialog.opened)
            compare(dialog.implicitWidth, Theme.size.newTaskDialog)
            findChild(dialog.contentItem, "taskExampleLook").clicked()
            compare(dialog.title, "Example: Find and tap")
            tryCompare(dialog, "implicitWidth", Theme.size.taskExamplePreview)
            dialog.close()
        }

        function test_R12_theExamplePreviewOffersOneWayToClose() {
            const dialog = taskLoader.item
            dialog.start()
            tryVerify(() => dialog.opened)
            compare(dialog.rejectText, "Cancel")
            const reject = findChild(dialog.footer, "reject")
            verify(reject !== null)
            verify(reject.visible)
            findChild(dialog.contentItem, "taskExampleLook").clicked()
            compare(dialog.rejectText, "")
            tryVerify(() => !reject.visible)
            dialog.close()
        }
    }
}
