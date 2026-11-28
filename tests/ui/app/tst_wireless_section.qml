import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 480
    height: 640

    Loader {
        id: loader

        width: 420
        active: false
        source: "../../../src/app/qml/WirelessSection.qml"
    }

    TestCase {
        name: "WirelessSection"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            WirelessController.calls = []
            WirelessController.qrText = ""
        }

        function cleanup() {
            loader.active = false
        }

        function test_R12_closingThePanelWhileTheCodeIsShownTakesTheCodeDown() {
            loader.active = true
            tryVerify(() => loader.status === Loader.Ready)
            compare(WirelessController.calls, ["showQrCode"])
            verify(WirelessController.qrText !== "")
            loader.active = false
            tryVerify(() => WirelessController.qrText === "")
            compare(WirelessController.calls, ["showQrCode", "hideQrCode"])
        }

        function test_R12_leavingTheScanTabTakesTheCodeDownAndClosingDoesNotBringItBack() {
            loader.active = true
            tryVerify(() => loader.status === Loader.Ready)
            loader.item.choose(2)
            compare(WirelessController.calls, ["showQrCode", "hideQrCode"])
            loader.active = false
            tryVerify(() => WirelessController.calls.length === 3)
            compare(WirelessController.calls[2], "hideQrCode")
        }
    }
}
