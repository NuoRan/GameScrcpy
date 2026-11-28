import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App

Item {
    id: root

    width: 1000
    height: 800

    Loader {
        id: loader

        source: "../../../src/app/qml/GuideOverlay.qml"
    }

    TestCase {
        id: test

        name: "GuideOverlay"
        when: windowShown

        function settle() {
            tryVerify(() => !loader.item.enter.running)
            tryVerify(() => !loader.item.exit.running)
        }

        function dotsOf(): var {
            const found = []
            const walk = item => {
                for (const child of item.children) {
                    if (child.objectName === "guideDot")
                        found.push(child)
                    walk(child)
                }
            }
            walk(loader.item.contentItem)
            return found.sort((a, b) => a.index - b.index)
        }

        function init() {
            failOnWarning(/.?/)
            AppSettings.setupGuideMarks = 0
            AppSettings.setupGuideShown = false
            DeviceManager.leadDevice = ({})
            Commands.calls = []
            loader.item.close()
        }

        function cleanup() {
            DeviceManager.leadDevice = ({})
            loader.item.close()
        }

        function test_R12_connectLaterAndEscapeDoNotMarkTheGuideShown() {
            const guide = loader.item
            DeviceManager.leadDevice = ({ state: "ready", name: "Phone", serial: "S1", connection: "USB", android: "14" })
            guide.show(2, "plain", "")
            tryVerify(() => guide.opened)
            settle()
            const back = findChild(guide.contentItem, "guideBack")
            verify(back !== null)
            tryVerify(() => back.visible)
            compare(back.text, "Connect later")
            mouseClick(back)
            tryVerify(() => !guide.visible)
            compare(AppSettings.setupGuideMarks, 0)

            guide.show(2, "plain", "")
            tryVerify(() => guide.opened)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !guide.visible)
            compare(AppSettings.setupGuideMarks, 0)
            compare(AppSettings.setupGuideShown, false)
        }

        function test_R12_skippingAndFinishingMarkTheGuideShown() {
            const guide = loader.item
            guide.show(0, "plain", "")
            tryVerify(() => guide.opened)
            settle()
            const skip = findChild(guide.contentItem, "guideSkip")
            verify(skip !== null)
            tryVerify(() => skip.visible)
            mouseClick(skip)
            tryVerify(() => !guide.visible)
            compare(AppSettings.setupGuideMarks, 1)
            compare(AppSettings.setupGuideShown, true)

            guide.show(2, "plain", "")
            tryVerify(() => guide.opened)
            settle()
            const next = findChild(guide.contentItem, "guideNext")
            tryVerify(() => next.visible)
            compare(next.text, "Done")
            mouseClick(next)
            tryVerify(() => !guide.visible)
            compare(AppSettings.setupGuideMarks, 2)

            DeviceManager.leadDevice = ({ state: "ready", name: "Phone", serial: "S2", connection: "USB", android: "14" })
            guide.show(2, "plain", "")
            tryVerify(() => guide.opened)
            settle()
            tryVerify(() => findChild(guide.contentItem, "guideNext").text === "Start mirroring")
            mouseClick(findChild(guide.contentItem, "guideNext"))
            tryVerify(() => !guide.visible)
            compare(AppSettings.setupGuideMarks, 3)
            compare(Commands.calls.length, 1)
            compare(Commands.calls[0][0], "device.mirror")
            compare(Commands.calls[0][1], "S2")
        }

        function test_R12_openingTheGuideFocusesThePrimaryButton() {
            const guide = loader.item
            guide.show(0, "plain", "")
            tryVerify(() => guide.opened)
            tryVerify(() => {
                const focus = root.Window.window.activeFocusItem
                return focus !== null && focus.objectName === "guideNext"
            })
            guide.finish()
            tryVerify(() => !guide.visible)
        }

        function test_R12_theStepsPageKeepsTheBrandChipsAndStepRowsInTheFocusChain() {
            const guide = loader.item
            guide.show(1, "plain", "")
            tryVerify(() => guide.opened)
            settle()
            tryVerify(() => findChild(guide.contentItem, "guideVendor") !== null
                      && findChild(guide.contentItem, "guideVendor").visible)

            const seen = []
            let item = findChild(guide.contentItem, "guideSkip")
            verify(item !== null)
            for (let i = 0; i < 30 && item !== null; ++i) {
                item = item.nextItemInFocusChain(true)
                if (item === null)
                    break
                seen.push(item)
            }
            const names = seen.map(entry => entry.objectName ?? "")
            verify(names.indexOf("guideVendor") >= 0)
            verify(names.indexOf("guideStep") >= 0)
            verify(names.indexOf("guideBack") >= 0)
            verify(names.indexOf("guideNext") >= 0)

            guide.finish()
            tryVerify(() => !guide.visible)
        }

        function test_R12_theFooterDotsMatchThePage() {
            const guide = loader.item
            guide.show(1, "plain", "")
            tryVerify(() => guide.opened)
            const dots = dotsOf()
            compare(dots.length, 3)
            verify(!dots[0].lit && dots[1].lit && !dots[2].lit)
            tryVerify(() => dots[0].width === Theme.size.tourDot)
            tryVerify(() => dots[1].width === Theme.size.tourDotActive)
            tryVerify(() => dots[2].width === Theme.size.tourDot)
            guide.finish()
            tryVerify(() => !guide.visible)
        }
    }
}
