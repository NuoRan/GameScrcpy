import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: root

    width: 900
    height: 640

    QtObject {
        id: store

        property var seen: []
        property bool toursQuiet: false
        property var holding: []
        property var wholeHolding: []
        property int postponed: 0
        property bool welcomeDue: true

        readonly property bool toursRunning: store.holding.length > 0
        readonly property bool wholeTourRunning: store.wholeHolding.length > 0

        signal toursChanged()

        function tourSeen(key) {
            return store.seen.indexOf(key) >= 0
        }

        function markTourSeen(key) {
            if (store.seen.indexOf(key) < 0)
                store.seen.push(key)
            store.toursChanged()
        }

        function tourChapterSeen(tour, chapter) {
            return store.tourSeen(tour) || store.seen.indexOf(tour + "/" + chapter) >= 0
        }

        function markTourChapterSeen(tour, chapter) {
            if (!store.tourChapterSeen(tour, chapter))
                store.seen.push(tour + "/" + chapter)
            store.toursChanged()
        }

        function markTourChaptersSeen(tour) {
            store.seen = store.seen.filter(each => !each.startsWith(tour + "/"))
            store.markTourSeen(tour)
        }

        function holdTour(tour, running, wholeApp) {
            store.holding = store.holding.filter(each => each !== tour)
            store.wholeHolding = store.wholeHolding.filter(each => each !== tour)
            if (running) {
                store.holding = store.holding.concat([tour])
                if (wholeApp === true)
                    store.wholeHolding = store.wholeHolding.concat([tour])
            }
        }

        function postponeWelcomeTour() {
            store.postponed += 1
            if (store.postponed >= 2)
                store.welcomeDue = false
        }
    }

    Item {
        id: page

        anchors.fill: parent

        Button {
            id: spot

            objectName: "spot"
            x: 40
            y: 40
            width: 160
            height: 48
            property int clicks: 0
            text: "Pair"
            onClicked: spot.clicks += 1
        }

        TextInput {
            id: pageField

            objectName: "pageField"
            x: 40
            y: 120
            width: 160
            height: 32
        }

        Item {
            id: other

            x: 420
            y: 380
            width: 220
            height: 120
            property int clicks: 0

            MouseArea {
                anchors.fill: parent
                onClicked: other.clicks += 1
            }
        }
    }

    Loader {
        id: loader

        anchors.fill: parent
        source: "../../../src/app/qml/TourOverlay.qml"
    }

    Connections {
        target: loader.item

        function onStarted() {
            test.placedAtStart = test.placed
        }
    }

    TestCase {
        id: test

        name: "TourOverlay"
        when: windowShown

        property bool actionDone: false
        property int placed: 0
        property int placedAtStart: -1

        readonly property var overlay: loader.item

        function init() {
            failOnWarning(/.?/)
            Theme.reducedMotion = true
            overlay.startWhen = false
            overlay.cancel()
            overlay.wholeApp = false
            overlay.contentsOpen = false
            loader.anchors.topMargin = 0
            loader.visible = true
            pageField.focus = false
            test.actionDone = false
            test.placed = 0
            test.placedAtStart = -1
            store.seen = []
            store.toursQuiet = false
            store.holding = []
            store.wholeHolding = []
            store.postponed = 0
            store.welcomeDue = true
            spot.x = 40
            spot.y = 40
            spot.clicks = 0
            other.clicks = 0
            other.visible = true
            overlay.tourKey = "devices"
            overlay.settings = store
            overlay.steps = [
                { target: spot, text: "Plug the phone in" },
                { target: other, text: "Press Mirroring" }
            ]
            overlay.advance = Qt.binding(function() {
                return test.actionDone && overlay.step === 0
            })
        }

        function test_theCutOutFollowsTheTarget() {
            overlay.start()
            verify(overlay.running)
            compare(overlay.step, 0)
            compare(overlay.hole.x, 40)
            compare(overlay.hole.y, 40)
            compare(overlay.hole.width, 160)
            compare(overlay.hole.height, 48)
            compare(findChild(overlay, "sentence").text, "Plug the phone in")
            compare(findChild(overlay, "chapter").text, "1 / 2")

            spot.x = 120
            spot.y = 200
            tryVerify(() => overlay.hole.x === 120 && overlay.hole.y === 200)
            tryVerify(() => overlay.hole.width === 160 && overlay.hole.height === 48)
        }

        function test_R12_theCutOutCoversOnlyTheVisiblePartOfATallTarget() {
            const view = createTemporaryQmlObject('import QtQuick\nFlickable { x: 20; y: 30; width: 248; height: 300; '
                                                  + 'clip: true; contentHeight: 20000; Item { objectName: "column"; '
                                                  + 'width: 248; height: 20000 } }', page)
            const column = findChild(view, "column")
            verify(column !== null)
            overlay.steps = [{ target: column, text: "The components" }]
            overlay.start()
            verify(overlay.running)
            compare(overlay.hole.x, 20)
            compare(overlay.hole.y, 30)
            compare(overlay.hole.width, 248)
            compare(overlay.hole.height, 300)
            overlay.cancel()
            view.destroy()
        }

        function test_R12_theCutOutFollowsATargetWhoseParentMoves() {
            const holder = createTemporaryQmlObject('import QtQuick\nItem { x: 60; y: 70; width: 300; height: 100; '
                                                    + 'Item { objectName: "held"; x: 10; y: 20; width: 120; height: 40 } }', page)
            const held = findChild(holder, "held")
            verify(held !== null)
            overlay.steps = [{ target: held, text: "The capsule" }]
            overlay.start()
            verify(overlay.running)
            compare(overlay.hole.x, 70)
            compare(overlay.hole.y, 90)
            holder.x = 200
            holder.y = 10
            tryVerify(() => overlay.hole.x === 210 && overlay.hole.y === 30)
            compare(overlay.hole.width, 120)
            compare(overlay.hole.height, 40)
            overlay.cancel()
            holder.destroy()
        }

        function test_clicksOutsideTheCutOutDoNothing() {
            overlay.start()
            mouseClick(other, 10, 10, Qt.LeftButton, Qt.NoModifier)
            compare(other.clicks, 0)
            mouseClick(spot, 10, 10, Qt.LeftButton, Qt.NoModifier)
            compare(spot.clicks, 1)
        }

        function test_onlyTheRealActionMovesOn() {
            overlay.start()
            compare(overlay.step, 0)
            wait(20)
            compare(overlay.step, 0)

            test.actionDone = true
            tryCompare(overlay, "step", 1)
            tryCompare(findChild(overlay, "sentence"), "text", "Press Mirroring")
            compare(findChild(overlay, "chapter").text, "2 / 2")
            verify(overlay.running)
            wait(20)
            compare(overlay.step, 1)

            overlay.skip()
            compare(overlay.running, false)
            compare(store.seen, ["devices"])
        }

        function test_laterEndsAPageTourWithoutRememberingIt() {
            overlay.start()
            compare(findChild(overlay, "skip"), null)
            const later = findChild(overlay, "later")
            verify(later.visible)
            mouseClick(later)
            compare(overlay.running, false)
            compare(store.seen, [])
        }

        function test_escapeSkipsTheTour() {
            overlay.start()
            verify(overlay.running)
            keyClick(Qt.Key_Escape)
            compare(overlay.running, false)
            compare(store.seen, ["devices"])
        }

        function test_aStepWithoutItsPlaceWaitsForIt() {
            overlay.steps = [
                { target: null, text: "Nothing here" },
                { target: spot, text: "Now something" }
            ]
            overlay.start()
            wait(50)
            compare(overlay.step, 0)
            verify(overlay.missing)
            overlay.forward()
            compare(overlay.step, 1)
            compare(overlay.hole.width, 160)
            compare(findChild(overlay, "sentence").text, "Now something")
        }

        function test_aTargetThatIsHiddenWaitsUntilItShows() {
            overlay.steps = [
                { target: other, text: "Hidden place" },
                { target: spot, text: "Visible place" }
            ]
            other.visible = false
            overlay.start()
            wait(50)
            compare(overlay.step, 0)
            verify(overlay.missing)
            other.visible = true
            tryVerify(() => overlay.hole.x === 420 && overlay.hole.width === 220)
            compare(overlay.step, 0)
        }

        function test_aModalHidesTheTourWithoutEndingIt() {
            overlay.start()
            verify(overlay.visible)
            store.toursQuiet = true
            verify(!overlay.visible)
            verify(overlay.running)
            store.toursQuiet = false
            verify(overlay.visible)
            compare(overlay.step, 0)
        }

        function test_theTourOnlyComesByItselfOnce() {
            overlay.startWhen = true
            tryVerify(() => overlay.running)
            overlay.skip()
            compare(store.seen, ["devices"])

            overlay.startWhen = false
            overlay.startWhen = true
            wait(20)
            verify(!overlay.running)
        }

        function test_noTourStartsWhileAModalIsOpen() {
            store.toursQuiet = true
            overlay.startWhen = true
            wait(20)
            verify(!overlay.running)

            store.toursQuiet = false
            overlay.startWhen = false
            overlay.startWhen = true
            tryVerify(() => overlay.running)
        }

        function test_theTourMeasuresFromWhatTheTurnLeftBehind() {
            overlay.startWhen = true
            test.placed = 3
            tryVerify(() => overlay.running)
            compare(test.placedAtStart, 3)
        }

        function test_aHiddenPageKeepsItsTourForLater() {
            loader.visible = false
            overlay.startWhen = true
            wait(50)
            verify(!overlay.running)
            compare(store.seen, [])

            loader.visible = true
            tryVerify(() => overlay.running)
            compare(overlay.step, 0)
            tryVerify(() => overlay.hole.width === 160)
        }

        function test_leavingThePageMidwayDoesNotUseUpTheTour() {
            overlay.startWhen = true
            tryVerify(() => overlay.running)
            loader.visible = false
            verify(!overlay.running)
            compare(store.seen, [])

            loader.visible = true
            tryVerify(() => overlay.running)
            compare(overlay.step, 0)
        }

        function test_aTargetThatShowsUpLateIsWaitedFor() {
            other.visible = false
            overlay.steps = [
                { target: other, text: "Late place" },
                { target: spot, text: "Next place" }
            ]
            overlay.start()
            wait(200)
            compare(overlay.step, 0)
            verify(overlay.missing)

            other.visible = true
            tryVerify(() => overlay.hole.x === 420 && overlay.hole.width === 220)
            compare(overlay.step, 0)
        }

        function test_aModalHidesTheTourAndTheStepWaitsForItsPlace() {
            other.visible = false
            overlay.steps = [
                { target: other, text: "Late place" },
                { target: spot, text: "Next place" }
            ]
            overlay.start()
            store.toursQuiet = true
            verify(!overlay.visible)
            wait(1300)
            compare(overlay.step, 0)
            verify(overlay.running)
            store.toursQuiet = false
            other.visible = true
            tryVerify(() => overlay.hole.width === 220)
            compare(overlay.step, 0)
        }

        function test_R10_aRequiredStepIsNotSkippedWhileItsPlaceStaysAway() {
            overlay.steps = [
                { target: other, text: "Late place" },
                { target: spot, text: "Next place" }
            ]
            other.visible = false
            overlay.start()
            wait(300)
            compare(overlay.step, 0)
            verify(overlay.running)
            verify(overlay.missing)
            compare(findChild(overlay, "chapter").text, "1 / 2")
            other.visible = true
            tryVerify(() => overlay.hole.width === 220)
            compare(overlay.step, 0)
        }

        function test_R11_cancellingNeverMovesTheTourOn() {
            overlay.start()
            compare(overlay.step, 0)
            test.actionDone = true
            overlay.cancel()
            verify(!overlay.running)
            compare(overlay.step, -1)
            compare(store.seen, [])
        }

        function test_R11_theLastStepFinishingAsThePageGoesAwayStillCounts() {
            overlay.steps = [{ target: spot, text: "Open the editor" }]
            overlay.start()
            test.actionDone = true
            tryCompare(store.seen, "length", 1)
            verify(!overlay.running)
            compare(store.seen, ["devices"])
        }

        function test_escapeLeavesAHiddenTourAlone() {
            overlay.start()
            store.toursQuiet = true
            keyClick(Qt.Key_Escape)
            verify(overlay.running)
            compare(store.seen, [])
        }

        function test_theCardShowsTheTitleTheTextAndTheShortcut() {
            overlay.steps = [
                { target: spot, title: "Key mapping", text: "Turns the keys on and off", keys: ["Ctrl+K"] },
                { target: other, title: "", text: "Plain sentence" }
            ]
            overlay.start()
            compare(findChild(overlay, "title").text, "Key mapping")
            verify(findChild(overlay, "title").visible)
            compare(findChild(overlay, "sentence").text, "Turns the keys on and off")
            const keys = findChild(overlay, "keys")
            verify(keys.visible)
            compare(overlay.keys, ["Ctrl+K"])
            overlay.forward()
            compare(overlay.step, 1)
            verify(!findChild(overlay, "title").visible)
            verify(!findChild(overlay, "keys").visible)
        }

        function test_nextAndBackWalkThroughTheStepsAndDoneFinishes() {
            overlay.start()
            const next = findChild(overlay, "next")
            const back = findChild(overlay, "previous")
            verify(!back.visible)
            compare(next.text, "Next")
            waitForItemPolished(next.parent)
            mouseClick(next)
            compare(overlay.step, 1)
            verify(back.visible)
            compare(next.text, "Done")
            verify(!findChild(overlay, "skipStep").visible)
            waitForItemPolished(back.parent)
            mouseClick(back)
            compare(overlay.step, 0)
            waitForItemPolished(next.parent)
            mouseClick(next)
            waitForItemPolished(next.parent)
            mouseClick(next)
            verify(!overlay.running)
            compare(store.seen, ["devices"])
        }

        function test_aCenteredStepWaitsWithoutATarget() {
            overlay.steps = [
                { centered: true, title: "Welcome", text: "This is the page" },
                { target: spot, text: "Now here" }
            ]
            overlay.start()
            wait(1300)
            compare(overlay.step, 0)
            verify(overlay.missing)
            const card = findChild(overlay, "tourCard")
            tryVerify(() => Math.abs(card.x + card.width / 2 - overlay.width / 2) <= 1)
            overlay.forward()
            compare(overlay.step, 1)
            compare(overlay.hole.width, 160)
        }

        function test_comingBackToADoneStepDoesNotJumpAhead() {
            overlay.start()
            test.actionDone = true
            tryCompare(overlay, "step", 1)
            overlay.previous()
            compare(overlay.step, 0)
            wait(50)
            compare(overlay.step, 0)

            test.actionDone = false
            wait(20)
            test.actionDone = true
            tryCompare(overlay, "step", 1)
        }

        function test_doingTheActionAfterArrivingWithNextMovesOn() {
            overlay.steps = [
                { target: spot, text: "Read this" },
                { target: other, text: "Now do it" },
                { target: spot, text: "Done it" }
            ]
            overlay.advance = Qt.binding(function() {
                return test.actionDone && overlay.step === 1
            })
            overlay.start()
            overlay.forward()
            compare(overlay.step, 1)
            wait(20)
            test.actionDone = true
            tryCompare(overlay, "step", 2)
        }

        function test_optionalStepsWithoutTheirPlaceAreLeftOut() {
            other.visible = false
            overlay.steps = [
                { target: spot, text: "First" },
                { target: other, optional: true, text: "Only with the other place" },
                { target: spot, text: "Third" }
            ]
            overlay.start()
            overlay.forward()
            compare(overlay.step, 2)
            compare(findChild(overlay, "sentence").text, "Third")
            overlay.previous()
            compare(overlay.step, 0)

            other.visible = true
            overlay.forward()
            compare(overlay.step, 1)
        }

        function test_withLessMotionTheCardOnlyFades() {
            overlay.start()
            const card = findChild(overlay, "tourCard")
            compare(card.transform[0].y, 0)
            verify(card.opacity < 1)
            tryCompare(card, "opacity", 1)
            compare(card.transform[0].y, 0)
        }

        function test_R11_aRunningTourIsKnownToTheWholeWindowAndEndsWhenItEnds() {
            compare(store.toursRunning, false)
            overlay.start()
            verify(store.toursRunning)
            compare(store.holding.length, 1)

            overlay.start()
            compare(store.holding.length, 1)

            overlay.skip()
            compare(store.toursRunning, false)
            compare(store.holding.length, 0)

            overlay.start()
            verify(store.toursRunning)
            overlay.cancel()
            compare(store.toursRunning, false)

            overlay.start()
            verify(store.toursRunning)
            overlay.stop(true)
            compare(store.toursRunning, false)
        }

        function test_R11_aTourThatGoesAwayReleasesTheWindow() {
            const maker = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/TourOverlay.qml"))
            compare(maker.status, Component.Ready, maker.errorString())
            const extra = maker.createObject(root, {
                width: root.width, height: root.height, settings: store, tourKey: "devices",
                steps: [{ target: spot, text: "Only step" }]
            })
            verify(extra !== null)
            extra.start()
            verify(store.toursRunning)

            extra.destroy()
            tryCompare(store, "toursRunning", false)
            compare(store.holding.length, 0)
        }

        function test_R11_aClickStepWaitsUntilTheTargetIsClicked() {
            overlay.steps = [
                { target: spot, waitForClick: true, text: "Click the pair button" },
                { target: other, text: "Now here" }
            ]
            overlay.wholeApp = true
            overlay.start()
            compare(overlay.step, 0)
            verify(overlay.waitingForClick)
            const next = findChild(overlay, "next")
            verify(!next.visible)
            verify(findChild(overlay, "waiting").visible)
            verify(findChild(overlay, "skipStep").visible)

            keyClick(Qt.Key_Right)
            compare(overlay.step, 0)

            waitForItemPolished(spot.parent)
            mouseClick(spot, spot.width / 2, spot.height / 2)
            tryCompare(overlay, "step", 1)
            verify(!overlay.waitingForClick)
            compare(spot.clicks, 1)
        }

        function test_R11_aClickStepCanBeSkippedWithoutTheClick() {
            overlay.steps = [
                { target: spot, waitForClick: true, text: "Click the pair button" },
                { target: other, text: "Now here" }
            ]
            overlay.start()
            const skipStep = findChild(overlay, "skipStep")
            verify(skipStep.visible)
            waitForItemPolished(skipStep.parent)
            mouseClick(skipStep)
            compare(overlay.step, 1)
        }

        function test_R11_aClickStepWhoseTargetIsGoneDoesNotBlock() {
            other.visible = false
            overlay.steps = [
                { target: other, waitForClick: true, text: "Click what is not there" },
                { target: spot, text: "Now here" }
            ]
            overlay.start()
            verify(overlay.missing)
            verify(!overlay.waitingForClick)
            overlay.forward()
            compare(overlay.step, 1)
        }

        function test_R11_theKeyboardMovesTheWholeAppTour() {
            overlay.wholeApp = true
            overlay.steps = [
                { target: spot, text: "First", chapter: "One" },
                { target: other, text: "Second", chapter: "One" }
            ]
            overlay.start()
            keyClick(Qt.Key_Right)
            compare(overlay.step, 1)
            keyClick(Qt.Key_Left)
            compare(overlay.step, 0)
        }

        function test_R11_theContentsListStartsAnyChapter() {
            overlay.wholeApp = true
            overlay.steps = [
                { target: spot, text: "One, first", chapter: "One" },
                { target: spot, text: "One, second", chapter: "One" },
                { target: other, text: "Two, first", chapter: "Two" },
                { target: other, text: "Two, second", chapter: "Two" }
            ]
            overlay.start()
            compare(overlay.chapters.length, 2)
            compare(overlay.chapters[1].name, "Two")
            compare(overlay.chapters[1].first, 2)
            compare(overlay.chapters[1].count, 2)

            keyClick(Qt.Key_T)
            verify(overlay.contentsOpen)

            overlay.startFromChapter(1)
            verify(!overlay.contentsOpen)
            compare(overlay.step, 2)
            compare(findChild(overlay, "sentence").text, "Two, first")
        }

        function test_R12_theContentsDimTheWholeWindowAsADialogDoes() {
            loader.anchors.topMargin = 48
            overlay.wholeApp = true
            overlay.steps = [
                { target: spot, text: "One, first", chapter: "One" },
                { target: other, text: "Two, first", chapter: "Two" }
            ]
            overlay.start()
            keyClick(Qt.Key_T)
            const sheet = findChild(overlay, "contentsSheet")
            verify(sheet !== null)
            tryVerify(() => sheet.visible)
            const cover = sheet.parent
            const corner = cover.mapToItem(null, 0, 0)
            compare(corner.y, 0)
            compare(cover.height, root.Window.height)
            verify(sheet.modal === true)
            loader.anchors.topMargin = 0
        }

        function test_R12_theContentsSheetDoesNotSilenceItsOwnTour() {
            overlay.wholeApp = true
            overlay.steps = [
                { target: spot, text: "One, first", chapter: "One" },
                { target: other, text: "Two, first", chapter: "Two" }
            ]
            overlay.start()
            const sheet = findChild(overlay, "contentsSheet")
            store.toursQuiet = Qt.binding(() => sheet.visible)
            keyClick(Qt.Key_T)
            tryVerify(() => sheet.opened)
            verify(overlay.contentsOpen)
            verify(overlay.visible)
            store.toursQuiet = false
        }

        function test_R12_escapeClosesTheContentsAndKeepsTheTourGoing() {
            overlay.wholeApp = true
            overlay.steps = [
                { target: spot, text: "One, first", chapter: "One" },
                { target: other, text: "Two, first", chapter: "Two" }
            ]
            overlay.start()
            keyClick(Qt.Key_T)
            const sheet = findChild(overlay, "contentsSheet")
            tryVerify(() => sheet.visible)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !overlay.contentsOpen)
            verify(overlay.running)
            compare(overlay.step, 0)
        }

        function test_R12_aChapterWalkedToItsEndIsRememberedChapterByChapter() {
            overlay.wholeApp = true
            overlay.tourKey = "welcome"
            overlay.steps = [
                { target: spot, text: "One, first", chapter: "One", chapterKey: "one" },
                { target: spot, text: "One, second", chapter: "One", chapterKey: "one" },
                { target: other, text: "Two, first", chapter: "Two", chapterKey: "two" },
                { target: other, text: "Two, second", chapter: "Two", chapterKey: "two" }
            ]
            overlay.start()
            verify(!store.tourChapterSeen("welcome", "one"))
            keyClick(Qt.Key_Right)
            verify(!store.tourChapterSeen("welcome", "one"))
            keyClick(Qt.Key_Right)
            verify(store.tourChapterSeen("welcome", "one"))
            verify(!store.tourChapterSeen("welcome", "two"))
            verify(!store.tourSeen("welcome"))
            overlay.cancel()

            overlay.start()
            keyClick(Qt.Key_T)
            const sheet = findChild(overlay, "contentsSheet")
            tryVerify(() => sheet.visible)
            const rows = []
            for (const detail of findAllChildren(sheet.contentItem, "contentsRowDetail"))
                rows.push(detail.text)
            compare(rows.length, 2)
            verify(rows[0].endsWith(" · Seen"), rows[0])
            verify(!rows[1].endsWith(" · Seen"), rows[1])
        }

        function findAllChildren(parent, name) {
            const found = []
            const kids = parent.children ?? []
            for (let index = 0; index < kids.length; ++index) {
                if (kids[index].objectName === name)
                    found.push(kids[index])
                for (const deeper of findAllChildren(kids[index], name))
                    found.push(deeper)
            }
            return found
        }

        function test_R11_theChapterAndTheDotsSayWhereTheTourIs() {
            overlay.wholeApp = true
            overlay.steps = [
                { target: spot, text: "One, first", chapter: "One" },
                { target: spot, text: "One, second", chapter: "One" },
                { target: other, text: "Two, first", chapter: "Two" }
            ]
            overlay.start()
            const chapter = findChild(overlay, "chapter")
            compare(chapter.text, "One · 1 / 2")
            overlay.forward()
            compare(chapter.text, "One · 2 / 2")
            overlay.forward()
            compare(chapter.text, "Two · 1 / 1")
        }

        function test_R11_laterAsksForItAgainNextTime() {
            overlay.wholeApp = true
            overlay.startWhen = true
            overlay.steps = [{ target: spot, text: "Welcome", chapter: "One" }]
            tryVerify(() => overlay.running)
            const later = findChild(overlay, "later")
            verify(later.visible)
            waitForItemPolished(later.parent)
            mouseClick(later)
            verify(!overlay.running)
            compare(store.postponed, 1)
            compare(store.seen, [])
        }

        function test_R11_theWholeAppTourStartsByItselfOnlyOnce() {
            overlay.wholeApp = true
            overlay.steps = [{ target: spot, text: "Welcome", chapter: "One" }]
            overlay.startWhen = true
            tryVerify(() => overlay.running)
            overlay.forward()
            verify(!overlay.running)
            compare(store.seen, ["devices"])

            overlay.startWhen = false
            overlay.startWhen = true
            wait(20)
            verify(!overlay.running)
        }

        function test_R11_aPageTourStaysQuietWhileTheWholeAppTourRuns() {
            store.wholeHolding = [{}]
            overlay.startWhen = true
            wait(20)
            verify(!overlay.running)
            compare(store.seen, [])

            store.wholeHolding = []
            tryVerify(() => overlay.running)
        }

        function test_R11_theWholeAppTourIsNotHushedByARunningPageTour() {
            overlay.wholeApp = true
            store.holding = [{}]
            overlay.startWhen = true
            tryVerify(() => overlay.running)
            verify(overlay.visible)
        }

        function test_R11_theWholeAppTourSaysItIsRunningAndStopsWhenItEnds() {
            overlay.wholeApp = true
            overlay.start()
            verify(store.wholeTourRunning)
            overlay.skip()
            verify(!store.wholeTourRunning)
        }

        function test_R11_theCardShowsTheChapterTheTipAndTheArt() {
            overlay.wholeApp = true
            overlay.steps = [{
                target: spot,
                chapter: "One",
                art: "connect",
                tip: "A cable that carries data",
                title: "Connect",
                text: "Plug it in",
                next: "Start the tour"
            }]
            overlay.start()
            verify(findChild(overlay, "art").visible)
            verify(findChild(overlay, "tip").visible)
            compare(findChild(overlay, "chapter").text, "One · 1 / 1")
            compare(findChild(overlay, "next").text, "Start the tour")
            verify(findChild(overlay, "dots").visible)
        }

        function test_R11_theContentsAreOfferedOnEveryStepOfTheWholeAppTour() {
            overlay.wholeApp = true
            overlay.steps = [
                { target: spot, text: "One", chapter: "One" },
                { centered: true, text: "Two", chapter: "Two", finish: true }
            ]
            overlay.start()
            verify(findChild(overlay, "contents").visible)
            overlay.forward()
            verify(findChild(overlay, "contents").visible)
            compare(overlay.chapters.length, 2)
            compare(overlay.chapters[0].name, "One")
            compare(overlay.chapters[1].name, "Two")
            compare(overlay.chapters[1].first, 1)
        }

        function test_R11_aPageTourHasNoChapterOrContents() {
            overlay.steps = [{ target: spot, text: "Devices", chapter: "One" }]
            overlay.start()
            compare(findChild(overlay, "chapter").text, "1 / 1")
            verify(!findChild(overlay, "contents").visible)
            keyClick(Qt.Key_T)
            verify(!overlay.contentsOpen)
        }

        function test_R11_aStepWhosePlaceIsMissingTurnsIntoACenteredCard() {
            other.visible = false
            overlay.wholeApp = true
            const asked = []
            const note = index => asked.push(index)
            overlay.pageWanted.connect(note)
            overlay.steps = [
                { target: other, page: 3, chapter: "One", text: "Nothing to point at" },
                { target: spot, text: "Now something", chapter: "One" }
            ]
            overlay.start()
            compare(asked, [3])
            verify(overlay.missing)
            const card = findChild(overlay, "tourCard")
            tryVerify(() => Math.abs(card.x + card.width / 2 - overlay.width / 2) <= 1)
            overlay.forward()
            overlay.pageWanted.disconnect(note)
        }

        function test_R11_thePageIsAskedForBeforeTheStepIsShown() {
            const asked = []
            const note = index => asked.push(index)
            overlay.wholeApp = true
            overlay.steps = [
                { target: spot, page: 1, chapter: "One", text: "Profiles" },
                { target: other, page: 2, chapter: "Two", text: "Tasks" }
            ]
            overlay.pageWanted.connect(note)
            overlay.start()
            compare(asked, [1])
            overlay.forward()
            compare(asked, [1, 2])
            overlay.pageWanted.disconnect(note)
        }

        function test_R12_aPageTourStaysQuietWhileAnotherPageTourRuns() {
            store.holding = [{}]
            overlay.startWhen = true
            wait(20)
            verify(!overlay.running)
            compare(store.seen, [])

            store.holding = []
            tryVerify(() => overlay.running)
        }

        function test_R12_theCardButtonsTakeKeyboardFocus() {
            overlay.steps = [
                { target: spot, text: "First" },
                { target: other, text: "Second" }
            ]
            overlay.start()

            const next = findChild(overlay, "next")
            spot.forceActiveFocus(Qt.TabFocusReason)
            let guard = 0
            while (!next.activeFocus && guard < 24) {
                keyClick(Qt.Key_Tab)
                ++guard
            }
            verify(next.activeFocus)
            keyClick(Qt.Key_Return)
            tryCompare(overlay, "step", 1)

            overlay.previous()
            waitForItemPolished(next.parent)
            pageField.forceActiveFocus(Qt.TabFocusReason)
            verify(pageField.activeFocus)
            mouseClick(next)
            tryCompare(overlay, "step", 1)
            verify(pageField.activeFocus)
        }

        function test_R12_theContentsHintTakesKeyboardFocus() {
            overlay.wholeApp = true
            overlay.steps = [
                { target: spot, text: "One, first", chapter: "One" },
                { target: other, text: "Two, first", chapter: "Two" }
            ]
            overlay.start()
            const hint = findChild(overlay, "contents")
            verify(hint !== null)
            verify(hint.activeFocusOnTab)

            hint.forceActiveFocus(Qt.TabFocusReason)
            verify(hint.activeFocus)
            keyClick(Qt.Key_Space)
            const sheet = findChild(overlay, "contentsSheet")
            tryVerify(() => sheet.opened)

            keyClick(Qt.Key_Escape)
            tryVerify(() => !overlay.contentsOpen)
            verify(overlay.running)
        }

        function test_R12_theCutOutFollowsTheScrollOfItsFlickable() {
            const view = createTemporaryQmlObject('import QtQuick\nFlickable { x: 20; y: 30; width: 248; height: 300; '
                                                  + 'clip: true; contentHeight: 20000; Item { objectName: "column"; '
                                                  + 'width: 248; height: 20000; Rectangle { objectName: "deep"; x: 60; '
                                                  + 'y: 260; width: 120; height: 40 } } }', page)
            const deep = findChild(view, "deep")
            verify(deep !== null)
            overlay.steps = [{ target: deep, text: "The component" }]
            overlay.start()
            verify(overlay.running)
            compare(overlay.hole.x, 80)
            compare(overlay.hole.y, 290)
            compare(overlay.hole.width, 120)
            compare(overlay.hole.height, 40)

            view.contentY = 200
            tryVerify(() => overlay.hole.y === 90)
            compare(overlay.hole.x, 80)
            compare(overlay.hole.width, 120)

            overlay.cancel()
            view.destroy()
        }
    }
}
