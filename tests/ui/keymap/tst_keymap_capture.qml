import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 1100
    height: 700

    ProfileEditor {
        id: profileEditor

        profileName: "Walk"
    }

    TestCase {
        id: test

        name: "KeymapCapture"
        when: windowShown

        property var editor: null
        property var capture: null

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
            test.capture = findChild(test.editor, "capture")
            verify(test.capture !== null)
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
            profileEditor.bound = []
            profileEditor.gestures = 0
            test.capture.beginControl("tap", "key", "Tap", Qt.point(40, 40))
            tryVerify(() => test.capture.opened)
        }

        function cleanup() {
            test.capture.end()
            tryVerify(() => !test.capture.visible)
        }

        function test_R12_escapeCancelsBindingInsteadOfBindingEscape() {
            keyClick(Qt.Key_Escape)
            tryVerify(() => !test.capture.visible)
            verify(!test.capture.active)
            compare(profileEditor.bound.length, 0)
            compare(profileEditor.gestures, 1)
        }

        function test_R12_aKeyIsStillBound() {
            keyClick(Qt.Key_F)
            tryVerify(() => !test.capture.active)
            compare(profileEditor.bound.length, 1)
            compare(profileEditor.bound[0].target, "tap")
        }

        function test_R12_pressingOutsideThePictureCancelsBinding() {
            const outside = test.editor.mapFromItem(test.capture.contentItem, test.capture.width + 4, 4)
            verify(outside.x < test.editor.width)
            mouseClick(test.editor, outside.x, outside.y)
            tryVerify(() => !test.capture.visible)
            verify(!test.capture.active)
            compare(profileEditor.bound.length, 0)
        }
    }
}
