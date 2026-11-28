import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 1100
    height: 700

    TestCase {
        id: test

        name: "DevicesPage"
        when: windowShown

        property var page: null

        function initTestCase() {
            AppSettings.toursQuiet = true
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/DevicesPage.qml"))
            compare(component.status, Component.Ready, component.errorString())
            test.page = component.createObject(root, { width: root.width, height: root.height })
            verify(test.page !== null)
        }

        function cleanupTestCase() {
            if (test.page !== null)
                test.page.destroy()
            test.page = null
        }

        function init() {
            failOnWarning(/.?/)
            DeviceManager.calls = []
            WirelessController.calls = []
            AppSettings.toursQuiet = true
        }

        function panelOf() {
            const panel = findChild(test.page, "addDevicePanel")
            verify(panel !== null)
            return panel
        }

        function test_R12_networkRequestLandsOnTheAddressPageWithASynchronousLoader() {
            test.page.showNetwork()
            const panel = panelOf()
            tryVerify(() => panel.opened)
            tryVerify(() => panel.wireless !== null)
            compare(panel.wireless.mode, 2)
            panel.close()
        }

        function test_R12_networkRequestLandsOnTheAddressPageWithAnAsynchronousLoader() {
            const panel = panelOf()
            const loader = findChild(test.page, "addDeviceLoader")
            verify(loader !== null)
            loader.asynchronous = true
            test.page.showNetwork()
            tryVerify(() => panel.opened)
            tryVerify(() => panel.wireless !== null && panel.wireless.mode === 2)
            panel.close()
            loader.asynchronous = false
        }

        function test_R12_reopeningThePanelForPairingStaysOnTheCodePage() {
            const panel = panelOf()
            test.page.showNetwork()
            tryVerify(() => panel.opened)
            tryVerify(() => panel.wireless !== null)
            compare(panel.wireless.mode, 2)
            panel.close()
            tryVerify(() => !panel.opened)
            tryVerify(() => panel.wireless === null)
            panel.open()
            tryVerify(() => panel.opened)
            tryVerify(() => panel.wireless !== null && panel.wireless.mode === 0)
            panel.close()
        }
    }
}
