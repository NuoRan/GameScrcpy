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
                lastConnection: null,
                profileId: "",
                profileName: ""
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

        function shownChild(item, name) {
            if (item.objectName === name && item.visible)
                return item
            for (let index = 0; index < item.children.length; ++index) {
                const found = shownChild(item.children[index], name)
                if (found !== null)
                    return found
            }
            return null
        }

        function test_R10_theCardOffersAppsAndFilesWithoutMirroring() {
            verify(shownChild(test.card, "deviceAppsQuick") !== null)
            verify(shownChild(test.card, "deviceFilesQuick") !== null)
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
            verify(shownChild(test.card, "deviceProblem") === null)
            test.card.unavailableFeatures = [
                { feature: "Sound", reason: "Android 13", sentence: "Sound on the phone needs Android 13 or later" },
                { feature: "Displays", reason: "Off", sentence: "Independent displays are turned off on the phone" }
            ]
            const line = shownChild(test.card, "deviceProblem")
            verify(line !== null)
            verify(line.text.indexOf("2") >= 0)
            const info = shownChild(test.card, "deviceProblemInfo")
            verify(info !== null)
            verify(info.Accessible.description.indexOf("Android 13") >= 0)
            verify(info.Accessible.description.indexOf("Independent displays") >= 0)
            test.card.unavailableFeatures = []
            verify(!line.visible)
        }

        function test_R12_aFailedCardKeepsTheMirrorButtonAndRetriesFromIt() {
            test.card.failed = true
            const mirror = findChild(test.card, "deviceMirror")
            verify(mirror !== null)
            verify(mirror.visible)
            const state = findChild(test.card, "device.mirror")
            verify(state !== null)
            state.calls = []
            mirror.clicked()
            compare(state.calls.length, 1)
            compare(state.calls[0].call, "device.mirror")
            compare(state.calls[0].target, "A")
            const detail = findChild(test.card, "deviceProblemDetail")
            verify(detail !== null)
            verify(!detail.visible)
            test.card.failed = false
        }
    }
}
