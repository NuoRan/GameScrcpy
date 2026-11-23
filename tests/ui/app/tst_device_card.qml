import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 1200
    height: 700

    TestCase {
        id: test

        name: "DeviceCard"
        when: windowShown

        property var card: null

        function initTestCase() {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/DeviceCard.qml"))
            compare(component.status, Component.Ready, component.errorString())
            test.card = component.createObject(root, {
                width: root.width,
                serial: "A",
                name: "Pixel 8",
                pill: "Ready",
                tone: "ok",
                meta: "Android 14",
                problem: "",
                action: "",
                guide: "",
                help: "",
                stage: -1,
                failed: false,
                connected: false,
                muted: false,
                volume: 1.0,
                transport: 0,
                tunnelOffer: false,
                links: [],
                stats: ({}),
                thumbnail: null,
                capture: null,
                picture: null,
                provided: null,
                transported: null
            })
            verify(test.card !== null)
        }

        function cleanupTestCase() {
            if (test.card !== null)
                test.card.destroy()
            test.card = null
        }

        function init() {
            failOnWarning(/.?/)
            DeviceManager.calls = []
        }

        function test_R10_theCardOffersAppsAndFilesWithoutMirroring() {
            const apps = findChild(test.card, "deviceAppsQuick")
            const files = findChild(test.card, "deviceFilesQuick")
            verify(apps !== null)
            verify(files !== null)
            verify(apps.visible)
            verify(files.visible)
        }
    }
}
