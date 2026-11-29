import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 860
    height: 640

    ProfileEditor {
        id: profileEditor
    }

    ScriptWorkbench {
        id: logicBench
    }

    TestCase {
        id: test

        name: "KeymapProfileSettings"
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
            test.editor.browsePage = 1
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
            root.forceActiveFocus()
            ProfileLibrary.calls = []
            ProfileLibrary.renameProblem = ""
            profileEditor.portrait = false
            profileEditor.logicFolderReady = false
            profileEditor.logicOpenFails = false
            profileEditor.logicFolderOpenCalls = 0
            profileEditor.logicExternalOpenCalls = 0
            profileEditor.logic = null
            profileEditor.logicShown = false
            logicBench.openKeyCalls = []
            logicBench.keyFileProblem = ""
            logicBench.current = -1
        }

        function test_R12_theOrientationFollowsTheProfileThroughAChangeAndItsUndo() {
            const orientation = findChild(test.editor, "profileOrientation")
            verify(orientation !== null)
            compare(orientation.currentIndex, 0)
            orientation.select(1)
            verify(profileEditor.portrait)
            compare(orientation.currentIndex, 1)
            profileEditor.portrait = false
            compare(orientation.currentIndex, 0)
        }

        function test_R12_aRenameTheLibraryTurnsDownSaysWhy() {
            const field = findChild(test.editor, "profileNameField")
            verify(field !== null)
            ProfileLibrary.renameProblem = "Another profile is called Run"
            field.forceActiveFocus()
            field.selectAll()
            for (const character of "Run")
                test.keyClick(character)
            compare(field.text, "Run")
            field.submit()
            compare(ProfileLibrary.calls.length, 1)
            compare(ProfileLibrary.calls[0].name, "Run")
            compare(field.errorText, "Another profile is called Run")
            ProfileLibrary.renameProblem = ""
            field.forceActiveFocus()
            field.selectAll()
            for (const character of "Sprint")
                test.keyClick(character)
            compare(field.text, "Sprint")
            field.submit()
            compare(field.errorText, "")
        }

        function test_R12_escapeRestoresTheNameInsteadOfCommittingIt() {
            const field = findChild(test.editor, "profileNameField")
            verify(field !== null)
            field.forceActiveFocus()
            field.selectAll()
            for (const character of "Sprint")
                test.keyClick(character)
            compare(field.text, "Sprint")
            test.keyClick(Qt.Key_Escape)
            compare(field.text, "Walk")
            compare(ProfileLibrary.calls.length, 0)
            verify(field.activeFocus)
            field.selectAll()
            for (const character of "Run")
                test.keyClick(character)
            compare(field.text, "Run")
            field.submit()
            compare(ProfileLibrary.calls.length, 1)
            compare(ProfileLibrary.calls[0].name, "Run")
        }

        function test_R12_escapeRestoresTheLinkedGameInsteadOfCommittingIt() {
            const field = findChild(test.editor, "profileGameField")
            verify(field !== null)
            field.forceActiveFocus()
            field.selectAll()
            for (const character of "com.example.other")
                test.keyClick(character)
            compare(field.text, "com.example.other")
            test.keyClick(Qt.Key_Escape)
            compare(field.text, "")
            compare(ProfileLibrary.calls.length, 0)
        }

        function test_R12_aLogicFolderThatCannotBeOpenedSaysSo() {
            profileEditor.logicFolderReady = true
            profileEditor.logicOpenFails = true
            let told = []
            test.editor.notify.connect((message, icon) => told.push({ message: message, icon: icon }))
            const more = findChild(test.editor, "editorMore")
            verify(more !== null)
            more.clicked()
            const menu = findChild(test.editor, "editorMenu")
            tryVerify(() => menu.visible)
            const openFolder = findChild(menu, "openFolder")
            verify(openFolder !== null)
            openFolder.triggered()
            tryVerify(() => told.length === 1)
            compare(told[0].message, "The logic folder could not be opened")
            compare(told[0].icon, "triangle-alert")

            const openExternal = findChild(menu, "openExternal")
            verify(openExternal !== null)
            openExternal.triggered()
            tryVerify(() => told.length === 2)
            compare(told[1].message, "The logic could not be opened in an external editor")
            compare(told[1].icon, "triangle-alert")

            profileEditor.logicOpenFails = false
            openFolder.triggered()
            compare(profileEditor.logicFolderOpenCalls, 2)
            compare(told.length, 2)
            menu.close()
        }

        function test_R12_aBrokenKeyLogicBeforeTheLogicPageShowsSaysSoOnce() {
            profileEditor.logic = logicBench
            verify(test.editor.logicView === null)
            logicBench.keyFileProblem = "The logic could not be opened"
            const told = []
            test.editor.notify.connect((message, icon) => told.push({ message: message, icon: icon }))
            test.editor.openKeyLogic("k1")
            compare(logicBench.openKeyCalls, ["k1"])
            compare(told.length, 1)
            compare(told[0].message, "The logic could not be opened")
            compare(told[0].icon, "triangle-alert")
            compare(profileEditor.logicShown, false)

            logicBench.keyFileProblem = ""
            test.editor.openKeyLogic("k1")
            compare(told.length, 1)
            profileEditor.logic = null
        }

        function test_R12_aBrokenKeyLogicInTheLogicViewSaysSoOnce() {
            profileEditor.logic = logicBench
            profileEditor.logicShown = true
            tryVerify(() => test.editor.logicView !== null)
            test.editor.logicView.toasts = []
            logicBench.keyFileProblem = "The logic could not be opened"
            const benchTold = []
            const hostTold = []
            logicBench.notify.connect((message, tone) => benchTold.push({ message: message, tone: tone }))
            test.editor.notify.connect((message, icon) => hostTold.push({ message: message, icon: icon }))
            test.editor.logicView.openKey("k1")
            compare(logicBench.openKeyCalls, ["k1"])
            compare(benchTold.length, 1)
            compare(benchTold[0].tone, "warn")
            compare(test.editor.logicView.toasts.length, 1)
            compare(test.editor.logicView.toasts[0].message, "The logic could not be opened")
            compare(hostTold.length, 0)
            profileEditor.logicShown = false
            profileEditor.logic = null
        }

        function test_R12_aBrokenKeyLogicWithTheLogicPageShownSaysSoOnce() {
            profileEditor.logic = logicBench
            tryVerify(() => test.editor.logicView === null)
            profileEditor.logicShown = true
            tryVerify(() => test.editor.logicView !== null)
            test.editor.logicView.toasts = []
            logicBench.keyFileProblem = "The logic could not be opened"
            const benchTold = []
            const hostTold = []
            logicBench.notify.connect((message, tone) => benchTold.push({ message: message, tone: tone }))
            test.editor.notify.connect((message, icon) => hostTold.push({ message: message, icon: icon }))
            test.editor.openKeyLogic("k1")
            compare(logicBench.openKeyCalls, ["k1"])
            compare(benchTold.length, 1)
            compare(benchTold[0].tone, "warn")
            compare(test.editor.logicView.toasts.length, 1)
            compare(test.editor.logicView.toasts[0].message, "The logic could not be opened")
            compare(hostTold.length, 0)
            profileEditor.logicShown = false
            profileEditor.logic = null
        }

        function test_R12_theFolderActionsAppearExactlyWhenTheProfileEditorHasALogicFolder() {
            const more = findChild(test.editor, "editorMore")
            verify(more !== null)
            more.clicked()
            const menu = findChild(test.editor, "editorMenu")
            verify(menu !== null)
            tryVerify(() => menu.visible)
            const openFolder = findChild(menu, "openFolder")
            verify(openFolder !== null)
            const openExternal = findChild(menu, "openExternal")
            verify(openExternal !== null)
            compare(openFolder.visible, false)
            compare(openExternal.visible, false)
            profileEditor.logicFolderReady = true
            tryVerify(() => openFolder.visible && openExternal.visible)
            openFolder.triggered()
            compare(profileEditor.logicFolderOpenCalls, 1)
            openExternal.triggered()
            compare(profileEditor.logicExternalOpenCalls, 1)
            profileEditor.logicFolderReady = false
            tryVerify(() => !openFolder.visible && !openExternal.visible)
            menu.close()
        }
    }
}
