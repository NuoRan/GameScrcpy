import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 900
    height: 700

    readonly property var systemEngine: ({ id: "system", title: "Windows", say: true, listen: true,
                                           languages: ["en-US"] })
    readonly property var otherEngine: ({ id: "ext:alice.voice", title: "Alice's voice", say: true, listen: false,
                                          languages: [] })

    TestCase {
        id: test

        name: "SpeechSettings"
        when: windowShown

        property var card: null

        function reset() {
            AppSettings.values = ({})
            AppSettings.deviceValues = ({})
            AppSettings.overrides = ({})
            AppSettings.globalWrites = 0
            AppSettings.deviceWrites = 0
            SpeechEngines.engines = [root.systemEngine, root.otherEngine]
            SpeechEngines.calls = []
        }

        function makeCard(): var {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/SpeechSettings.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const item = component.createObject(root, { width: root.width })
            verify(item !== null)
            return item
        }

        function init() {
            failOnWarning(/.?/)
            test.reset()
            test.card = test.makeCard()
        }

        function cleanup() {
            if (test.card !== null)
                test.card.destroy()
            test.card = null
        }

        function voiceRow(): var {
            return findChild(test.card, "speechVoice")
        }

        function test_R11_theListOfVoicesBelongsToTheEngineThatWasAsked() {
            const row = test.voiceRow()
            verify(row !== null)

            SpeechEngines.voicesLoaded("system", [{ id: "david", name: "David", language: "en-US" }], "")
            compare(row.options.length, 2)
            compare(row.options[1].id, "david")

            AppSettings.values = ({ "speech.engine": "ext:alice.voice" })
            tryCompare(test.card, "voices", [])
            compare(row.options.length, 1)

            SpeechEngines.voicesLoaded("ext:alice.voice", [{ id: "alice", name: "Alice", language: "" }], "")
            compare(row.options.length, 2)
            compare(row.options[1].id, "alice")
        }

        function test_R11_aVoiceThatIsGoneStaysVisibleInsteadOfReadingAsTheDefault() {
            AppSettings.values = ({ "speech.engine": "system", "speech.voice": "gone" })
            test.card.destroy()
            test.card = test.makeCard()

            SpeechEngines.voicesLoaded("system", [{ id: "david", name: "David", language: "en-US" }], "")
            const row = test.voiceRow()
            compare(row.options.length, 3)
            compare(row.options[2].id, "gone")
            const select = findChild(test.card, "speechVoiceSelect")
            verify(select !== null)
            compare(select.currentIndex, 2)
        }
    }
}
