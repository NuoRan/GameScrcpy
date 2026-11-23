import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 900
    height: 700

    Loader {
        id: loader

        width: parent.width
        height: parent.height
        source: "../../../src/app/qml/SettingsSaveBar.qml"
    }

    TestCase {
        name: "SettingsSaveBar"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            AppSettings.saveProblem = ""
            AppSettings.retries = 0
        }

        function test_r10TheBarNamesTheReasonAndTriesAgain() {
            const bar = loader.item
            verify(bar !== null)
            verify(!bar.visible)

            AppSettings.saveProblem = "another program is using the file"
            tryVerify(() => bar.visible)
            const message = findChild(bar, "message")
            verify(message !== null)
            compare(message.text, "Settings could not be saved: another program is using the file. "
                                  + "Changes will be lost when GameScrcpy closes.")

            const retry = findChild(bar, "retry")
            verify(retry !== null)
            compare(retry.text, "Try again")
            mouseClick(retry)
            compare(AppSettings.retries, 1)

            AppSettings.saveProblem = ""
            tryVerify(() => !bar.visible)
        }
    }
}
