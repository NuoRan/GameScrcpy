import QtQuick
import QtTest
import GameScrcpy.App
import "../../../src/app/qml" as Source

Item {
    id: root

    width: 700
    height: 700

    Component {
        id: pictureRow

        Source.PictureSourceSetting {
            width: root.width
            path: "picture.source"
            labels: ({ phone: "Phone", capture: "Capture card", none: "No picture" })
        }
    }

    Component {
        id: touchRow

        Source.TouchMethodSetting {
            width: root.width
            path: "touch.method"
            labels: ({ inject: "Injected touches", aoa: "USB touch screen" })
        }
    }

    TestCase {
        name: "DeviceFacts"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            AppSettings.values = ({})
            AppSettings.overrides = ({})
            AppSettings.deviceValues = ({})
            SettingsCatalog.searching = false
            SettingsCatalog.query = ""
            SettingsCatalog.hits = ({})
            SettingsCatalog.entries = ({})
            SettingsCatalog.enterGlobal()
            SettingsCatalog.scopeDevice = ""
            SettingsCatalog.scopeDeviceName = ""
            DeviceManager.linkFacts = ({})
            DeviceManager.backdrops = ({})
        }

        function test_R11_thePictureChoicesFollowTheLinkFactsWithoutAVersionCount() {
            const row = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.App\nimport "../../../src/app/qml" as Source\n'
                + 'Source.PictureSourceSetting { width: 600; path: "picture.source"; labels: ({ phone: "Phone" }) }', root,
                Qt.resolvedUrl("tst_device_facts.qml").toString())
            SettingsCatalog.enterDevice("aid:1", "Pixel 8")
            const facts = DeviceManager.linkFactsOf("aid:1")
            verify(facts !== null)
            compare(row.choiceStates.length, 0)

            facts.facts = ({ touchChoices: [], pictureChoices: [{ id: "phone", enabled: false, reason: "Needs a cable" }],
                             capture: ({}), note: "" })
            compare(row.choiceStates.length, 1)
            compare(row.choiceStates[0].enabled, false)
            compare(row.available("phone"), false)
            row.destroy()
        }

        function test_R11_theTouchChoicesFollowTheLinkFactsWithoutAVersionCount() {
            const row = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.App\nimport "../../../src/app/qml" as Source\n'
                + 'Source.TouchMethodSetting { width: 600; path: "touch.method" }', root,
                Qt.resolvedUrl("tst_device_facts.qml").toString())
            SettingsCatalog.enterDevice("aid:2", "Pixel 8")
            const facts = DeviceManager.linkFactsOf("aid:2")
            verify(facts !== null)
            compare(row.choiceStates.length, 0)

            facts.facts = ({ touchChoices: [{ id: "aoa", enabled: true, reason: "" }], pictureChoices: [], capture: ({}) })
            compare(row.choiceStates.length, 1)
            compare(row.available("aoa"), true)
            row.destroy()
        }
    }
}
