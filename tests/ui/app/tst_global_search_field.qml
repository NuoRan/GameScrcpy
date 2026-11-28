import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Item {
    id: root

    width: 600
    height: 200

    TestCase {
        name: "GlobalSearchField"
        when: windowShown

        property var field: null

        SignalSpy {
            id: expandSpy
        }

        function init() {
            failOnWarning(/.?/)
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/GlobalSearchField.qml"))
            compare(component.status, Component.Ready, component.errorString())
            field = component.createObject(root, { width: 440 })
            verify(field !== null)
            expandSpy.clear()
            expandSpy.target = field
            expandSpy.signalName = "expandRequested"
        }

        function cleanup() {
            expandSpy.target = null
            field.destroy()
            field = null
        }

        function test_R12_aCompactFieldIsAButtonThatAsksToOpen() {
            field.compact = true
            field.width = field.implicitWidth
            compare(field.width, Theme.size.searchHeight)
            compare(field.Accessible.role, Accessible.Button)
            mouseClick(field)
            compare(expandSpy.count, 1)
            verify(!field.searching)
        }

        function test_R12_theFullFieldTakesTheKeyboardWhenClicked() {
            mouseClick(field)
            compare(expandSpy.count, 0)
            tryVerify(() => field.searching)
            compare(field.Accessible.role, Accessible.EditableText)
        }

        function test_R12_openingACompactFieldTypesIntoIt() {
            field.compact = true
            field.width = field.implicitWidth
            expandSpy.target = null
            field.expandRequested.connect(() => {
                field.compact = false
                field.width = 440
                field.begin()
            })
            mouseClick(field)
            tryVerify(() => field.searching)
            keyClick(Qt.Key_A)
            compare(field.text, "a")
        }
    }
}
