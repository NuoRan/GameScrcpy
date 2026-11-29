import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.App
import "../TextFit.js" as TextFit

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
            ProfileLibrary.removeWorks = true
            ProfileLibrary.names = ({})
            ProfileLibrary.openFolderProblem = ""
            Trash.lastProblem = ""
            Trash.lastProblemDetail = ""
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

        function cardsNamed(item: var, name: string, found: var): var {
            if (item.objectName === name)
                found.push(item)
            for (let i = 0; i < item.children.length; ++i)
                test.cardsNamed(item.children[i], name, found)
            return found
        }

        function cardOf(id: string): var {
            return test.cardsNamed(test.page, "profileCard", []).find(card => card.modelData.id === id) ?? null
        }

        function twoCards(): var {
            ProfileLibrary.entries = [
                { id: "racing", name: "Racing", app: "", error: "", controls: 3, readOnly: false, userEdits: 0, origin: "mine", modified: new Date() },
                { id: "puzzle", name: "Puzzle", app: "", error: "", controls: 2, readOnly: false, userEdits: 0, origin: "mine", modified: new Date() }
            ]
            test.page = test.makePage()
            let puzzle = null
            tryVerify(() => (puzzle = test.cardOf("puzzle")) !== null)
            return puzzle
        }

        function test_R12_everyProfileCardIsVisibleInTheGrid() {
            const puzzle = test.twoCards()
            let racing = null
            tryVerify(() => (racing = test.cardOf("racing")) !== null)
            waitForRendering(test.page)
            const list = findChild(test.page, "profilesList")
            verify(list !== null)
            const numbers = "racing " + racing.width + "x" + racing.height
                            + " contentHeight " + racing.contentHeight
                            + " implicitHeight " + racing.implicitHeight
                            + "; puzzle " + puzzle.width + "x" + puzzle.height
                            + " contentHeight " + puzzle.contentHeight
                            + " implicitHeight " + puzzle.implicitHeight
            verify(racing.height > 0, numbers)
            verify(puzzle.height > 0, numbers)
            verify(racing.contentHeight > 0, numbers)
            verify(puzzle.contentHeight > 0, numbers)
            compare(racing.parent, puzzle.parent)
            verify(racing.x + racing.width <= puzzle.x || puzzle.x + puzzle.width <= racing.x
                   || racing.y + racing.height <= puzzle.y || puzzle.y + puzzle.height <= racing.y,
                   "cards overlap: " + numbers)
            const where = racing.mapToItem(list, 0, 0)
            verify(where.y >= 0 && where.y + racing.height <= list.height,
                   "racing sits at " + where.y + ".." + (where.y + racing.height)
                   + " of " + list.height + ": " + numbers)
        }

        function test_R12_aProfileCardWorksFromTheKeyboard() {
            const puzzle = test.twoCards()
            const chosenBefore = test.page.chosen
            verify(chosenBefore !== "")
            verify(chosenBefore !== "puzzle")
            puzzle.forceActiveFocus(Qt.TabFocusReason)
            tryVerify(() => puzzle.activeFocus)
            compare(test.page.chosen, chosenBefore)
            keyClick(Qt.Key_Return)
            compare(test.page.chosen, "puzzle")
            test.page.chosen = ""
            keyClick(Qt.Key_Space)
            compare(test.page.chosen, "puzzle")
        }

        function test_R12_aProfileCardOpensItsMenuFromTheKeyboard() {
            const puzzle = test.twoCards()
            const menu = findChild(test.page, "profileMenu")
            verify(menu !== null)
            puzzle.forceActiveFocus(Qt.TabFocusReason)
            tryVerify(() => puzzle.activeFocus)
            keyClick(Qt.Key_Menu)
            tryVerify(() => menu.opened)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !menu.visible)
            keyClick(Qt.Key_F10, Qt.ShiftModifier)
            tryVerify(() => menu.opened)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !menu.visible)
        }

        function test_R12_aProfilesFolderThatCannotBeOpenedSaysSo() {
            const puzzle = test.twoCards()
            ProfileLibrary.openFolderProblem = "The profiles folder could not be opened"
            ProfileLibrary.calls = []
            const told = []
            test.page.notify.connect((message, tone) => told.push({ message: message, tone: tone }))
            const menu = findChild(test.page, "profileMenu")
            verify(menu !== null)
            test.page.openMenu(puzzle.modelData, puzzle, Qt.point(8, 8))
            tryVerify(() => menu.opened)
            const item = findChild(menu.contentItem, "openProfilesFolder")
            verify(item !== null)
            item.triggered()
            compare(ProfileLibrary.calls.filter(call => call.call === "openFolder").length, 1)
            compare(told.length, 1)
            compare(told[0].message, "The profiles folder could not be opened")
            compare(told[0].tone, "warn")

            tryVerify(() => !menu.opened)
            ProfileLibrary.openFolderProblem = ""
            test.page.openMenu(puzzle.modelData, puzzle, Qt.point(8, 8))
            tryVerify(() => menu.opened)
            item.triggered()
            compare(told.length, 1)
        }

        function test_R12_searchingForNoProfileSaysSoAndClearsInOneClick() {
            test.twoCards()
            const search = findChild(test.page, "profilesSearch")
            verify(search !== null)
            const list = findChild(test.page, "profilesList")
            verify(list !== null)
            const noMatches = findChild(test.page, "noMatches")
            verify(noMatches !== null)
            compare(noMatches.visible, false)
            search.text = "zzz"
            tryVerify(() => noMatches.visible)
            compare(noMatches.text, "No profile matches “zzz”.")
            compare(noMatches.Accessible.name, noMatches.text)
            compare(noMatches.Accessible.role, Accessible.StaticText)
            const where = noMatches.mapToItem(list, 0, 0)
            verify(where.y >= 0)
            verify(where.y + noMatches.height <= list.height)
            const clear = findChild(search, "clear")
            verify(clear !== null && clear.visible)
            mouseClick(clear)
            compare(search.text, "")
            tryVerify(() => !noMatches.visible)
        }

        function test_R12_aFailedDeletionIsExplainedOnItsOwnCard() {
            ProfileLibrary.entries = [
                { id: "racing", name: "Racing", app: "", error: "", controls: 3, readOnly: false, userEdits: 0, origin: "mine", modified: new Date() },
                { id: "puzzle", name: "Puzzle", app: "", error: "", controls: 2, readOnly: false, userEdits: 0, origin: "mine", modified: new Date() }
            ]
            ProfileLibrary.removeWorks = false
            Trash.lastProblem = "Racing is open in another window"
            Trash.lastProblemDetail = "EBUSY profiles/racing.json"
            test.page = test.makePage()
            let racing = null
            let puzzle = null
            tryVerify(() => (racing = test.cardOf("racing")) !== null && (puzzle = test.cardOf("puzzle")) !== null)
            test.page.confirmRemoval(racing.modelData)
            compare(test.page.failure, "")
            const alert = findChild(racing, "profileRemovalProblem")
            verify(alert !== null)
            tryVerify(() => alert.visible)
            compare(alert.title, "Racing is open in another window")
            compare(alert.technicalDetail, "EBUSY profiles/racing.json")
            verify(!findChild(puzzle, "profileRemovalProblem").visible)

            Trash.lastProblem = ""
            Trash.lastProblemDetail = ""
            compare(alert.title, "Could not delete Racing.")
            compare(alert.technicalDetail, "")

            ProfileLibrary.removeWorks = true
            test.page.confirmRemoval(racing.modelData)
            tryVerify(() => !alert.visible)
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

        function test_R12_profileCardsKeepTheirTextInside() {
            ProfileLibrary.entries = [
                { id: "racing", name: "Racing", app: "com.example.racing", error: "", controls: 3, readOnly: false,
                  userEdits: 0, origin: "mine", modified: new Date() },
                { id: "long", name: "A profile with a name far too long for any card in the grid", app: "", error: "",
                  controls: 12, readOnly: true, userEdits: 2, origin: "community", modified: new Date() }
            ]
            DeviceManager.mirrors = [{ serial: "A1", name: "Pixel 8", profileName: "Racing", profileId: "racing" }]
            test.page = test.makePage()
            try {
                for (const language of ["zh_CN", "en"]) {
                    verify(TestLanguage.use(language))
                    tryVerify(() => test.cardOf("long") !== null)
                    waitForRendering(test.page)
                    compare(TextFit.overflows(test.page), [], language)
                }
            } finally {
                TestLanguage.use("en")
            }
        }

        function test_R12_duplicatingAContributedProfileAsksForItsName() {
            ProfileLibrary.entries = [
                { id: "ext-racing", name: "Racing", app: "", error: "", controls: 3, readOnly: true,
                  userEdits: 0, origin: "community", modified: new Date() }
            ]
            ProfileLibrary.calls = []
            test.page = test.makePage()
            test.page.chosen = "ext-racing"
            const detail = findChild(test.page, "profileDetail")
            let copy = null
            tryVerify(() => detail.visible && (copy = findChild(test.page, "copyToMineDialog")) !== null)
            const button = findChild(test.page, "duplicate")
            verify(button !== null)
            verify(button.enabled)
            compare(button.text, "Copy to mine")
            button.clicked()
            tryVerify(() => copy.opened)
            verify(copy.nameEditable)
            compare(copy.source, "ext-racing")
            compare(copy.sourceName, "Racing")
            compare(ProfileLibrary.calls, [])
            copy.confirmed("profile", "ext-racing", "My Racing")
            compare(ProfileLibrary.calls.length, 1)
            compare(ProfileLibrary.calls[0].call, "duplicate")
            compare(ProfileLibrary.calls[0].id, "ext-racing")
            compare(ProfileLibrary.calls[0].name, "My Racing")
            compare(test.page.failure, "")
        }

        function test_R12_duplicatingAProfileOfMineKeepsItsName() {
            ProfileLibrary.entries = [
                { id: "racing", name: "Racing", app: "", error: "", controls: 3, readOnly: false,
                  userEdits: 0, origin: "mine", modified: new Date() }
            ]
            ProfileLibrary.calls = []
            test.page = test.makePage()
            test.page.chosen = "racing"
            const detail = findChild(test.page, "profileDetail")
            let copy = null
            tryVerify(() => detail.visible && (copy = findChild(test.page, "copyToMineDialog")) !== null)
            const button = findChild(test.page, "duplicate")
            verify(button !== null)
            verify(button.enabled)
            compare(button.text, "Duplicate")
            button.clicked()
            verify(!copy.opened)
            compare(ProfileLibrary.calls.length, 1)
            compare(ProfileLibrary.calls[0].call, "duplicate")
            compare(ProfileLibrary.calls[0].id, "racing")
            verify(ProfileLibrary.calls[0].name === undefined)
            compare(test.page.failure, "")
        }

        function test_R12_theCopyIsAnnouncedUnderTheNameItWasSavedAs() {
            ProfileLibrary.entries = [
                { id: "ext-racing", name: "Racing", app: "", error: "", controls: 3, readOnly: true,
                  userEdits: 0, origin: "community", modified: new Date() }
            ]
            ProfileLibrary.calls = []
            ProfileLibrary.names = { dup: "Racing (2)" }
            test.page = test.makePage()
            const told = []
            test.page.notify.connect(message => told.push(message))
            test.page.chosen = "ext-racing"
            const detail = findChild(test.page, "profileDetail")
            let copy = null
            tryVerify(() => detail.visible && (copy = findChild(test.page, "copyToMineDialog")) !== null)
            const button = findChild(test.page, "duplicate")
            verify(button !== null)
            button.clicked()
            tryVerify(() => copy.opened)
            copy.confirmed("profile", "ext-racing", "Racing")
            compare(told, ["Copied Racing (2) to your profiles"])
        }

        function test_R12_theDeletedViewShowsNoDetailPanel() {
            ProfileLibrary.entries = [
                { id: "racing", name: "Racing", app: "", error: "", controls: 3, readOnly: false,
                  userEdits: 0, origin: "mine", modified: new Date() }
            ]
            test.page = test.makePage()
            const detail = findChild(test.page, "profileDetail")
            verify(detail !== null)
            verify(test.page.chosen !== "")
            verify(detail.visible)
            test.page.filter = "deleted"
            tryVerify(() => !detail.visible)
            test.page.filter = "mine"
            tryVerify(() => detail.visible)
        }
    }
}
