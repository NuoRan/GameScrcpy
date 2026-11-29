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
            profileEditor.logicFolderOpenCalls = 0
            profileEditor.logicExternalOpenCalls = 0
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
