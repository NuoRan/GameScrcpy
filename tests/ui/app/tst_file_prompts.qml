import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 600
    height: 400

    Loader {
        id: loader

        source: "../../../src/app/qml/FilePrompts.qml"
    }

    TestCase {
        name: "FilePrompts"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            FileAccess.calls = []
            FileAccess.prompt = ({})
        }

        function test_R12_decliningWithoutATicketSendsNothing() {
            compare(loader.item.ticket, "")

            loader.item.decline()

            compare(FileAccess.calls, [])
        }

        function test_R12_decliningWithATicketCancelsThatPrompt() {
            loader.item.ticket = "T1"

            loader.item.decline()

            compare(FileAccess.calls, [{ call: "cancelPrompt", ticket: "T1" }])
            compare(loader.item.ticket, "")
        }
    }
}
