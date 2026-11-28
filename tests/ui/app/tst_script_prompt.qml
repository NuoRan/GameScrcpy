import QtQuick
import QtTest

Item {
    id: root

    width: 400
    height: 300

    property var card: null
    property var animatedCard: null
    property string creationError: ""
    property var answers: []

    Component {
        id: exitFade

        Transition {
            NumberAnimation {
                property: "opacity"
                to: 0
                duration: 300
            }
        }
    }

    Component.onCompleted: {
        const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/ScriptPrompt.qml"))
        if (component.status === Component.Ready) {
            root.card = component.createObject(root, {})
            root.card.answered.connect((request, json) => {
                root.answers = root.answers.concat([{ request: request, json: json }])
            })
            root.animatedCard = component.createObject(root, {})
            root.animatedCard.exit = exitFade.createObject(root.animatedCard, {})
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
            for (const each of [root.card, root.animatedCard]) {
                if (each.visible) {
                    each.request = ""
                    each.close()
                }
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

        function test_R12_aPromptShownFromTheAnswerHandlerStaysOpen() {
            const card = root.card
            let answerCount = 0
            const handler = (request, json) => {
                ++answerCount
                card.show("second", { kind: "confirm", question: "Next?" })
            }
            card.answered.connect(handler)
            card.show("1", { kind: "confirm", question: "First?" })
            tryVerify(() => card.visible)
            mouseClick(findChild(card, "scriptPromptCancel"))
            tryVerify(() => card.visible && card.request === "second")
            compare(answerCount, 1)
            card.answered.disconnect(handler)
            card.request = ""
            card.close()
            tryVerify(() => !card.visible)
        }

        function test_R12_aPromptShownFromTheAnswerHandlerStaysOpenWithAnExitAnimation() {
            const card = root.animatedCard
            let answerCount = 0
            const handler = (request, json) => {
                ++answerCount
                card.show("second", { kind: "confirm", question: "Next?" })
            }
            card.answered.connect(handler)
            card.show("1", { kind: "confirm", question: "First?" })
            tryVerify(() => card.visible)
            mouseClick(findChild(card, "scriptPromptCancel"))
            tryVerify(() => card.visible && card.request === "second")
            wait(400)
            verify(card.visible)
            compare(card.request, "second")
            compare(answerCount, 1)
            card.answered.disconnect(handler)
            card.request = ""
            card.close()
            tryVerify(() => !card.visible)
        }

        function test_R12_escapeAnswersFromTheAnswerFieldAButtonAndTheCard() {
            const card = root.card
            const field = findChild(card, "scriptPromptField")
            const cancel = findChild(card, "scriptPromptCancel")
            card.show("1", { kind: "ask", question: "Name it", initial: "" })
            tryVerify(() => card.visible)
            tryVerify(() => field.activeFocus)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !card.visible)
            compare(root.answers.length, 1)
            compare(root.answers[0].request, "1")
            compare(root.answers[0].json, "null")

            card.show("2", { kind: "confirm", question: "Keep?" })
            tryVerify(() => card.visible)
            keyClick(Qt.Key_Tab)
            tryVerify(() => cancel.activeFocus)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !card.visible)
            compare(root.answers.length, 2)
            compare(root.answers[1].request, "2")
            compare(root.answers[1].json, "false")

            card.show("3", { kind: "confirm", question: "Keep?" })
            tryVerify(() => card.visible)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !card.visible)
            compare(root.answers.length, 3)
            compare(root.answers[2].request, "3")
            compare(root.answers[2].json, "false")
        }
    }
}
