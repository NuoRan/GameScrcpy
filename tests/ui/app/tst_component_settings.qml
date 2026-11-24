import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 700
    height: 900

    TestCase {
        name: "ComponentSettings"
        when: windowShown

        property var settings: null

        function initTestCase() {
            const component = Qt.createComponent("../../../src/app/qml/ComponentSettings.qml",
                                                 Component.PreferSynchronous)
            verify(component.status === Component.Ready, component.errorString())
            settings = component.createObject(root, { ref: "alpha", locked: false,
                                                      width: root.width, height: root.height })
            verify(settings !== null)
        }

        function init() {
            failOnWarning(/.?/)
            ComponentLibrary.calls = []
            ComponentLibrary.details = {
                alpha: { name: "Alpha", description: "First", icon: "sparkles", category: "Battle" },
                beta: { name: "Beta", description: "Second", icon: "copy", category: "Battle" }
            }
            settings.ref = "alpha"
        }

        function typeText(text) {
            for (const character of text)
                keyClick(character)
        }

        function test_R11_theNameFieldShowsTheNextComponent() {
            const nameField = findChild(settings, "componentName")
            verify(nameField !== null)
            compare(nameField.text, "Alpha")
            nameField.forceActiveFocus(Qt.TabFocusReason)
            nameField.selectAll()
            typeText("mine")
            keyClick(Qt.Key_Return)
            let calls = ComponentLibrary.calls.filter(call => call.call === "setInfo")
            compare(calls.length, 1)
            compare(calls[0].ref, "alpha")
            compare(calls[0].key, "name")
            compare(calls[0].value, "mine")
            compare(nameField.text, "mine")
            settings.ref = "beta"
            compare(nameField.text, "Beta")
            nameField.forceActiveFocus(Qt.TabFocusReason)
            nameField.selectAll()
            typeText("other")
            keyClick(Qt.Key_Return)
            calls = ComponentLibrary.calls.filter(call => call.call === "setInfo")
            compare(calls.length, 2)
            compare(calls[1].ref, "beta")
            compare(calls[1].key, "name")
            compare(calls[1].value, "other")
        }

        function test_R11_theDescriptionFollowsTheComponentToo() {
            const description = findChild(settings, "componentDescription")
            verify(description !== null)
            compare(description.text, "First")
            description.text = "leaked"
            settings.ref = "beta"
            compare(description.text, "Second")
            description.forceActiveFocus(Qt.TabFocusReason)
            description.selectAll()
            typeText("next")
            keyClick(Qt.Key_Return)
            const calls = ComponentLibrary.calls.filter(call => call.call === "setInfo")
            compare(calls.length, 1)
            compare(calls[0].ref, "beta")
            compare(calls[0].key, "description")
            compare(calls[0].value, "next")
        }
    }
}
