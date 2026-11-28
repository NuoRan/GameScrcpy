import QtQuick
import QtTest
import GameScrcpy.App
import "../../../src/app/qml/ExtensionLook.js" as ExtensionLook

Item {
    id: root

    width: 1000
    height: 800

    Item {
        id: host

        anchors.fill: parent
    }

    TestCase {
        name: "ExtensionSettings"
        when: windowShown

        property var sheet: null

        function entry(active: bool, usable: bool): var {
            return { key: "user/sample", id: "sample", name: "Sample", version: "1.0.0", builtin: false,
                     authors: "", points: ["script"], permissions: [], active: active, usable: usable,
                     hasSettings: true }
        }

        function init() {
            failOnWarning(/.?/)
            SettingsCatalog.extensionGroups = []
            ExtensionHost.entries = [entry(false, true)]
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/ExtensionSettingsSheet.qml"))
            compare(component.status, Component.Ready, component.errorString())
            sheet = component.createObject(host)
            verify(sheet !== null)
        }

        function cleanup() {
            sheet.destroy()
            sheet = null
            ExtensionHost.entries = []
        }

        function test_R12_anExtensionThatIsNotOnYetOffersItsSettings() {
            verify(ExtensionLook.showsSettings(entry(false, true), 0))
            verify(!ExtensionLook.showsSettings(entry(true, false), 0))
        }

        function test_R12_theSettingsOfAnExtensionThatIsNotOnStayOpen() {
            sheet.openFor(ExtensionHost.entries[0])
            tryVerify(() => sheet.opened)
            ExtensionHost.entries = [entry(false, true)]
            verify(sheet.opened)
            ExtensionHost.entries = [entry(false, false)]
            tryVerify(() => !sheet.visible)
        }
    }
}
