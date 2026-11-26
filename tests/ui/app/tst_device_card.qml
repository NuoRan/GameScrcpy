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
                transported: null,
                watchOnly: false,
                problemDetail: "",
                unavailableFeatures: [],
                connectionStage: null,
                fixes: [],
                lastConnection: null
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

        function test_R11_theRestartSubmenuIsListedInTheMoreMenuAndStaysClosed() {
            const restart = findChild(test.card, "deviceRebootMenu")
            verify(restart !== null)
            verify(!restart.visible)
            compare(restart.count, 3)
            const more = findChild(test.card, "deviceMoreMenu")
            verify(more !== null)
            verify(!more.visible)
            more.open()
            tryVerify(() => more.opened)
            verify(!restart.visible)
            let entry = null
            for (let at = 0; at < more.count; ++at) {
                const item = more.itemAt(at)
                if (item !== null && item.subMenu === restart)
                    entry = item
            }
            verify(entry !== null)
            verify(entry.visible)
            verify(entry.enabled)
            compare(entry.text, "Restart the phone")
            more.close()
            tryVerify(() => !more.visible)
        }

        function test_unavailableFeaturesShowOneLineWithTheReasonsInItsInfo() {
            const line = findChild(test.card, "deviceProblem")
            verify(line !== null)
            verify(!line.visible)
            test.card.unavailableFeatures = ["Sound on the phone needs Android 13 or later",
                                             "Independent displays are turned off on the phone"]
            verify(line.visible)
            const info = findChild(test.card, "deviceProblemInfo")
            verify(info.visible)
            verify(info.info.indexOf("Android 13") >= 0)
            test.card.unavailableFeatures = []
            verify(!line.visible)
        }
    }
}
