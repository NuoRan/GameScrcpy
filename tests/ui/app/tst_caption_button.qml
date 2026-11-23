import QtQuick
import QtTest

Item {
    id: root

    width: 200
    height: 120

    SignalSpy {
        id: clicks

        signalName: "clicked"
    }

    TestCase {
        name: "CaptionButton"
        when: windowShown

        property var button: null

        function makeButton(description) {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/CaptionButton.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const made = component.createObject(root, { glyph: "\uE8BB", destructive: true, description: description })
            verify(made !== null)
            return made
        }

        function init() {
            failOnWarning(/.?/)
            if (button !== null)
                button.destroy()
            button = makeButton("Close")
            clicks.target = button
            clicks.clear()
        }

        function cleanup() {
            if (button !== null) {
                button.destroy()
                button = null
            }
        }

        function test_R10_aCaptionButtonReadsItsName() {
            compare(button.Accessible.role, Accessible.Button)
            compare(button.Accessible.name, "Close")
            button.description = "Maximize"
            compare(button.Accessible.name, "Maximize")
        }

        function test_R10_aCaptionButtonCanBePressedWithoutAMouse() {
            button.Accessible.pressAction()
            compare(clicks.count, 1)
        }
    }
}
