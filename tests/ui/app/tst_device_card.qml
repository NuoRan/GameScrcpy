import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App
import "../TextFit.js" as TextFit

Item {
    id: root

    width: 1200
    height: 700

    TestCase {
        id: test

        name: "DeviceCard"
        when: windowShown

        property var card: null

        function createCard() {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/DeviceCard.qml"))
            compare(component.status, Component.Ready, component.errorString())
            return component.createObject(root, {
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
        }

        function initTestCase() {
            test.card = createCard()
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

        function test_R12_theMenusAreBuiltOnlyWhenTheyAreOpened() {
            const card = createCard()
            verify(card !== null)
            compare(findChild(card, "deviceMoreMenu"), null)
            compare(findChild(card, "deviceProfileMenu"), null)
            const button = findChild(card, "deviceMore")
            verify(button !== null)
            mouseClick(button)
            tryVerify(() => findChild(card, "deviceMoreMenu") !== null, 5000)
            const menu = findChild(card, "deviceMoreMenu")
            tryVerify(() => menu.opened, 5000)
            menu.close()
            tryVerify(() => !menu.visible, 5000)
            compare(findChild(card, "deviceMoreMenu"), menu)
            card.destroy()
        }

        function test_R11_theRestartSubmenuIsListedInTheMoreMenuAndStaysClosed() {
            compare(findChild(test.card, "deviceMoreMenu"), null)
            const button = findChild(test.card, "deviceMore")
            verify(button !== null)
            mouseClick(button)
            tryVerify(() => findChild(test.card, "deviceMoreMenu") !== null)
            const more = findChild(test.card, "deviceMoreMenu")
            verify(more !== null)
            tryVerify(() => more.opened)
            const restart = findChild(more, "deviceRebootMenu")
            verify(restart !== null)
            compare(restart.count, 3)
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

        function test_R12_onlyTheCurrentLayoutIsBuiltAndOnlyItShowsUnavailableFeatures() {
            verify(findChild(test.card, "deviceSummary") !== null)
            test.card.unavailableFeatures = [
                { feature: "Sound", reason: "Android 13", sentence: "Sound on the phone needs Android 13 or later" }
            ]
            verify(test.card.showUnavailable())
            verify(shownChild(test.card, "deviceProblem") !== null)
            test.card.row = true
            tryVerify(() => findChild(test.card, "deviceSummary") === null)
            verify(!test.card.showUnavailable())
            test.card.row = false
            tryVerify(() => findChild(test.card, "deviceSummary") !== null)
            test.card.unavailableFeatures = []
        }

        function test_R12_aFailedCardKeepsTheMirrorButtonAndRetriesFromIt() {
            test.card.failed = true
            const mirror = shownChild(test.card, "deviceMirror")
            verify(mirror !== null)
            const state = findChild(test.card, "device.mirror")
            verify(state !== null)
            state.calls = []
            mirror.clicked()
            compare(state.calls.length, 1)
            compare(state.calls[0].call, "device.mirror")
            compare(state.calls[0].target, "A")
            verify(shownChild(test.card, "deviceProblemDetail") === null)
            test.card.failed = false
        }

        function test_R12_everyCardStateKeepsItsTextInsideAtTheNarrowestWidths_data() {
            return [
                { tag: "connecting", disabled: ["device.mirror", "device.showWindow"],
                  values: { stage: 1, connected: false, failed: false, pill: "Connecting", tone: "live" } },
                { tag: "mirroring", disabled: ["device.mirror", "device.cancel"],
                  values: { stage: -1, connected: true, failed: false, pill: "Mirroring", tone: "live" } },
                { tag: "failed", disabled: ["device.showWindow", "device.cancel"],
                  values: { stage: -1, connected: false, failed: true, tunnelOffer: true, pill: "Picture did not appear",
                            tone: "bad",
                            problemDetail: "adb: device offline (error 7)",
                            fixes: [{ id: "retry", title: "Reconnect over USB", kind: 0 },
                                    { id: "restart", title: "Restart the adb server", kind: 1 },
                                    { id: "help", title: "Why does this happen?", kind: 2 }] } }
            ]
        }

        function test_R12_everyCardStateKeepsItsTextInsideAtTheNarrowestWidths(data) {
            const plain = { stage: -1, connected: false, failed: false, tunnelOffer: false, problemDetail: "", fixes: [],
                            row: false, pill: "Ready", tone: "ok", links: [], name: "Pixel 8" }
            Commands.disabled = data.disabled
            test.card.name = "Galaxy S24 Ultra"
            test.card.links = [{ serial: "A", wireless: true, chosen: true }]
            try {
                for (const shape of [{ row: false, width: Theme.size.bentoMin }, { row: true, width: 560 }]) {
                    test.card.row = shape.row
                    test.card.width = shape.width
                    for (const key in data.values)
                        test.card[key] = data.values[key]
                    for (const language of ["zh_CN", "en"]) {
                        verify(TestLanguage.use(language))
                        waitForRendering(test.card)
                        compare(TextFit.overflows(test.card), [], data.tag + " " + language + " " + shape.width)
                        const actions = shownChild(test.card, "deviceActions")
                        verify(actions !== null)
                        const at = actions.mapToItem(test.card.contentItem, 0, 0)
                        verify(at.x + actions.width <= test.card.availableWidth + 1,
                               data.tag + " " + language + " " + shape.width + ": " + at.x + "+" + actions.width + " > "
                               + test.card.availableWidth)
                    }
                }
            } finally {
                TestLanguage.use("en")
                Commands.disabled = []
                for (const key in plain)
                    test.card[key] = plain[key]
                test.card.width = root.width
            }
        }

        function test_R12_aConnectingCardShowsOnlyTheCurrentStep() {
            test.card.width = Theme.size.bentoMin
            test.card.stage = 1
            try {
                const stages = shownChild(test.card, "deviceStages")
                verify(stages !== null)
                compare(findChild(stages, "stepName").text, stages.steps[1])
                const at = stages.mapToItem(test.card.contentItem, 0, 0)
                verify(at.x + stages.width <= test.card.availableWidth + 1)
                const track = findChild(stages, "stepTrack")
                verify(track.x + track.width <= stages.width + 1)
            } finally {
                test.card.stage = -1
                test.card.width = root.width
            }
        }
    }
}
