import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App

Item {
    id: root

    width: 1100
    height: 700

    TestCase {
        id: test

        name: "ProfilesPage"
        when: windowShown

        property var page: null

        function makePage(): var {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/ProfilesPage.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const item = component.createObject(root, { width: root.width, height: root.height })
            verify(item !== null)
            return item
        }

        function init() {
            failOnWarning(/.?/)
            AppSettings.toursQuiet = true
            ProfileLibrary.entries = []
            DeviceManager.mirrors = []
        }

        function cleanup() {
            if (test.page !== null)
                test.page.destroy()
            test.page = null
            DeviceManager.mirrors = []
            AppSettings.toursQuiet = false
        }

        function test_R12_theInUseBarShowsWhileAPhoneIsMirrored() {
            ProfileLibrary.entries = [{ id: "racing", name: "Racing", app: "", error: "", controls: 3, readOnly: false, userEdits: 0, origin: "mine", modified: new Date() }]
            DeviceManager.mirrors = [{ serial: "A1", name: "Pixel 8", profileName: "Racing", profileId: "racing" }]
            test.page = test.makePage()
            const bar = findChild(test.page, "profilesInUse")
            verify(bar !== null)
            tryVerify(() => bar.visible && bar.height > 0)
            verify(bar.parent.height > bar.height)
            DeviceManager.mirrors = []
            tryVerify(() => !bar.visible)
            compare(bar.parent.height, 0)
        }

        function test_R12_aDeletedProfileCardIsAsTallAsItsThumbnail() {
            Trash.items.clear()
            Trash.items.append({ id: "t1", kind: "profile", name: "Racing", owner: "", deletedAt: new Date() })
            test.page = test.makePage()
            test.page.filter = "deleted"
            let card = null
            tryVerify(() => (card = findChild(test.page, "deletedItem")) !== null)
            tryVerify(() => card.height > card.topPadding + card.bottomPadding)
            verify(card.availableHeight >= Theme.size.deletedThumbHeight)
            Trash.items.clear()
        }
    }
}
