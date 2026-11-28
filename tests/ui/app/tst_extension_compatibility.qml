import QtQuick
import QtTest
import GameScrcpy.App

Item {
    id: root

    width: 900
    height: 700

    property var brokenExtension: ({ name: "Turbo", version: "1.0", reason: "host-api-outdated",
                                     writtenFor: "2.0.0", updates: true })
    property var staleExtension: ({ name: "Turbo", version: "1.0", reason: "extension-outdated",
                                    writtenFor: "2.3.0", updates: false })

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

        function test_R12_anOutdatedHostOffersTheReleaseDownload() {
            const dialog = openWith(root.brokenExtension)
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
            const dialog = openWith(root.brokenExtension)
            mouseClick(findChild(dialog.footer, "alternative"))
            compare(checked.count, 1)
            compare(downloaded.count, 0)
            compare(extensions.count, 0)
            dialog.close()
        }

        function test_R12_withoutUpdatesTheAlternativeOpensExtensions() {
            const dialog = openWith(root.staleExtension)
            compare(dialog.acceptText, "Download")
            compare(dialog.alternativeText, "Open Extensions")
            mouseClick(findChild(dialog.footer, "alternative"))
            compare(extensions.count, 1)
            compare(checked.count, 0)
            compare(downloaded.count, 0)
            dialog.close()
        }
    }
}
