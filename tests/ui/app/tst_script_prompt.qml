import QtQuick
import QtTest

Item {
    id: root

    width: 400
    height: 300

    property var card: null
    property string creationError: ""
    property var answers: []

    Component.onCompleted: {
        const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/ScriptPrompt.qml"))
        if (component.status === Component.Ready) {
            root.card = component.createObject(root, {})
            root.card.answered.connect((request, json) => {
                root.answers = root.answers.concat([{ request: request, json: json }])
            })
        } else {
            root.creationError = component.errorString()
        }
    }

    TestCase {
        name: "ScriptPrompt"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            compare(root.creationError, "")
            verify(root.card !== null)
            root.answers = []
            if (root.card.visible) {
                root.card.request = ""
                root.card.close()
            }
        }

        function test_R12_escapeAnswersThePromptLikeCancel() {
            const card = root.card
            card.show("7", { kind: "confirm", question: "Continue?" })
            tryVerify(() => card.visible)
            keyClick(Qt.Key_Escape)
            compare(card.visible, false)
            compare(root.answers.length, 1)
            compare(root.answers[0].request, "7")
            compare(root.answers[0].json, "false")
            compare(card.request, "")
        }

        function test_R12_theCancelButtonAnswersFalse() {
            const card = root.card
            card.show("7", { kind: "confirm", question: "Continue?" })
            tryVerify(() => card.visible)
            mouseClick(findChild(card, "scriptPromptCancel"))
            compare(card.visible, false)
            compare(root.answers.length, 1)
            compare(root.answers[0].json, "false")
        }

        function test_R12_clickingOutsideNeitherClosesNorAnswers() {
            const card = root.card
            card.show("7", { kind: "confirm", question: "Continue?" })
            tryVerify(() => card.visible)
            mousePress(root, 200, 290)
            mouseRelease(root, 200, 290)
            compare(card.visible, true)
            compare(root.answers.length, 0)
            compare(card.request, "7")
            card.dismiss()
            compare(root.answers.length, 1)
            compare(root.answers[0].json, "false")
        }

        function test_R12_closingAfterClearingTheRequestDoesNotAnswer() {
            const card = root.card
            card.show("7", { kind: "confirm", question: "Continue?" })
            tryVerify(() => card.visible)
            card.request = ""
            card.close()
            tryVerify(() => !card.visible)
            compare(root.answers.length, 0)
        }

        function test_R12_anAskPromptFocusesTheAnswerField() {
            const card = root.card
            card.show("8", { kind: "ask", question: "Name it", initial: "hi" })
            tryVerify(() => card.visible)
            tryVerify(() => findChild(card, "scriptPromptField").activeFocus)
        }
    }
}
