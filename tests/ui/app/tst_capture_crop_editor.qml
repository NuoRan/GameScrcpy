import QtQuick
import QtTest

Item {
    id: root

    width: 800
    height: 600

    Loader {
        id: loader

        source: "../../../src/app/qml/CaptureCropEditor.qml"
    }

    TestCase {
        name: "CaptureCropEditor"
        when: windowShown

        SignalSpy {
            id: cancelledSpy
            target: loader.item
            signalName: "cancelled"
        }

        SignalSpy {
            id: appliedSpy
            target: loader.item
            signalName: "applied"
        }

        function init() {
            failOnWarning(/.?/)
            cancelledSpy.clear()
            appliedSpy.clear()
            loader.item.visible = false
        }

        function test_R12_escapeCancelsLikeTheCancelButton() {
            loader.item.visible = true
            tryVerify(() => loader.item.activeFocus)
            keyClick(Qt.Key_Escape)
            compare(cancelledSpy.count, 1)
            compare(appliedSpy.count, 0)
        }
    }
}
