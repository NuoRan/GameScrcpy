import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 900
    height: 700

    property var dialog: null
    property string creationError: ""

    Component.onCompleted: {
        const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/RecordingDialog.qml"))
        if (component.status === Component.Ready)
            root.dialog = component.createObject(root, {})
        else
            root.creationError = component.errorString()
    }

    TestCase {
        name: "RecordingDialog"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            compare(root.creationError, "")
            verify(root.dialog !== null)
            root.dialog.close()
        }

        function cleanup() {
            root.dialog.close()
            tryVerify(() => !root.dialog.visible)
        }

        function test_R12_aDisabledTryInLogicCardSaysWhatIsMissing() {
            root.dialog.show({ duration: "00:02", operations: 5 })
            tryVerify(() => root.dialog.opened)
            const testCard = findChild(root.dialog.contentItem, "testCard")
            verify(testCard !== null)
            verify(!testCard.enabled)
            const reason = findChild(testCard, "cardReason")
            verify(reason !== null)
            tryVerify(() => reason.visible)
            compare(reason.text, "No profile was in use while recording.")
        }

        function test_R12_anEnabledTryInLogicCardKeepsItsReasonOffTheCard() {
            root.dialog.show({ duration: "00:02", operations: 5, profileId: "p1", profileName: "R fire" })
            tryVerify(() => root.dialog.opened)
            const testCard = findChild(root.dialog.contentItem, "testCard")
            verify(testCard.enabled)
            const reason = findChild(testCard, "cardReason")
            verify(reason !== null)
            verify(!reason.visible)
        }
    }
}
