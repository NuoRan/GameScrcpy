import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 900
    height: 700

    property var newerHostExtension: ({ name: "Turbo", version: "1.0", reason: "host-api-version",
                                        writtenFor: "2.3.0", updates: true })
    property var olderHostExtension: ({ name: "Turbo", version: "1.0", reason: "host-api-outdated",
                                        writtenFor: "2.0.0", updates: false })

    Loader {
        id: noticeLoader

        source: "../../../src/app/qml/ExtensionCompatibilityDialog.qml"
    }

    SignalSpy {
        id: checked

        signalName: "checkRequested"
    }

    SignalSpy {
        id: extensions

        signalName: "extensionsRequested"
    }

    SignalSpy {
        id: downloaded

        signalName: "downloadRequested"
    }

    TestCase {
        name: "ExtensionCompatibility"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            ExtensionHost.hostVersion = "2.2.1"
            const dialog = noticeLoader.item
            verify(dialog !== null)
            dialog.close()
            dialog.list = []
            checked.target = dialog
            checked.clear()
            extensions.target = dialog
            extensions.clear()
            downloaded.target = dialog
            downloaded.clear()
        }

        function openWith(entry: var): var {
            const dialog = noticeLoader.item
            dialog.list = [entry]
            dialog.open()
            tryVerify(() => dialog.opened)
            return dialog
        }

        function test_R12_anExtensionThatNeedsANewerHostOffersTheReleaseDownload() {
            const dialog = openWith(root.newerHostExtension)
            compare(dialog.title, "“Turbo” does not work with GameScrcpy 2.2.1")
            compare(dialog.subtitle, "Current version 2.2.1")
            compare(dialog.acceptText, "Download")
            compare(dialog.rejectText, "Close")
            compare(dialog.alternativeText, "Check for updates")
            mouseClick(findChild(dialog.footer, "accept"))
            compare(downloaded.count, 1)
            compare(checked.count, 0)
            compare(extensions.count, 0)
            tryVerify(() => !dialog.visible)
        }

        function test_R12_checkingForUpdatesStaysAvailable() {
            const dialog = openWith(root.newerHostExtension)
            mouseClick(findChild(dialog.footer, "alternative"))
            compare(checked.count, 1)
            compare(downloaded.count, 0)
            compare(extensions.count, 0)
            dialog.close()
        }

        function test_R12_withoutUpdatesTheAlternativeOpensExtensions() {
            const dialog = noticeLoader.item
            dialog.list = [{ name: "Turbo", version: "1.0", reason: "host-api-version", writtenFor: "2.3.0",
                             updates: false }]
            dialog.open()
            tryVerify(() => dialog.opened)
            compare(dialog.acceptText, "Download")
            compare(dialog.alternativeText, "Open Extensions")
            mouseClick(findChild(dialog.footer, "alternative"))
            compare(extensions.count, 1)
            compare(checked.count, 0)
            compare(downloaded.count, 0)
            dialog.close()
        }

        function test_R12_anExtensionMadeForAnOlderHostDoesNotOfferTheDownload() {
            const dialog = openWith(root.olderHostExtension)
            compare(dialog.acceptText, "Open Extensions")
            compare(dialog.alternativeText, "")
            mouseClick(findChild(dialog.footer, "accept"))
            compare(extensions.count, 1)
            compare(checked.count, 0)
            compare(downloaded.count, 0)
            tryVerify(() => !dialog.visible)

            dialog.list = [{ name: "Turbo", version: "1.0", reason: "host-api-outdated", writtenFor: "2.0.0",
                             updates: true }]
            dialog.open()
            tryVerify(() => dialog.opened)
            compare(dialog.acceptText, "Check for updates")
            compare(dialog.alternativeText, "Open Extensions")
            mouseClick(findChild(dialog.footer, "accept"))
            compare(checked.count, 1)
            compare(downloaded.count, 0)
            tryVerify(() => !dialog.visible)

            dialog.open()
            tryVerify(() => dialog.opened)
            mouseClick(findChild(dialog.footer, "alternative"))
            compare(extensions.count, 2)
            compare(downloaded.count, 0)
            dialog.close()
        }

        function test_R12_aListThatNeedsANewerHostAnywhereOffersTheDownload() {
            const dialog = noticeLoader.item
            dialog.list = [
                { name: "Old", version: "1.0", reason: "host-api-outdated", writtenFor: "2.0.0", updates: false },
                { name: "Turbo", version: "2.0", reason: "host-api-missing", writtenFor: "", updates: false }
            ]
            dialog.open()
            tryVerify(() => dialog.opened)
            compare(dialog.title, "Some extensions do not work with GameScrcpy 2.2.1")
            compare(dialog.acceptText, "Download")
            compare(dialog.alternativeText, "Open Extensions")
            mouseClick(findChild(dialog.footer, "accept"))
            compare(downloaded.count, 1)
            compare(checked.count, 0)
            compare(extensions.count, 0)
            tryVerify(() => !dialog.visible)
        }
    }
}
