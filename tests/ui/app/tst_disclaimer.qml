import QtQuick
import QtTest

Item {
    id: root

    width: 900
    height: 700

    QtObject {
        id: store

        property bool disclaimerShown: false
        property int marks: 0

        function markDisclaimerShown() {
            store.marks += 1
            store.disclaimerShown = true
        }
    }

    Loader {
        id: loader

        source: "../../../src/app/qml/DisclaimerDialog.qml"
    }

    SignalSpy {
        id: quitSpy

        signalName: "quitRequested"
    }

    TestCase {
        name: "DisclaimerDialog"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            store.disclaimerShown = false
            store.marks = 0
            const dialog = loader.item
            verify(dialog !== null)
            dialog.store = store
            dialog.close()
            quitSpy.target = dialog
            quitSpy.clear()
        }

        function test_r10ShowsOnceUntilAgreed() {
            const dialog = loader.item
            dialog.maybeOpen()
            tryVerify(() => dialog.opened)
            compare(findChild(dialog.contentItem, "disclaimerTitle").text, "Before you use GameScrcpy")
            compare(findChild(dialog.contentItem, "accept").text, "Agree and continue")
            compare(findChild(dialog.contentItem, "reject").text, "Quit")

            keyClick(Qt.Key_Escape)
            verify(dialog.opened)

            const accept = findChild(dialog.contentItem, "accept")
            verify(accept !== null)
            verify(!accept.enabled)
            const agree = findChild(dialog.contentItem, "disclaimerAgree")
            verify(agree !== null)
            mouseClick(agree)
            verify(accept.enabled)
            mouseClick(accept)
            compare(store.marks, 1)
            compare(store.disclaimerShown, true)
            tryVerify(() => !dialog.visible)

            dialog.maybeOpen()
            wait(0)
            verify(!dialog.visible)
        }

        function test_N82_agreeingTakesTheTickAndEachShowingStartsUnticked() {
            const dialog = loader.item
            dialog.maybeOpen()
            tryVerify(() => dialog.opened)
            const accept = findChild(dialog.contentItem, "accept")
            const agree = findChild(dialog.contentItem, "disclaimerAgree")
            verify(!accept.enabled)
            mouseClick(accept)
            compare(store.marks, 0)
            verify(dialog.opened)
            mouseClick(agree)
            verify(agree.checked)
            dialog.close()
            tryVerify(() => !dialog.visible)
            dialog.maybeOpen()
            tryVerify(() => dialog.opened)
            verify(!agree.checked)
            verify(!accept.enabled)
            dialog.close()
        }

        function test_r10QuitDoesNotRememberTheAgreement() {
            const dialog = loader.item
            dialog.maybeOpen()
            tryVerify(() => dialog.opened)
            const quit = findChild(dialog.contentItem, "reject")
            verify(quit !== null)
            mouseClick(quit)
            compare(quitSpy.count, 1)
            compare(store.marks, 0)
            compare(store.disclaimerShown, false)
            tryVerify(() => !dialog.visible)
        }

        function test_r10TheDialogHoldsTheWholeTextAndNoWayAroundIt() {
            const dialog = loader.item
            dialog.maybeOpen()
            tryVerify(() => dialog.opened)
            const terms = findChild(dialog.contentItem, "terms")
            verify(terms !== null)
            compare(terms.count, 5)
            verify(terms.itemAt(4).modelData.startsWith("GameScrcpy runs on your computer"))
            compare(findChild(dialog.contentItem, "readFullText"), null)
            dialog.close()
            compare(store.disclaimerShown, false)
        }
    }
}
