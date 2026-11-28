import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 1100
    height: 700

    VisionWorkbench {
        id: visionBench
    }

    ProfileEditor {
        id: profileEditor

        vision: visionBench
        profileName: "Walk"
    }

    TestCase {
        id: test

        name: "KeymapVision"
        when: windowShown

        property var editor: null

        function initTestCase() {
            failOnWarning(/.?/)
            DeviceManager.mirrors = [{ serial: "demo", editingId: "walk" }]
            ProfileLibrary.entries = [{ id: "walk", name: "Walk", app: "" }]
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/KeymapEditor.qml"))
            compare(component.status, Component.Ready, component.errorString())
            test.editor = component.createObject(root, {
                width: root.width,
                height: root.height,
                serial: "demo",
                picture: Qt.rect(0, 0, 288, 640),
                barTop: 0,
                editor: profileEditor
            })
            verify(test.editor !== null)
        }

        function cleanupTestCase() {
            if (test.editor !== null)
                test.editor.destroy()
            test.editor = null
            DeviceManager.mirrors = []
            ProfileLibrary.entries = []
        }

        function init() {
            failOnWarning(/.?/)
            profileEditor.visionBlocked = ""
            profileEditor.visionShown = false
            profileEditor.logicShown = false
            profileEditor.trying = false
            profileEditor.tryingCalls = []
            profileEditor.componentLogic = false
            visionBench.canUndo = false
            visionBench.canRedo = false
            visionBench.undone = 0
            visionBench.redone = 0
        }

        function test_R12_theVisionSegmentShowsTheVisionStageInTheEditor() {
            const modes = findChild(test.editor, "modeSwitch")
            verify(modes !== null)
            modes.select(2)
            verify(profileEditor.visionShown)
            compare(modes.currentIndex, 2)
            const loader = findChild(test.editor, "visionLoader")
            verify(loader !== null)
            verify(loader.active)
            verify(loader.visible)
            const stage = findChild(test.editor, "visionStage")
            verify(stage !== null)
            compare(stage.bench, visionBench)
            verify(!stage.barShown)
            verify(!findChild(test.editor, "viewport").visible)
            verify(!test.editor.libraryShown)
            modes.select(0)
            verify(!profileEditor.visionShown)
            compare(modes.currentIndex, 0)
            verify(!loader.active)
            verify(findChild(test.editor, "viewport").visible)
        }

        function test_R12_aBlockedProfileCannotSwitchToVision() {
            profileEditor.visionBlocked = "Profiles from extensions cannot hold vision resources"
            const modes = findChild(test.editor, "modeSwitch")
            verify(!modes.usable(2))
            modes.select(2)
            verify(!profileEditor.visionShown)
            compare(modes.currentIndex, 0)
            verify(!findChild(test.editor, "visionLoader").active)
        }

        function test_R12_theTryButtonIsOnlyOnThePictureView() {
            const tryButton = findChild(test.editor, "tryToggle")
            verify(tryButton !== null)
            verify(tryButton.visible)
            const modes = findChild(test.editor, "modeSwitch")
            modes.select(1)
            verify(profileEditor.logicShown)
            verify(!tryButton.visible)
            modes.select(2)
            verify(profileEditor.visionShown)
            verify(!tryButton.visible)
            modes.select(0)
            verify(!profileEditor.logicShown)
            verify(!profileEditor.visionShown)
            verify(tryButton.visible)
        }

        function test_R12_leavingThePictureViewEndsTrying() {
            const modes = findChild(test.editor, "modeSwitch")
            profileEditor.setTrying(true)
            verify(profileEditor.trying)
            modes.select(1)
            verify(profileEditor.logicShown)
            verify(!profileEditor.trying)
            compare(profileEditor.tryingCalls[profileEditor.tryingCalls.length - 1], false)
            profileEditor.setTrying(true)
            verify(profileEditor.trying)
            modes.select(2)
            verify(profileEditor.visionShown)
            verify(!profileEditor.trying)
            compare(profileEditor.tryingCalls[profileEditor.tryingCalls.length - 1], false)
        }

        function test_R12_undoAndRedoGoToTheVisionResourcesWhileTheyAreShown() {
            findChild(test.editor, "modeSwitch").select(2)
            const undo = findChild(test.editor, "undo")
            const redo = findChild(test.editor, "redo")
            verify(!undo.enabled)
            visionBench.canUndo = true
            visionBench.canRedo = true
            verify(undo.enabled)
            verify(redo.enabled)
            undo.clicked()
            compare(visionBench.undone, 1)
            redo.clicked()
            compare(visionBench.redone, 1)
            profileEditor.visionActionWanted("undo")
            compare(visionBench.undone, 2)
            profileEditor.visionActionWanted("redo")
            compare(visionBench.redone, 2)
        }

        function test_R12_theBreadcrumbLeadsBackFromAComponentLogic() {
            profileEditor.logicShown = true
            profileEditor.componentLogic = true
            profileEditor.componentLogicName = "Drive"
            const name = findChild(test.editor, "profileName")
            compare(name.text, "Walk › Drive")
            const back = findChild(test.editor, "backToProfileLogic")
            verify(back.visible)
            back.clicked()
            verify(!profileEditor.componentLogic)
            compare(name.text, "Walk")
            verify(!back.visible)
        }

        function test_R12_theLeavePromptListsTheVisionResources() {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/UnsavedChanges.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const changes = createTemporaryObject(component, root, { summary: { keys: 0, logicFiles: 0, vision: true } })
            verify(changes.text.indexOf("Vision resources") >= 0)
            changes.summary = { keys: 2, logicFiles: 0, vision: false }
            verify(changes.text.indexOf("Vision resources") < 0)
            verify(changes.text !== "")
            changes.summary = { keys: 0, logicFiles: 0, vision: false }
            compare(changes.text, "")
        }

        function test_R12_theLogicAndVisionTabsHandTheirBackdropToTheGlass() {
            for (const name of ["logicBackdrop", "visionBackdrop"]) {
                const holder = findChild(test.editor, name)
                verify(holder !== null, "the editor has no " + name)
                let offered = false
                for (const child of holder.children) {
                    if (child.frostSource === true)
                        offered = true
                }
                verify(offered, name + " does not offer its backdrop to the glass")
            }
        }
    }
}
