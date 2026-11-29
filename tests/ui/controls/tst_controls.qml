import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Controls
import "../TextFit.js" as TextFit

Item {
    id: root

    width: 640
    height: 1000

    function nextCheckState(state: int): int {
        return state === Qt.Unchecked ? Qt.PartiallyChecked
             : state === Qt.PartiallyChecked ? Qt.Checked : Qt.Unchecked
    }

    Column {
        spacing: Theme.space.sm

        Button {
            id: button

            text: "Connect"
        }
        Button {
            id: disabledButton

            text: "Unavailable"
            enabled: false
        }
        Switch {
            id: toggle

            onToggled: on => checked = on
        }
        Checkbox {
            id: check

            tristate: true
            onToggled: on => checkState = root.nextCheckState(checkState)
        }
        SegmentedControl {
            id: segmented

            model: ["One", "Two", "Three"]
            onActivated: index => currentIndex = index
        }
        Tabs {
            id: tabs

            model: ["Components", { text: "Keys", count: 7 }]
            onActivated: index => currentIndex = index
        }
        TextField {
            id: field
        }
        SearchField {
            id: search
        }
        Select {
            id: select

            model: ["One", "Two", "Three"]
            onActivated: index => currentIndex = index
        }
        Slider {
            id: slider

            from: 0
            to: 10
            stepSize: 1
        }
        Button {
            id: ghostButton

            text: "Sync"
            tone: "ghost"
        }
        Button {
            id: tipButton

            iconName: "settings-2"
            toolTip: "Settings"
        }
        Button {
            id: menuButton

            text: "Menu"

            Menu {
                id: menu

                MenuItem {
                    text: "First"
                }
                MenuItem {
                    id: secondItem

                    text: "Second"
                }
            }
        }
        NavRail {
            id: rail

            height: 3 * Theme.size.railItemHeight + 4 * Theme.space.lg
            onActivated: index => currentIndex = index
            model: [
                { text: "One", icon: "house" },
                { text: "Two", icon: "monitor" },
                { text: "Three", icon: "settings-2" }
            ]
        }
        SettingsRow {
            id: settingsRow

            width: 480
            title: "Setting"

            Switch {
                id: rowSwitch
            }
        }
        InlineAlert {
            id: alert

            width: 480
            tone: "warn"
            title: "adb is not running"
            detail: "Install the Android platform tools."
            actionText: "Retry"
        }
    }

    Item {
        id: covered

        x: 500
        y: 400
        width: 140
        height: 60

        Button {
            id: coveredButton

            objectName: "coveredButton"
            anchors.centerIn: parent
            text: "Covered"
        }

        Tooltip {
            id: coveringTip

            parent: coveredButton
            x: 0
            y: 0
            width: coveredButton.width
            height: coveredButton.height
            text: "Covers the button"
            delay: 0
        }
    }

    SignalSpy {
        id: coveredClicks

        target: coveredButton
        signalName: "clicked"
    }

    SignalSpy {
        id: alertActions

        target: alert
        signalName: "actionTriggered"
    }

    PageHost {
        id: pages

        x: root.width - width
        width: 200
        height: 100

        Item {
            id: pageOne
        }
        Item {
            id: pageTwo
        }
        Item {
            id: pageThree
        }
    }

    CodeField {
        id: code

        x: root.width - width
        y: pages.height + Theme.space.lg
        description: "Pairing code"
    }

    SignalSpy {
        id: codeCompletions

        target: code
        signalName: "completed"
    }

    Toast {
        id: quickToast

        duration: 200
    }

    Toast {
        id: actionToast

        duration: 200
        actionDuration: 600
        text: "Disconnected"
        actionText: "Reconnect"
    }

    Dialog {
        id: dialog

        title: "Confirm"
    }

    SignalSpy {
        id: triggers

        target: secondItem
        signalName: "triggered"
    }
    SignalSpy {
        id: railActivations

        target: rail
        signalName: "activated"
    }
    SignalSpy {
        id: resets

        target: settingsRow
        signalName: "resetRequested"
    }
    SignalSpy {
        id: toastActions

        target: actionToast
        signalName: "actionTriggered"
    }
    SignalSpy {
        id: accepts

        target: dialog
        signalName: "accepted"
    }
    SignalSpy {
        id: alternatives

        target: dialog
        signalName: "alternativeChosen"
    }
    SignalSpy {
        id: rejects

        target: dialog
        signalName: "rejected"
    }

    SignalSpy {
        id: clicks

        target: button
        signalName: "clicked"
    }
    SignalSpy {
        id: disabledClicks

        target: disabledButton
        signalName: "clicked"
    }
    SignalSpy {
        id: toggles

        target: toggle
        signalName: "toggled"
    }
    SignalSpy {
        id: activations

        target: segmented
        signalName: "activated"
    }
    SignalSpy {
        id: moves

        target: slider
        signalName: "moved"
    }

    TestCase {
        name: "Controls"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            clicks.clear()
            disabledClicks.clear()
            coveredClicks.clear()
            coveringTip.wanted = false
            toggles.clear()
            activations.clear()
            toggle.checked = false
            check.checkState = Qt.Unchecked
            segmented.currentIndex = 0
            triggers.clear()
            menu.currentIndex = -1
            field.text = ""
            field.errorText = ""
            search.text = ""
            select.currentIndex = 0
            slider.to = 10
            slider.value = 5
            rail.currentIndex = 0
            settingsRow.overridden = true
            for (const spy of [railActivations, resets, toastActions, accepts, rejects, alertActions, codeCompletions,
                               moves])
                spy.clear()
            code.text = ""
            alert.actionEnabled = true
            root.forceActiveFocus()
        }

        function test_buttonClicksOnPointerAndSpace() {
            mouseClick(button)
            compare(clicks.count, 1)
            button.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Space)
            compare(clicks.count, 2)
        }

        function test_disabledButtonIgnoresClicks() {
            mouseClick(disabledButton)
            compare(disabledClicks.count, 0)
        }

        function test_focusRingShowsForKeyboardFocusOnly() {
            mouseClick(button)
            verify(button.activeFocus)
            verify(!button.visualFocus)
            root.forceActiveFocus()
            button.forceActiveFocus(Qt.TabFocusReason)
            verify(button.visualFocus)
        }

        function test_tabSkipsDisabledControls() {
            button.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Tab)
            verify(toggle.activeFocus)
            verify(toggle.visualFocus)
        }

        function test_switchTogglesOnClickAndSpace() {
            mouseClick(toggle)
            verify(toggle.checked)
            toggle.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Space)
            verify(!toggle.checked)
            compare(toggles.count, 2)
        }

        function test_checkboxCyclesThroughPartiallyChecked() {
            mouseClick(check)
            compare(check.checkState, Qt.PartiallyChecked)
            mouseClick(check)
            compare(check.checkState, Qt.Checked)
            mouseClick(check)
            compare(check.checkState, Qt.Unchecked)
        }

        function test_segmentedFollowsArrowKeysAndClicks() {
            segmented.forceActiveFocus(Qt.TabFocusReason)
            verify(segmented.visualFocus)
            keyClick(Qt.Key_Right)
            compare(segmented.currentIndex, 1)
            keyClick(Qt.Key_Right)
            keyClick(Qt.Key_Right)
            compare(segmented.currentIndex, 2)
            compare(activations.count, 2)
            mouseClick(segmented, Theme.space.md, segmented.height / 2)
            compare(segmented.currentIndex, 0)
            compare(activations.count, 3)
            compare(activations.signalArguments[2][0], 0)
        }

        function test_R12_aNarrowSegmentedControlShrinksItsSegmentsInsteadOfSpilling() {
            const control = createTemporaryQmlObject(
                "import GameScrcpy.Controls\nSegmentedControl { small: true; model: [\"adb tunnel\", \"Direct Wi-Fi\", "
                + "{ text: \"Automatic\", icon: \"wifi\" }] }", root)
            waitForItemPolished(control)
            const natural = control.implicitWidth
            verify(Math.abs(control.contentItem.children[1].implicitWidth - control.availableWidth) <= 1)
            const row = control.contentItem.children[1]
            control.width = natural * 0.6
            waitForItemPolished(row)
            verify(row.x + row.implicitWidth <= control.availableWidth + 1)
            compare(control.implicitWidth, natural)
            compare(TextFit.overflows(control), [])
            control.width = natural
            waitForItemPolished(row)
            verify(Math.abs(row.implicitWidth - control.availableWidth) <= 1)
            compare(TextFit.overflows(control), [])
        }

        function test_tabsSwitchByClickAndArrowKeysAndShowACount() {
            tabs.currentIndex = 0
            const indicator = findChild(tabs, "tabIndicator")
            const row = findChild(tabs, "tabsRow")
            tryVerify(() => indicator.width === row.children[0].width)
            mouseClick(row.children[1])
            compare(tabs.currentIndex, 1)
            tryVerify(() => indicator.parent.x === row.children[1].x)
            tryVerify(() => indicator.width === row.children[1].width)
            const count = findChild(row.children[1], "tabCount")
            verify(count.visible)
            verify(!findChild(row.children[0], "tabCount").visible)
            tabs.forceActiveFocus(Qt.TabFocusReason)
            verify(tabs.visualFocus)
            keyClick(Qt.Key_Left)
            compare(tabs.currentIndex, 0)
            keyClick(Qt.Key_Left)
            compare(tabs.currentIndex, tabs.model.length - 1)
            keyClick(Qt.Key_Right)
            compare(tabs.currentIndex, 0)
        }

        function test_R12_homeAndEndReachTheFirstAndLastTabOrSegment() {
            tabs.currentIndex = 1
            tabs.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_End)
            compare(tabs.currentIndex, tabs.model.length - 1)
            keyClick(Qt.Key_Home)
            compare(tabs.currentIndex, 0)
            segmented.currentIndex = 1
            segmented.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_End)
            compare(segmented.currentIndex, 2)
            keyClick(Qt.Key_Home)
            compare(segmented.currentIndex, 0)
            tabs.currentIndex = 0
        }

        function test_segmentedThumbFollowsAReplacedModel() {
            segmented.currentIndex = 2
            segmented.model = ["Uno", "Dos", "Three, written longer"]
            const thumb = segmented.contentItem.children[0]
            const row = segmented.contentItem.children[1]
            let third = null
            for (let i = 0; i < row.children.length; ++i) {
                if (row.children[i].text === "Three, written longer")
                    third = row.children[i]
            }
            verify(third !== null)
            tryVerify(() => thumb.visible)
            tryVerify(() => third.x > 0 && thumb.x === third.x)
            tryVerify(() => thumb.width === third.width)
            segmented.model = ["One", "Two", "Three"]
        }

        function test_textFieldTakesTypingAndShowsItsError() {
            mouseClick(field)
            verify(field.activeFocus)
            keyClick("a")
            keyClick("b")
            compare(field.text, "ab")
            compare(field.implicitHeight, Theme.size.field)
            field.errorText = "Not an address"
            verify(field.implicitHeight > Theme.size.field)
        }

        function test_R12_aFieldErrorIsWrittenInTheDangerTextColor() {
            field.errorText = "Not an address"
            const message = findChild(field, "fieldError")
            verify(message !== null)
            verify(message.visible)
            compare(message.color, Theme.colors.dangerText)
            field.errorText = ""
        }

        function test_R12_aGhostButtonIsEdgedOnlyInTheLightTheme() {
            const savedDark = Theme.dark
            Theme.dark = false
            verify(findChild(ghostButton, "edgeRing").visible)
            verify(findChild(ghostButton, "edgeShadow").visible)
            compare(findChild(ghostButton, "face").color, Qt.color("transparent"))
            Theme.dark = true
            verify(!findChild(ghostButton, "edgeRing").visible)
            verify(!findChild(ghostButton, "edgeShadow").visible)
            Theme.dark = savedDark
        }

        function test_codeFieldTakesDigitsAndCompletes() {
            mouseClick(code)
            verify(code.activeFocus)
            for (const key of ["4", "8", "a", " ", "2", "9", "1"])
                keyClick(key)
            compare(code.text, "48291")
            verify(!code.complete)
            compare(codeCompletions.count, 0)
            keyClick(Qt.Key_Backspace)
            compare(code.text, "4829")
            keyClick("1")
            keyClick("7")
            compare(code.text, "482917")
            verify(code.complete)
            compare(codeCompletions.count, 1)
            compare(codeCompletions.signalArguments[0][0], "482917")
            keyClick("5")
            compare(code.text, "482917")
            compare(codeCompletions.count, 1)
        }

        function test_searchFieldClearButtonEmptiesIt() {
            search.text = "bitrate"
            const clear = findChild(search, "clear")
            verify(clear.visible)
            mouseClick(clear)
            compare(search.text, "")
            verify(!clear.visible)
        }

        function test_searchFieldEscapeEmptiesItAndReportsTheEdit() {
            const field = createTemporaryQmlObject('import QtQuick\nimport GameScrcpy.Controls\nSearchField { property string query: "bitrate"; text: query; onTextEdited: query = text }', root)
            field.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Escape)
            compare(field.text, "")
            compare(field.query, "")
        }

        function test_searchFieldEscapeOnEmptyTextIsLeftToTheWindow() {
            const outer = createTemporaryQmlObject('import QtQuick\nimport GameScrcpy.Controls\nItem { property int escapes: 0; Keys.onEscapePressed: escapes++; property alias field: inner; SearchField { id: inner } }', root)
            outer.field.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Escape)
            compare(outer.escapes, 1)
        }

        function test_dangerDialogFocusesCancelEveryTimeItOpens() {
            const box = createTemporaryQmlObject('import QtQuick\nimport GameScrcpy.Controls\nDialog { danger: true; acceptText: "Delete"; TextField { objectName: "inside" } }', root)
            for (let round = 0; round < 2; ++round) {
                box.open()
                tryVerify(() => box.opened)
                if (round === 1)
                    findChild(box, "inside").forceActiveFocus(Qt.TabFocusReason)
                box.close()
                tryVerify(() => !box.visible)
                box.open()
                tryVerify(() => box.opened)
                tryVerify(() => findChild(box, "reject").activeFocus, 1000, "the cancel button lost the focus on reopening")
                box.close()
                tryVerify(() => !box.visible)
            }
        }

        function test_R12_dangerDialogHasCancelFocusedBeforeItFinishesOpening() {
            const box = createTemporaryQmlObject('import QtQuick\nimport GameScrcpy.Controls\nDialog { property int runs: 0; danger: true; acceptText: "Run"; onAccepted: ++runs }', root)
            box.open()
            tryVerify(() => box.opened)
            mouseClick(findChild(box.footer, "accept"))
            tryVerify(() => !box.visible)
            compare(box.runs, 1)
            box.open()
            verify(!box.opened)
            verify(findChild(box.footer, "reject").activeFocus)
            keyClick(Qt.Key_Return)
            tryVerify(() => !box.visible)
            compare(box.runs, 1)
        }

        function test_R12_aDialogOpensAgainWhileItCloses() {
            const box = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nDialog { acceptText: "Run"; rejectText: "Cancel" }', root)
            box.open()
            tryVerify(() => box.opened)
            box.close()
            verify(box.visible)
            box.open()
            tryVerify(() => box.opened)
            box.close()
            tryVerify(() => !box.visible)
        }

        function test_R12_aFootNoteSitsBesideTheLeftButtonOrStartsTheFooter() {
            const box = createTemporaryQmlObject('import QtQuick\nimport GameScrcpy.Controls\nDialog { acceptText: "Run"; alternativeText: "View"; footNote: "1:52" }', root)
            box.open()
            tryVerify(() => box.opened)
            const note = findChild(box.footer, "footNote")
            const left = findChild(box.footer, "alternative")
            verify(note.visible)
            compare(note.text, "1:52")
            compare(note.color, Theme.colors.textTertiary)
            compare(note.x, left.x + left.width + Theme.space.xs + Theme.space.xxs)
            compare(note.y + note.height / 2, left.y + left.height / 2)
            box.alternativeText = ""
            compare(note.x, Theme.size.dialogPadding)
            box.footNote = ""
            verify(!note.visible)
            box.close()
        }

        function test_R12_returnPressesTheFocusedButtonOfAHandWrittenFooter() {
            const box = createTemporaryQmlObject('import QtQuick\nimport GameScrcpy.Controls\nDialog { id: box; property int pressed: 0; footer: Item { implicitHeight: 40; Button { objectName: "mine"; text: "Go"; onClicked: ++box.pressed } } }', root)
            box.open()
            tryVerify(() => box.opened)
            findChild(box.footer, "mine").forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Return)
            compare(box.pressed, 1)
            keyClick(Qt.Key_Enter)
            compare(box.pressed, 2)
            box.close()
            tryVerify(() => !box.visible)
        }

        function test_selectOpensAndPicksWithKeys() {
            select.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Space)
            tryVerify(() => select.popup.opened)
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Return)
            compare(select.currentIndex, 1)
            compare(select.displayText, "Two")
            tryVerify(() => !select.popup.visible)
        }

        function test_selectPopupFitsItsWidestChoice() {
            select.model = ["One", "A choice much wider than the field it opens from", "Three"]
            select.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Space)
            tryVerify(() => select.popup.opened)
            verify(select.widestText() > select.width)
            verify(select.popup.width > select.widestText())
            keyClick(Qt.Key_Escape)
            tryVerify(() => !select.popup.visible)
            select.model = ["One", "Two", "Three"]
        }

        function test_selectShowsKeyboardFocusAndKeepsItsSize() {
            field.forceActiveFocus()
            select.forceActiveFocus(Qt.TabFocusReason)
            verify(select.activeFocus)
            verify(select.visualFocus)
            verify(select.width > 0)
            compare(select.height, Theme.size.field)
            compare(select.font.pixelSize, Theme.type.text13.size)
        }

        function test_sliderKeepsItsValueWhenItsKnobIsClicked() {
            slider.to = 100
            for (const value of [20, 80]) {
                slider.value = value
                const handle = slider.handle
                const center = handle.mapToItem(slider, handle.width / 2, handle.height / 2)
                mouseClick(slider, center.x, center.y)
                compare(slider.value, value)
            }
        }

        function test_sliderStepsWithArrowKeys() {
            slider.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Right)
            compare(moves.count, 1)
            compare(moves.signalArguments[0][0], 6)
            compare(slider.value, 5)
            compare(slider.valueText, "5")
            keyClick(Qt.Key_Left)
            compare(moves.count, 2)
            compare(moves.signalArguments[1][0], 4)
            compare(slider.value, 5)
        }

        function test_toolTipShowsWhileHovered() {
            tryVerify(() => {
                if (!tipButton.hovered)
                    mouseMove(tipButton)
                const made = findChild(tipButton, "toolTip")
                return made !== null && made.opened
            })
            const tip = findChild(tipButton, "toolTip")
            mouseMove(root, root.width - 1, root.height - 1)
            tryVerify(() => !tip.visible)
        }

        function tooltipCoversTheButton() {
            const surface = coveringTip.contentItem
            const center = coveredButton.mapToItem(null, coveredButton.width / 2, coveredButton.height / 2)
            const local = surface.mapFromItem(null, center.x, center.y)
            return local.x >= 0 && local.y >= 0 && local.x < surface.width && local.y < surface.height
        }

        function test_R10_theToolTipLetsClicksReachTheButtonUnderIt() {
            coveringTip.wanted = true
            tryVerify(() => coveringTip.opened)
            verify(tooltipCoversTheButton())
            mouseClick(coveredButton)
            compare(coveredClicks.count, 1)
            coveringTip.wanted = false
            tryVerify(() => !coveringTip.visible)
        }

        function test_R10_theToolTipLetsClicksThroughWhileItFadesOut() {
            coveringTip.wanted = true
            tryVerify(() => coveringTip.opened)
            coveringTip.wanted = false
            verify(coveringTip.visible)
            verify(!coveringTip.opened)
            verify(tooltipCoversTheButton())
            mouseClick(coveredButton)
            compare(coveredClicks.count, 1)
            tryVerify(() => !coveringTip.visible)
        }

        function test_menuTriggersWithKeys() {
            menu.open()
            tryVerify(() => menu.opened)
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Return)
            compare(triggers.count, 1)
            tryVerify(() => !menu.visible)
        }

        function test_r10_aMenuOpensOnItsFirstEnabledItemAndMovesWithTheArrowKeys() {
            const opened = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nMenu { MenuSeparator {} MenuItem { text: "Off"; enabled: false } '
                + 'MenuItem { text: "First" } MenuItem { text: "Second" } }', root)
            opened.open()
            tryVerify(() => opened.opened)
            compare(opened.currentIndex, 2)
            verify(opened.itemAt(2).activeFocus)
            keyClick(Qt.Key_Down)
            compare(opened.currentIndex, 3)
            verify(opened.itemAt(3).activeFocus)
            keyClick(Qt.Key_Up)
            compare(opened.currentIndex, 2)
            keyClick(Qt.Key_Up)
            compare(opened.currentIndex, 2)
            opened.close()
            tryVerify(() => !opened.visible)
        }

        function test_aMenuOpenedWithTheMouseHighlightsNothingUntilHoveredOrMovedWithKeys() {
            const opened = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nMenu { MenuItem { text: "First" } MenuItem { text: "Second" } }', root)
            opened.open()
            tryVerify(() => opened.opened)
            compare(opened.currentIndex, 0)
            compare(opened.itemAt(0).background.color.a, 0)
            compare(opened.itemAt(1).background.color.a, 0)
            keyClick(Qt.Key_Down)
            compare(opened.currentIndex, 1)
            verify(opened.itemAt(1).background.color.a > 0)
            compare(opened.itemAt(0).background.color.a, 0)
            mouseMove(opened.itemAt(0), 10, 5)
            tryVerify(() => opened.itemAt(0).background.color.a > 0)
            compare(opened.itemAt(1).background.color.a, 0)
            opened.close()
            tryVerify(() => !opened.visible)
        }

        function test_r10_theArrowKeysStepOverHiddenMenuItems() {
            const opened = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nMenu { MenuItem { text: "Hidden"; visible: false } MenuItem { text: "First" } '
                + 'MenuItem { text: "Gone"; visible: false } MenuItem { text: "Last" } }', root)
            opened.open()
            tryVerify(() => opened.opened)
            compare(opened.currentIndex, 1)
            keyClick(Qt.Key_Down)
            compare(opened.currentIndex, 3)
            verify(opened.itemAt(3).activeFocus)
            keyClick(Qt.Key_Up)
            compare(opened.currentIndex, 1)
            keyClick(Qt.Key_Up)
            compare(opened.currentIndex, 1)
            opened.close()
            tryVerify(() => !opened.visible)
        }

        function test_r10_returnAndSpaceTriggerAndEscapeClosesTheMenu() {
            menu.open()
            tryVerify(() => menu.opened)
            compare(menu.currentIndex, 0)
            verify(menu.itemAt(0).activeFocus)
            keyClick(Qt.Key_Down)
            compare(menu.currentIndex, 1)
            keyClick(Qt.Key_Return)
            compare(triggers.count, 1)
            tryVerify(() => !menu.visible)

            triggers.clear()
            menu.open()
            tryVerify(() => menu.opened)
            compare(menu.currentIndex, 0)
            keyClick(Qt.Key_Down)
            keyClick(Qt.Key_Space)
            compare(triggers.count, 1)
            tryVerify(() => !menu.visible)

            menu.open()
            tryVerify(() => menu.opened)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !menu.visible)
            compare(triggers.count, 1)
        }

        function test_r10_theRightAndLeftKeysEnterAndLeaveASubmenu() {
            const outer = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nMenu { MenuItem { text: "One" } '
                + 'Menu { title: "More"; MenuItem { text: "Inner" } MenuItem { text: "Other" } } }', root)
            outer.open()
            tryVerify(() => outer.opened)
            const inner = outer.itemAt(1).subMenu
            verify(inner !== null)
            keyClick(Qt.Key_Down)
            compare(outer.currentIndex, 1)
            keyClick(Qt.Key_Right)
            tryVerify(() => inner.opened)
            compare(inner.currentIndex, 0)
            verify(inner.itemAt(0).activeFocus)
            keyClick(Qt.Key_Left)
            tryVerify(() => !inner.visible)
            verify(outer.visible)
            outer.close()
            tryVerify(() => !outer.visible)
        }

        function test_R12_aMenuAskedToOpenRightAfterItClosesOpensAtTheNewPosition() {
            const opened = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nMenu { MenuItem { text: "One" } MenuItem { text: "Two" } }', root)
            opened.openAt(root, 120, 140)
            tryVerify(() => opened.opened)
            fuzzyCompare(opened.x, 120, 0.5)
            fuzzyCompare(opened.y, 140, 0.5)
            opened.close()
            verify(!opened.visible)
            verify(!opened.opened)
            opened.openAt(root, 300, 320)
            tryVerify(() => opened.opened)
            fuzzyCompare(opened.x, 300, 0.5)
            fuzzyCompare(opened.y, 320, 0.5)
            opened.close()
            verify(!opened.visible)
        }

        function test_R12_aMenuAskedToOpenAtTheCursorRightAfterItClosesComesBack() {
            const opened = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nMenu { MenuItem { text: "One" } }', root)
            opened.openAt(root, 120, 140)
            tryVerify(() => opened.opened)
            opened.close()
            verify(!opened.visible)
            verify(!opened.opened)
            opened.openAtCursor()
            tryVerify(() => opened.opened)
            verify(opened.visible)
            opened.close()
            verify(!opened.visible)
        }

        function test_R12_aMenuSurvivesBeingOpenedAndClosedRepeatedly() {
            const opened = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nMenu { MenuItem { text: "One" } }', root)
            for (let round = 0; round < 3; ++round) {
                opened.openAt(root, 100 + 20 * round, 120 + 10 * round)
                tryVerify(() => opened.opened)
                opened.close()
                verify(!opened.visible)
                verify(!opened.opened)
            }
            opened.openAt(root, 200, 220)
            tryVerify(() => opened.opened)
            fuzzyCompare(opened.x, 200, 0.5)
            fuzzyCompare(opened.y, 220, 0.5)
            opened.close()
            verify(!opened.visible)
        }

        function test_R12_aMenuOpensFromItsOpenerWhenTheOpenerAsksRightAfterItCloses() {
            const outer = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\n'
                + 'Item { width: 200; height: 100; property alias opener: button; property alias popupMenu: menu; '
                + 'Button { id: button; objectName: "opener"; text: "Open"; Keys.onPressed: event => { '
                + 'if (event.key === Qt.Key_F10) { event.accepted = true; menu.open() } } } '
                + 'Menu { id: menu; MenuItem { text: "One" } } }', root)
            outer.opener.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_F10)
            tryVerify(() => outer.popupMenu.opened)
            outer.popupMenu.close()
            verify(!outer.popupMenu.visible)
            verify(!outer.popupMenu.opened)
            verify(outer.opener.activeFocus)
            keyClick(Qt.Key_F10)
            tryVerify(() => outer.popupMenu.opened)
            outer.popupMenu.close()
            verify(!outer.popupMenu.visible)
        }

        function test_R12_aPressInsideAMenuThatHasJustClosedReachesWhatIsUnderIt() {
            const host = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\n'
                + 'Item { id: host; width: 300; height: 200; property alias menu: menu; property int presses: 0\n'
                + 'TapHandler { acceptedButtons: Qt.RightButton; onTapped: host.presses += 1 }\n'
                + 'Menu { id: menu; MenuItem { text: "One" } MenuItem { text: "Two" } } }', root)
            host.menu.openAt(host, 40, 30)
            tryVerify(() => host.menu.opened)
            const inside = Qt.point(40 + host.menu.width / 2, 30 + host.menu.height / 2)
            host.menu.close()
            verify(!host.menu.visible)
            mouseClick(host, inside.x, inside.y, Qt.RightButton)
            tryCompare(host, "presses", 1)
            verify(!host.menu.visible)
            host.destroy()
        }

        function test_menuWidensToItsWidestItem() {
            const wide = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nMenu { MenuItem { text: "Show the window of this device"; shortcut: "Ctrl Shift Enter" } }',
                root)
            const item = wide.itemAt(0)
            wide.open()
            tryVerify(() => wide.opened)
            verify(item.implicitWidth > Theme.size.menuWidth)
            verify(wide.implicitWidth >= item.implicitWidth + wide.leftPadding + wide.rightPadding)
            wide.close()
            tryVerify(() => !wide.visible)
        }

        function test_R11_aHiddenMenuItemLeavesNoRowAndDoesNotWidenTheMenu() {
            const menu = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nMenu { MenuItem { objectName: "shown"; text: "One" } '
                + 'MenuItem { objectName: "hidden"; text: "A hidden item with a much longer text"; visible: false } '
                + 'MenuSeparator { objectName: "goneLine"; visible: false } }', root)
            menu.open()
            tryVerify(() => menu.opened)
            compare(findChild(menu, "shown").height, Theme.size.menuItem)
            compare(findChild(menu, "hidden").height, 0)
            compare(findChild(menu, "goneLine").height, 0)
            verify(menu.implicitWidth < findChild(menu, "hidden").implicitWidth + menu.leftPadding + menu.rightPadding)
            findChild(menu, "hidden").visible = true
            compare(findChild(menu, "hidden").height, Theme.size.menuItem)
            verify(menu.implicitWidth >= findChild(menu, "hidden").implicitWidth + menu.leftPadding + menu.rightPadding)
            menu.close()
            tryVerify(() => !menu.visible)
            menu.destroy()
        }

        function test_menuItemDescriptionAddsALine() {
            const menu = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nMenu { MenuItem { text: "Launch" } MenuItem { text: "Launch"; description: "On the phone screen" } }',
                root)
            compare(menu.itemAt(0).implicitHeight, Theme.size.menuItem)
            compare(menu.itemAt(1).implicitHeight, Theme.size.menuItem + Theme.type.cap.lineHeight)
            verify(!findChild(menu.itemAt(0), "description").visible)
        }

        function test_R10_aMenuItemReadsItsExplanation() {
            const menu = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nMenu { MenuItem { text: "Launch"; description: "On the phone screen" } '
                + 'MenuItem { text: "Older"; hint: "Apply a profile first"; enabled: false } }', root)
            compare(menu.itemAt(0).Accessible.name, "Launch")
            compare(menu.itemAt(0).Accessible.description, "On the phone screen")
            compare(menu.itemAt(1).Accessible.description, "Apply a profile first")
        }

        function test_R10_aToolbarButtonReadsItsTextAsItsName() {
            const bar = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nToolbarButton { text: "More"; iconName: "ellipsis"; shortcut: "Ctrl K" }', root)
            compare(bar.Accessible.name, "More")
            compare(bar.Accessible.description, "Ctrl K")
        }

        function test_menuStaysInsideTheWindowAndScrolls() {
            let items = ""
            for (let i = 0; i < 40; ++i)
                items += 'MenuItem { text: "Item ' + i + '" } '
            const longMenu = createTemporaryQmlObject('import GameScrcpy.Controls\nMenu { ' + items + ' }', root)
            compare(longMenu.count, 40)
            longMenu.open()
            tryVerify(() => longMenu.opened)
            verify(longMenu.contentItem.contentHeight > longMenu.contentItem.height)
            verify(longMenu.height <= root.height)
            longMenu.close()
        }

        function test_r10_aLongMenuShowsAScrollBar() {
            let items = ""
            for (let index = 0; index < 30; ++index)
                items += "MenuItem { text: \"Item " + index + "\" }\n"
            const menu = createTemporaryQmlObject("import GameScrcpy.Controls\nMenu { height: 120\n" + items + "}", root)
            menu.open()
            tryVerify(() => menu.opened)
            const bar = findChild(menu.contentItem, "menuScroll")
            verify(bar !== null)
            tryVerify(() => bar.visible)
            menu.close()
            tryVerify(() => !menu.visible)
        }

        function test_r10_aShortMenuHidesTheScrollBar() {
            const menu = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nMenu { MenuItem { text: "One" } MenuItem { text: "Two" } }', root)
            menu.open()
            tryVerify(() => menu.opened)
            const bar = findChild(menu.contentItem, "menuScroll")
            verify(bar !== null)
            tryVerify(() => !bar.visible)
            menu.close()
            tryVerify(() => !menu.visible)
        }

        function test_joinedButtonsSquareTheInnerCorners() {
            const start = createTemporaryQmlObject('import GameScrcpy.Controls\nButton { joined: "start"; text: "Launch" }', root)
            const startFace = findChild(start.background, "face")
            compare(startFace.topRightRadius, 0)
            compare(startFace.bottomRightRadius, 0)
            compare(startFace.topLeftRadius, Theme.radius.md)
            const end = createTemporaryQmlObject('import GameScrcpy.Controls\nButton { joined: "end"; iconName: "chevron-down" }', root)
            const endFace = findChild(end.background, "face")
            compare(endFace.topLeftRadius, 0)
            compare(endFace.bottomRightRadius, Theme.radius.md)
        }

        function test_navRailFollowsClicksAndArrowKeys() {
            const second = rail.topPadding + Theme.size.railItemHeight + Theme.space.xs + Theme.size.railItemHeight / 2
            mouseClick(rail, rail.width / 2, second)
            compare(rail.currentIndex, 1)
            rail.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Down)
            compare(rail.currentIndex, 2)
            keyClick(Qt.Key_Down)
            compare(rail.currentIndex, 2)
            compare(railActivations.count, 2)
        }

        function test_R12_arrowKeysFollowTheOrderTheRailIsDrawnIn() {
            const bar = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nNavRail { x: 0; y: 0; height: 400; currentIndex: 1\n'
                + '  onActivated: page => currentIndex = page\n'
                + '  model: [{ text: "A", icon: "house", page: 0 }, { text: "B", icon: "monitor", page: 1 },'
                + ' { text: "H", icon: "circle-help", page: 3, bottom: true },'
                + ' { text: "S", icon: "settings-2", page: 2, bottom: true }] }', root)
            compare(bar.drawnPages, [0, 1, 3, 2])
            bar.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Down)
            compare(bar.currentIndex, 3)
            keyClick(Qt.Key_Down)
            compare(bar.currentIndex, 2)
            keyClick(Qt.Key_Down)
            compare(bar.currentIndex, 2)
            keyClick(Qt.Key_Up)
            compare(bar.currentIndex, 3)
            keyClick(Qt.Key_Up)
            compare(bar.currentIndex, 1)
            bar.destroy()
        }

        function test_navRailIndicatorFollowsAReplacedModel() {
            const pages = rail.model
            rail.currentIndex = 1
            rail.model = pages.map(page => ({ text: page.text + " page", icon: page.icon }))
            const pill = findChild(rail, "navRailPill")
            let second = null
            tryVerify(() => {
                second = findChild(rail, "navItem1")
                return second !== null && second.text === "Two page"
            })
            const top = second.parent
            tryVerify(() => pill.visible)
            tryVerify(() => second.height > 0)
            tryVerify(() => Math.abs(pill.y - (top.y + second.y)) < 0.5)
            compare(pill.height, second.height)
            rail.model = pages
            rail.currentIndex = 0
        }

        function test_v4_aBottomPageSitsBelowTheFooterAndKeepsItsIndex() {
            const bar = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nNavRail { x: 0; y: 0; height: 400; currentIndex: 2\n'
                + '  model: [{ text: "A", icon: "house" }, { text: "B", icon: "monitor" },'
                + ' { text: "S", icon: "settings-2", bottom: true }]\n'
                + '  NavItem { objectName: "railHelp"; text: "Help"; iconName: "circle-help" } }', root)
            waitForItemPolished(bar)
            const settings = findChild(bar, "navItem2")
            const help = findChild(bar, "railHelp")
            verify(settings !== null && help !== null)
            compare(bar.currentItem, settings)
            verify(settings.mapToItem(bar, 0, 0).y > help.mapToItem(bar, 0, 0).y)
            verify(settings.mapToItem(bar, 0, 0).y > findChild(bar, "navItem1").mapToItem(bar, 0, 0).y)
            const pill = findChild(bar, "navRailPill")
            tryVerify(() => Math.abs(pill.mapToItem(bar, 0, 0).y - settings.mapToItem(bar, 0, 0).y) < 0.5)
            bar.destroy()
        }

        function test_settingsRowResetsWhileOverridden() {
            const reset = findChild(settingsRow, "reset")
            verify(reset.visible)
            mouseClick(reset)
            compare(resets.count, 1)
            settingsRow.overridden = false
            verify(!reset.visible)
        }

        function test_settingsRowResetByKeyboardHandsFocusToTheControl() {
            const reset = findChild(settingsRow, "reset")
            reset.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Space)
            compare(resets.count, 1)
            verify(rowSwitch.activeFocus)
        }

        function test_settingsRowMarksTheSearchedWords() {
            const title = findChild(settingsRow, "title")
            compare(title.textFormat, Text.PlainText)
            settingsRow.title = "Frame rate & <limit>"
            settingsRow.highlight = "RATE lim"
            compare(title.textFormat, Text.StyledText)
            verify(title.text.indexOf(">rate</font>") >= 0)
            verify(title.text.indexOf(" &amp; &lt;<font") >= 0)
            verify(title.text.indexOf(">lim</font>it&gt;") >= 0)
            settingsRow.highlight = ""
            compare(title.text, "Frame rate & <limit>")
            settingsRow.title = "Setting"
        }

        function test_settingsRowKeepsItsExplanationBehindInfo() {
            const info = findChild(settingsRow, "info")
            const note = findChild(settingsRow, "note")
            verify(!info.visible)
            settingsRow.description = "How many frames per second"
            verify(info.visible)
            verify(findChild(settingsRow, "description") === null)
            compare(info.info, "How many frames per second")
            compare(info.title, "Setting")
            compare(settingsRow.Accessible.description, "How many frames per second")
            settingsRow.highlight = "frames"
            verify(info.visible)
            verify(findChild(settingsRow, "description") === null)
            settingsRow.highlight = ""
            verify(info.visible)
            verify(!note.visible)
            settingsRow.note = "Global default: 60"
            verify(note.visible)
            compare(note.text, "Global default: 60")
            settingsRow.note = ""
            settingsRow.description = ""
        }

        function test_settingsRowShowsItsKeysAndNestsUnderTheRowAbove() {
            const keys = findChild(settingsRow, "keys")
            const title = findChild(settingsRow, "title")
            verify(!keys.visible)
            settingsRow.keys = ["Ctrl", "F7"]
            verify(keys.visible)
            compare(keys.children.length >= 2, true)
            const plainX = title.mapToItem(settingsRow, 0, 0).x
            compare(plainX, Theme.size.settingRowPaddingH)
            settingsRow.nested = true
            compare(title.mapToItem(settingsRow, 0, 0).x, Theme.size.settingNest)
            settingsRow.nested = false
            settingsRow.keys = []
            verify(!keys.visible)
        }

        function test_settingsRowIsAtLeastOneInlineRowTall() {
            verify(settingsRow.height >= Theme.size.settingRow)
        }

        function test_infoOpensOnHoverAndStaysOnceClicked() {
            const info = createTemporaryQmlObject('import GameScrcpy.Controls\nInfoButton { x: 40; y: 40; title: "Frame rate"; info: "How many frames"; delay: 50 }', root)
            compare(info.Accessible.description, "How many frames")
            mouseMove(info, info.width / 2, info.height / 2)
            verify(!info.shown)
            tryVerify(() => info.shown)
            compare(findChild(info, "bubbleTitle").text, "Frame rate")
            compare(findChild(info, "bubbleText").text, "How many frames")
            mouseMove(root, 1, 1)
            tryVerify(() => !info.shown)
            verify(!info.pinned)

            mouseClick(info)
            verify(info.pinned)
            verify(info.shown)
            mouseMove(root, 1, 1)
            wait(info.delay * 2)
            verify(info.shown)
            mouseClick(info)
            verify(!info.pinned)
            tryVerify(() => !info.shown)
        }

        function test_infoLeavesTheHoverAloneWhenThePointerPassesBy() {
            const info = createTemporaryQmlObject('import GameScrcpy.Controls\nInfoButton { x: 40; y: 40; title: "A"; info: "B"; delay: 200 }', root)
            mouseMove(info, info.width / 2, info.height / 2)
            mouseMove(root, 1, 1)
            wait(info.delay * 2)
            verify(!info.shown)
        }

        function test_infoWorksFromTheKeyboardAndClosesOnEscape() {
            const info = createTemporaryQmlObject('import GameScrcpy.Controls\nInfoButton { x: 40; y: 40; title: "A"; info: "B" }', root)
            info.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Return)
            verify(info.pinned)
            verify(info.shown)
            keyClick(Qt.Key_Space)
            verify(!info.pinned)
            tryVerify(() => !info.shown)
            keyClick(Qt.Key_Space)
            verify(info.shown)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !info.shown)
            verify(!info.pinned)
            verify(info.activeFocus)
        }

        function test_infoClickedWithTheMouseClosesOnEscapeAndWhenHidden() {
            const info = createTemporaryQmlObject('import GameScrcpy.Controls\nInfoButton { x: 40; y: 40; title: "A"; info: "B" }', root)
            mouseClick(info)
            verify(info.pinned)
            verify(info.shown)
            verify(!info.visualFocus)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !info.shown)
            verify(!info.pinned)

            mouseClick(info)
            verify(info.shown)
            info.visible = false
            tryVerify(() => !info.shown)
            verify(!info.pinned)
        }

        function test_numberScaleMapsLinearValues() {
            const numbers = createTemporaryQmlObject('import GameScrcpy.Controls\nNumberScale { minimum: 0; maximum: 8192; from: 480; to: 3200; step: 40 }', root)
            compare(numbers.position(480), 0)
            compare(numbers.position(3200), 1)
            fuzzyCompare(numbers.position(1920), 0.5294, 0.001)
            compare(numbers.position(4000), 1)
            compare(numbers.valueAt(0.53), 1920)
            compare(numbers.valueAt(1), 3200)
            compare(numbers.stepped(1700, 1), 1740)
            compare(numbers.stepped(8180, 1), 8192)
            compare(numbers.stepped(10, -1), 0)
        }

        function test_numberScaleMapsLogarithmicValues() {
            const numbers = createTemporaryQmlObject('import GameScrcpy.Controls\nNumberScale { minimum: 0.5; maximum: 100; from: 1; to: 100; decimals: 1; logarithmic: true }', root)
            compare(numbers.position(1), 0)
            fuzzyCompare(numbers.position(10), 0.5, 1e-9)
            fuzzyCompare(numbers.position(8), 0.4515, 0.001)
            compare(numbers.valueAt(0.5), 10)
            compare(numbers.valueAt(0.45), 7.9)
            compare(numbers.valueAt(0.6), 16)
            compare(numbers.stepped(8, 1), 9)
            compare(numbers.stepped(12, 1), 13)
            compare(numbers.stepped(12, -1), 11)
            compare(numbers.stepped(100, 1), 100)
            compare(numbers.stepped(0.5, -1), 0.5)
        }

        function test_numberScaleReadsTypedNumbers() {
            const numbers = createTemporaryQmlObject('import GameScrcpy.Controls\nNumberScale { decimals: 1 }', root)
            compare(numbers.parse(" 12.34 "), 12.3)
            compare(numbers.parse("\uFF11\uFF12\uFF0C\uFF15"), 12.5)
            verify(Number.isNaN(numbers.parse("")))
            verify(Number.isNaN(numbers.parse("abc")))
            compare(numbers.text(8), "8.0")
            verify(numbers.accepts(100))
            verify(!numbers.accepts(100.1))
        }

        function numberField(): var {
            const field = createTemporaryQmlObject('import GameScrcpy.Controls\nNumberField { x: 40; y: 120; unit: "fps"; value: 60; numbers: NumberScale { minimum: 0; maximum: 240 } }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "submitted" }', root)
            spy.target = field
            return { field: field, spy: spy }
        }

        function test_numberFieldSubmitsTypedNumbersInRange() {
            const { field, spy } = numberField()
            compare(field.text, "60")
            field.forceActiveFocus(Qt.TabFocusReason)
            field.selectAll()
            keyClick(Qt.Key_9)
            keyClick(Qt.Key_0)
            keyClick(Qt.Key_Return)
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], 90)
            compare(field.errorText, "")
        }

        function test_numberFieldRefusesNumbersOutOfRangeUntilEscape() {
            const { field, spy } = numberField()
            field.forceActiveFocus(Qt.TabFocusReason)
            field.selectAll()
            keyClick(Qt.Key_3)
            keyClick(Qt.Key_0)
            keyClick(Qt.Key_0)
            keyClick(Qt.Key_Return)
            compare(spy.count, 0)
            compare(field.errorText, "Enter 0 to 240 fps")
            keyClick(Qt.Key_Escape)
            compare(field.errorText, "")
            compare(field.text, "60")
            compare(spy.count, 0)
        }

        function test_R11_aNumberFieldKeepsATypedNumberWhileItsValueMoves() {
            const { field, spy } = numberField()
            field.forceActiveFocus(Qt.TabFocusReason)
            field.selectAll()
            keyClick(Qt.Key_9)
            compare(field.text, "9")
            field.value = 120
            compare(field.text, "9")
            keyClick(Qt.Key_Escape)
            compare(field.text, "120")
            compare(spy.count, 0)
        }

        function test_R12_aNumberFieldThrowsAwayATypedNumberThatItsValueReplaced() {
            const { field, spy } = numberField()
            field.forceActiveFocus(Qt.TabFocusReason)
            field.selectAll()
            keyClick(Qt.Key_9)
            compare(field.text, "9")
            field.value = 120
            keyClick(Qt.Key_Return)
            compare(spy.count, 0)
            compare(field.text, "120")
            compare(field.errorText, "")
        }

        function test_R12_aNumberFieldThrowsAwayATypedNumberWhenItLosesFocusAfterTheValueMoved() {
            const { field, spy } = numberField()
            field.forceActiveFocus(Qt.TabFocusReason)
            field.selectAll()
            keyClick(Qt.Key_8)
            compare(field.text, "8")
            field.value = 30
            root.forceActiveFocus()
            compare(spy.count, 0)
            compare(field.text, "30")
            compare(field.errorText, "")
        }

        function test_R12_aNumberFieldTakesTheNumberTypedAfterAReplace() {
            const { field, spy } = numberField()
            field.forceActiveFocus(Qt.TabFocusReason)
            field.selectAll()
            keyClick(Qt.Key_9)
            field.value = 120
            keyClick(Qt.Key_Return)
            compare(field.text, "120")
            field.forceActiveFocus(Qt.TabFocusReason)
            field.selectAll()
            keyClick(Qt.Key_1)
            keyClick(Qt.Key_0)
            keyClick(Qt.Key_5)
            keyClick(Qt.Key_Return)
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], 105)
            compare(field.errorText, "")
        }

        function test_R10_numberFieldClampsATypedNumberIntoTheRange() {
            const field = createTemporaryQmlObject('import GameScrcpy.Controls\nNumberField { x: 40; y: 120; unit: "fps"; value: 60; clampInput: true; numbers: NumberScale { minimum: 0; maximum: 240 } }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "submitted" }', root)
            spy.target = field
            field.forceActiveFocus(Qt.TabFocusReason)
            field.selectAll()
            keyClick(Qt.Key_9)
            keyClick(Qt.Key_9)
            keyClick(Qt.Key_9)
            keyClick(Qt.Key_Return)
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], 240)
            compare(field.errorText, "")

            field.numbers.minimum = 10
            field.forceActiveFocus(Qt.TabFocusReason)
            field.selectAll()
            keyClick(Qt.Key_0)
            keyClick(Qt.Key_Return)
            compare(spy.count, 2)
            compare(spy.signalArguments[1][0], 10)
            compare(field.errorText, "")
        }

        function test_R10_numberFieldPutsTheOldNumberBackWhenTheTextIsNotANumber() {
            const field = createTemporaryQmlObject('import GameScrcpy.Controls\nNumberField { x: 40; y: 120; unit: "fps"; value: 60; clampInput: true; numbers: NumberScale { minimum: 0; maximum: 240 } }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "submitted" }', root)
            spy.target = field
            field.forceActiveFocus(Qt.TabFocusReason)
            field.selectAll()
            keyClick(Qt.Key_A)
            keyClick(Qt.Key_Return)
            compare(spy.count, 0)
            compare(field.text, "60")
            compare(field.errorText, "Enter 0 to 240 fps")
        }

        function test_numberFieldNudgesWithArrowKeys() {
            const { field, spy } = numberField()
            field.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Up)
            keyClick(Qt.Key_Down)
            compare(spy.count, 2)
            compare(spy.signalArguments[0][0], 61)
            compare(spy.signalArguments[1][0], 59)
        }

        function test_numberFieldShowsAWordWhileAutomatic() {
            const { field, spy } = numberField()
            const unit = findChild(field, "unit")
            verify(unit.visible)
            field.automatic = true
            field.word = "Auto"
            compare(field.text, "Auto")
            verify(!unit.visible)
            compare(field.color, Theme.colors.textSecondary)
            field.forceActiveFocus(Qt.TabFocusReason)
            compare(field.text, "")
            root.forceActiveFocus()
            compare(field.text, "Auto")
            compare(spy.count, 0)
        }

        function test_numberFieldPrefixSitsBeforeTheNumber() {
            const field = createTemporaryQmlObject('import GameScrcpy.Controls\nNumberField { x: 40; y: 120; width: 120; prefix: "X"; unit: "%"; value: 76; numbers: NumberScale { decimals: 1 } }', root)
            const prefix = findChild(field, "prefix")
            verify(prefix.visible)
            compare(prefix.text, "X")
            compare(prefix.color, Theme.colors.textTertiary)
            compare(prefix.x, field.edge)
            verify(field.leftPadding >= prefix.x + prefix.width)
            compare(field.text, "76.0")
            field.prefix = ""
            verify(!prefix.visible)
            compare(field.leftPadding, field.edge)
        }

        function tickLabel(slider: var, text: string): var {
            for (const child of slider.children) {
                if (child.objectName === "tick" && child.text === text)
                    return child
            }
            return null
        }

        function test_sliderTickLabelsJumpWithoutMovingTheKnob() {
            const ticked = createTemporaryQmlObject('import GameScrcpy.Controls\nSlider { x: 20; y: 200; width: 300; value: 0.2; showValue: false; ticks: [{ position: 0, text: "1", current: false }, { position: 0.5, text: "10", current: true }, { position: 1, text: "100", current: false }] }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "tickActivated" }', root)
            spy.target = ticked
            compare(ticked.implicitHeight, Theme.size.slider + Theme.space.md + Theme.space.xxs)
            const first = tickLabel(ticked, "1")
            const middle = tickLabel(ticked, "10")
            const last = tickLabel(ticked, "100")
            compare(middle.font.weight, Font.DemiBold)
            compare(first.font.weight, Font.Normal)
            fuzzyCompare(first.mapToItem(ticked, first.width / 2, 0).x, ticked.leftPadding, 0.5)
            fuzzyCompare(last.mapToItem(ticked, last.width / 2, 0).x, ticked.leftPadding + ticked.availableWidth, 0.5)
            mouseClick(middle)
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], 1)
            compare(ticked.value, 0.2)
        }

        function test_sliderGreysItsFillWhileAutomaticAndShowsTheDraggedValue() {
            const plain = createTemporaryQmlObject('import GameScrcpy.Controls\nSlider { x: 20; y: 260; width: 300; from: 0; to: 100; value: 50; showValue: true }', root)
            const knob = findChild(plain, "knob")
            const fill = findChild(plain, "fill")
            compare(fill.color, Theme.colors.accent)
            plain.automatic = true
            compare(fill.color, Theme.colors.textDisabled)
            plain.automatic = false
            compare(fill.color, Theme.colors.accent)
            compare(plain.valueText, "50")
            const center = knob.mapToItem(plain, knob.width / 2, knob.height / 2)
            mousePress(plain, center.x, center.y)
            mouseMove(plain, plain.leftPadding + 0.75 * plain.availableWidth, center.y)
            compare(plain.valueText, "75")
            mouseRelease(plain, plain.leftPadding + 0.75 * plain.availableWidth, center.y)
        }

        function test_r10SliderJumpsToWhereTheTrackIsClicked() {
            slider.to = 100
            slider.value = 20
            mouseClick(slider, slider.leftPadding + 0.75 * slider.availableWidth, slider.height / 2)
            verify(moves.count >= 1)
            fuzzyCompare(moves.signalArguments[moves.count - 1][0], 75, 1)
            compare(slider.value, 20)
        }

        function test_R10_aSwitchOnlyReportsTheUsersChoice() {
            const plain = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSwitch { x: 20; y: 700; property int asked: 0; onToggled: on => asked++ }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "toggled" }', root)
            spy.target = plain
            mouseClick(plain, plain.width / 2, plain.height / 2)
            compare(spy.count, 1)
            compare(plain.asked, 1)
            verify(!plain.checked)
            plain.checked = true
            verify(plain.checked)
            plain.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Space)
            compare(spy.count, 2)
            verify(plain.checked)
            plain.destroy()
            spy.destroy()
        }

        function test_R10_aSwitchFollowsAModelItsCallerWrites() {
            const wired = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\n'
                + 'Switch { objectName: "wired"; x: 20; y: 700; property bool on: false; checked: on; onToggled: value => on = value }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "toggled" }', root)
            spy.target = wired
            verify(!wired.checked)
            mouseClick(wired, wired.width / 2, wired.height / 2)
            compare(spy.count, 1)
            verify(wired.checked)
            wired.on = false
            verify(!wired.checked)
            wired.on = true
            verify(wired.checked)
            wired.destroy()
            spy.destroy()
        }

        function test_R10_aCheckboxOnlyReportsTheUsersChoice() {
            const box = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nCheckbox { x: 20; y: 740; tristate: true; checkState: Qt.PartiallyChecked }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "toggled" }', root)
            spy.target = box
            mouseClick(box, box.width / 2, box.height / 2)
            compare(spy.count, 1)
            compare(box.checkState, Qt.PartiallyChecked)
            box.checkState = Qt.Checked
            compare(box.checkState, Qt.Checked)
            verify(box.checked)
            box.checkState = Qt.Unchecked
            verify(!box.checked)
            box.destroy()
            spy.destroy()
        }

        function test_R10_aSegmentedControlOnlyReportsTheUsersChoice() {
            const bar = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSegmentedControl { x: 20; y: 780; model: ["A", "B"]; currentIndex: 0 }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "activated" }', root)
            spy.target = bar
            mouseClick(bar, bar.width * 0.75, bar.height / 2)
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], 1)
            compare(bar.currentIndex, 0)
            bar.currentIndex = 1
            compare(bar.currentIndex, 1)
            bar.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Left)
            compare(spy.count, 2)
            compare(spy.signalArguments[1][0], 0)
            compare(bar.currentIndex, 1)
            bar.destroy()
            spy.destroy()
        }

        function test_R10_aTabsRowOnlyReportsTheUsersChoice() {
            const row = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nTabs { x: 20; y: 820; model: ["A", "B"]; currentIndex: 0 }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "activated" }', root)
            spy.target = row
            const strip = findChild(row, "tabsRow")
            mouseClick(strip.children[1])
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], 1)
            compare(row.currentIndex, 0)
            row.currentIndex = 1
            compare(row.currentIndex, 1)
            row.destroy()
            spy.destroy()
        }

        function test_R10_aSelectOnlyReportsTheUsersChoice() {
            const picker = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSelect { x: 20; y: 860; model: ["A", "B"]; currentIndex: 0 }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "activated" }', root)
            spy.target = picker
            picker.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Down)
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], 1)
            compare(picker.currentIndex, 0)
            compare(picker.displayText, "A")
            picker.currentIndex = 1
            compare(picker.displayText, "B")
            picker.destroy()
            spy.destroy()
        }

        function test_R10_aSliderOnlyReportsTheMoveAndFollowsTheModel() {
            const bar = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSlider { x: 20; y: 900; from: 0; to: 100; value: 20 }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "moved" }', root)
            spy.target = bar
            mouseClick(bar, bar.leftPadding + 0.75 * bar.availableWidth, bar.height / 2)
            verify(spy.count >= 1)
            fuzzyCompare(spy.signalArguments[spy.count - 1][0], 75, 1)
            compare(bar.value, 20)
            bar.value = 40
            compare(bar.value, 40)
            tryCompare(bar, "visualPosition", 0.4)
            bar.destroy()
            spy.destroy()
        }

        function test_R11_aSliderReportsTheValueTheUserDroppedOnce() {
            const bar = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSlider { x: 20; y: 900; from: 0; to: 100; value: 20 }', root)
            const moved = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "moved" }', root)
            const edited = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "valueEdited" }', root)
            moved.target = bar
            edited.target = bar
            const x = bar.leftPadding + 0.6 * bar.availableWidth
            mousePress(bar, bar.leftPadding + 0.2 * bar.availableWidth, bar.height / 2)
            mouseMove(bar, x, bar.height / 2)
            verify(bar.pressed)
            compare(edited.count, 0)
            mouseRelease(bar, x, bar.height / 2)
            compare(edited.count, 1)
            fuzzyCompare(edited.signalArguments[0][0], 60, 1)
            compare(moved.count, edited.count)
            compare(bar.value, 20)
            bar.destroy()
            moved.destroy()
            edited.destroy()
        }

        function test_R11_aClickOnTheTrackReportsWhichValueWasWanted() {
            const bar = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSlider { x: 20; y: 900; from: 0; to: 100; value: 20 }', root)
            const edited = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "valueEdited" }', root)
            edited.target = bar
            mouseClick(bar, bar.leftPadding + 0.9 * bar.availableWidth, bar.height / 2)
            compare(edited.count, 1)
            fuzzyCompare(edited.signalArguments[0][0], 90, 1)
            compare(bar.value, 20)
            bar.destroy()
            edited.destroy()
        }

        function test_R11_theArrowKeysReportTheValueTheyAskFor() {
            const bar = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSlider { x: 20; y: 900; from: 0; to: 10; stepSize: 1; value: 5 }', root)
            const edited = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "valueEdited" }', root)
            edited.target = bar
            bar.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Right)
            compare(edited.count, 1)
            fuzzyCompare(edited.signalArguments[0][0], 6, 0.01)
            compare(bar.value, 5)
            bar.destroy()
            edited.destroy()
        }

        function test_R11_aSwitchTakesTheDraggedPositionAsTheWantedValue() {
            const toggle = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSwitch { x: 20; y: 700; property bool on: false; checked: on; onToggled: value => on = value }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "toggled" }', root)
            spy.target = toggle
            mousePress(toggle, toggle.width / 2, toggle.height / 2)
            mouseMove(toggle, toggle.width - 2, toggle.height / 2)
            mouseRelease(toggle, toggle.width - 2, toggle.height / 2)
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], true)
            verify(toggle.checked)
            toggle.on = false
            verify(!toggle.checked)
            toggle.destroy()
            spy.destroy()
        }

        function test_R11_aSwitchReportsOnePressAndKeepsItsCallerValue() {
            const toggle = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSwitch { x: 20; y: 700; property int asked: 0; onToggled: on => asked++ }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "toggled" }', root)
            spy.target = toggle
            mousePress(toggle, toggle.width / 2, toggle.height / 2)
            verify(toggle.pressed)
            mouseRelease(toggle, toggle.width / 2, toggle.height / 2)
            verify(!toggle.pressed)
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], true)
            compare(toggle.asked, 1)
            verify(!toggle.checked)
            toggle.destroy()
            spy.destroy()
        }

        function test_R11_everyToggleReportsTheSameValueItsCallerSees() {
            const row = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nColumn { Switch { objectName: "sw"; checked: true } '
                + 'Checkbox { objectName: "cb"; checkState: Qt.Checked } RadioButton { objectName: "rb"; checked: false } }', root)
            for (const name of ["sw", "cb", "rb"]) {
                const control = findChild(row, name)
                const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "toggled" }', root)
                spy.target = control
                mouseClick(control, control.width / 2, control.height / 2)
                compare(spy.count, 1, name)
                compare(spy.signalArguments[0][0], !control.checked, name)
                spy.destroy()
            }
            row.destroy()
        }

        function test_R11_aSelectKeepsTheChoiceItsCallerHolds() {
            const picker = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSelect { x: 20; y: 860; model: ["A", "B"]; currentIndex: 0 }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "activated" }', root)
            spy.target = picker
            picker.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Down)
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], 1)
            compare(picker.currentIndex, 0)
            compare(picker.displayText, "A")
            picker.currentIndex = 1
            compare(picker.displayText, "B")
            picker.model = ["C", "D"]
            compare(picker.displayText, "D")
            picker.destroy()
            spy.destroy()
        }

        function test_R11_aNavRailReportsThePageWithoutTakingIt() {
            const rail = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nNavRail { x: 0; y: 0; currentIndex: 0; '
                + 'model: [{ text: "A", icon: "house" }, { text: "B", icon: "monitor" }] }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "activated" }', root)
            spy.target = rail
            const second = rail.topPadding + Theme.size.railItemHeight + Theme.space.xs + Theme.size.railItemHeight / 2
            mouseClick(rail, rail.width / 2, second)
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], 1)
            compare(rail.currentIndex, 0)
            rail.currentIndex = 1
            compare(rail.currentIndex, 1)
            rail.destroy()
            spy.destroy()
        }

        function test_R11_theIndicatorFollowsTheCurrentItemWhenTheModelIsReplacedWithTheSameCount() {
            const bar = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSegmentedControl { x: 20; y: 780; currentIndex: 1\n'
                + '  model: ["A", "B"] }', root)
            waitForItemPolished(bar)
            const first = bar.currentItem
            verify(first !== null)
            compare(first.index, 1)
            tryCompare(findChild(bar, "segmentedIndicator"), "x", first.x)
            bar.model = ["C", "D"]
            waitForItemPolished(bar)
            const replaced = bar.currentItem
            verify(replaced !== null)
            verify(replaced !== first)
            compare(replaced.text, "D")
            const indicator = findChild(bar, "segmentedIndicator")
            tryVerify(() => replaced.x > 0 && indicator.x === replaced.x && indicator.width === replaced.width)
            bar.destroy()

            const row = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nTabs { x: 20; y: 820; currentIndex: 1\n'
                + '  model: ["A", "B"] }', root)
            waitForItemPolished(row)
            verify(row.currentItem !== null)
            compare(row.currentItem.text, "B")
            row.model = ["C", "D"]
            waitForItemPolished(row)
            verify(row.currentItem !== null)
            compare(row.currentItem.text, "D")
            row.destroy()

            const rail = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nNavRail { x: 0; y: 0; currentIndex: 1\n'
                + '  model: [{ text: "A", icon: "house" }, { text: "B", icon: "monitor" }] }', root)
            waitForItemPolished(rail)
            verify(rail.currentItem !== null)
            compare(rail.currentItem.text, "B")
            rail.model = [{ text: "C", icon: "house" }, { text: "D", icon: "monitor" }]
            waitForItemPolished(rail)
            verify(rail.currentItem !== null)
            compare(rail.currentItem.text, "D")
            rail.destroy()
        }

        function test_R11_aTooltipNeverTakesTheClickItCovers() {
            const host = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nItem { width: 200; height: 80\n'
                + '  Button { id: target; objectName: "under"; x: 20; y: 0; width: 120; height: 40; text: "Under" }\n'
                + '  Tooltip { parent: target; wanted: true; delay: 0; x: 0; y: 0; width: target.width; height: target.height; text: "Over" } }', root)
            const button = findChild(host, "under")
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "clicked" }', root)
            spy.target = button
            const tip = findChild(host, "tooltipDetail")
            verify(tip !== null)
            mouseClick(button, button.width / 2, button.height / 2)
            compare(spy.count, 1)
            host.destroy()
            spy.destroy()
        }

        function test_R11_aSliderReportsItsLastValueBeforeThePressEnds() {
            const bar = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSlider { x: 20; y: 900; from: 0; to: 100; value: 20\n'
                + '  property bool pressedWhenEdited: false; property int releases: 0\n'
                + '  onValueEdited: pressedWhenEdited = pressed\n'
                + '  onPressedChanged: { if (!pressed) releases++ } }', root)
            mouseClick(bar, bar.leftPadding + 0.2 * bar.availableWidth, bar.height / 2)
            compare(bar.releases, 1)
            mousePress(bar, bar.leftPadding + 0.2 * bar.availableWidth, bar.height / 2)
            mouseMove(bar, bar.leftPadding + 0.7 * bar.availableWidth, bar.height / 2)
            mouseRelease(bar, bar.leftPadding + 0.7 * bar.availableWidth, bar.height / 2)
            verify(bar.pressedWhenEdited)
            compare(bar.releases, 2)
            verify(!bar.pressed)
            bar.destroy()
        }

        function test_R11_aKeyMapperThatTakesTheKeyCommitsAndTheSliderAddsNothing() {
            const bar = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSlider { x: 20; y: 900; from: 0; to: 1; value: 0.5; property real stored: -1\n'
                + '  keyMapper: key => { if (key !== Qt.Key_Right) return undefined; stored = 0.75; return 0.75 } }', root)
            const edited = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "valueEdited" }', root)
            edited.target = bar
            bar.forceActiveFocus(Qt.TabFocusReason)
            keyClick(Qt.Key_Right)
            compare(bar.stored, 0.75)
            compare(edited.count, 0)
            keyClick(Qt.Key_Left)
            compare(edited.count, 1)
            fuzzyCompare(edited.signalArguments[0][0], 0.4, 0.001)
            bar.destroy()
            edited.destroy()
        }

        function test_R11_aSliderShowsItsFocusRingOnlyForKeyboardFocus() {
            const bar = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSlider { x: 20; y: 900; from: 0; to: 100; value: 20 }', root)
            mouseClick(bar, bar.leftPadding + 0.2 * bar.availableWidth, bar.height / 2)
            verify(bar.activeFocus)
            verify(!bar.visualFocus)
            bar.focus = false
            bar.forceActiveFocus(Qt.TabFocusReason)
            verify(bar.visualFocus)
            bar.destroy()
        }

        function test_R11_clickingAnOpenSelectClosesIt() {
            const box = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSelect { x: 20; y: 600; model: ["A", "B", "C"] }', root)
            mouseClick(box)
            tryVerify(() => box.popup.opened)
            verify(!box.visualFocus)
            mouseClick(box)
            tryVerify(() => !box.popup.visible)
            box.destroy()
        }

        function test_R11_aSelectHighlightsTheRowUnderThePointerAndDimsWhenDisabled() {
            const box = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSelect { x: 20; y: 600; model: ["A", "B", "C"] }', root)
            compare(box.opacity, 1)
            mouseClick(box)
            tryVerify(() => box.popup.opened)
            const row = box.popup.contentItem.itemAtIndex(2)
            verify(row !== null)
            mouseMove(row, row.width / 2, row.height / 2)
            tryCompare(box, "highlighted", 2)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !box.popup.visible)
            box.enabled = false
            compare(box.opacity, Theme.disabledOpacity)
            box.destroy()
        }

        function test_R12_aTooltipBuildsItsSurfaceWhenItIsFirstShown() {
            const tip = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nTooltip { x: 20; y: 700; delay: 0; text: "Later" }',
                root)
            compare(tip.contentItem, null)
            tip.wanted = true
            tryVerify(() => tip.opened)
            verify(tip.contentItem !== null)
            tip.wanted = false
            tryVerify(() => !tip.visible)
            verify(tip.contentItem !== null)
            tip.destroy()
        }

        function test_R11_aHiddenTooltipHoldsNoTextUntilItIsShown() {
            const tip = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nTooltip { x: 20; y: 700; delay: 0; text: "Later"; shortcut: "Ctrl K"; detail: "More" }',
                root)
            compare(findChild(tip, "tooltipDetail"), null)
            verify(tip.implicitWidth > 0)
            verify(tip.implicitHeight > 0)
            tip.wanted = true
            tryVerify(() => tip.opened)
            const detail = findChild(tip, "tooltipDetail")
            verify(detail !== null)
            compare(detail.text, "More")
            verify(tip.implicitWidth > 2 * tip.horizontalPadding)
            tip.wanted = false
            tryVerify(() => !tip.visible)
            tryVerify(() => findChild(tip, "tooltipDetail") === null)
            tip.destroy()
        }

        function test_R11_aTooltipIsDrawnAboveAClippingParent() {
            const host = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nItem { x: 20; y: 600; width: 200; height: 40; clip: true\n'
                + '  Button { width: 120; height: 40; text: "Under"\n'
                + '    Tooltip { objectName: "clippedTip"; wanted: true; delay: 0; text: "Shown above" } } }', root)
            const tip = findChild(host, "clippedTip")
            tryVerify(() => tip.opened)
            const surface = tip.contentItem
            verify(surface.parent !== tip)
            const bottom = surface.mapToItem(null, 0, surface.height).y
            verify(bottom <= host.mapToItem(null, 0, 0).y)
            host.destroy()
        }

        function test_R11_aTooltipAtTheTopOfTheWindowOpensBelowItsAnchor() {
            const host = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nButton { x: 300; y: 0; width: 120; height: 40; text: "Top"\n'
                + '  Tooltip { objectName: "topTip"; wanted: true; delay: 0; text: "Below" } }', root)
            const tip = findChild(host, "topTip")
            tryVerify(() => tip.opened)
            const top = tip.contentItem.mapToItem(null, 0, 0).y
            verify(top >= host.mapToItem(null, 0, host.height).y)
            host.destroy()
        }

        function test_R10_aTextFieldKeepsTheTextItsCallerSets() {
            const input = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nTextField { x: 20; y: 940; text: "start"; property int done: 0; onEditingFinished: done++ }', root)
            input.forceActiveFocus(Qt.TabFocusReason)
            input.selectAll()
            keyClick("x")
            compare(input.text, "x")
            input.text = "model"
            compare(input.text, "model")
            root.forceActiveFocus()
            compare(input.done, 1)
            input.destroy()
        }

        function test_R11_aTextFieldFollowsTheValueOfItsCaller() {
            const panel = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\n'
                + 'Item { id: panel; width: 400; height: 120; property string stored: "Alpha"\n'
                + '  TextField { id: field; objectName: "field"; width: panel.width; value: panel.stored } }', root)
            const field = findChild(panel, "field")
            compare(field.text, "Alpha")
            field.text = "typed"
            panel.stored = "Beta"
            compare(field.text, "Beta")
            field.text = "typed again"
            panel.stored = "Gamma"
            compare(field.text, "Gamma")
            panel.destroy()
        }

        function test_R11_aTextFieldHoldsATypedEditUntilTheValueMoves() {
            const panel = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\n'
                + 'Item { id: panel; width: 400; height: 120; property string stored: "Alpha"\n'
                + '  TextField { id: field; objectName: "field"; width: panel.width; value: panel.stored } }', root)
            const field = findChild(panel, "field")
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "edited" }', root)
            spy.target = field
            field.forceActiveFocus(Qt.TabFocusReason)
            field.selectAll()
            keyClick("x")
            compare(field.text, "x")
            panel.stored = "Beta"
            compare(field.text, "x")
            keyClick(Qt.Key_Return)
            compare(spy.count, 0)
            compare(field.text, "Beta")
            panel.destroy()
            spy.destroy()
        }

        function test_R11_aTextFieldWritesTheEditToTheObjectItShows() {
            const panel = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\n'
                + 'Item { id: panel; width: 400; height: 120; property QtObject target: first\n'
                + '  QtObject { id: first; objectName: "first"; property string name: "Alpha" }\n'
                + '  QtObject { id: second; objectName: "second"; property string name: "Beta" }\n'
                + '  TextField { objectName: "field"; width: panel.width; value: panel.target.name\n'
                + '    onEdited: entered => panel.target.name = entered } }', root)
            const field = findChild(panel, "field")
            const first = findChild(panel, "first")
            const second = findChild(panel, "second")
            compare(field.text, "Alpha")
            panel.target = second
            compare(field.text, "Beta")
            field.forceActiveFocus(Qt.TabFocusReason)
            field.selectAll()
            keyClick("y")
            keyClick(Qt.Key_Return)
            compare(second.name, "y")
            compare(first.name, "Alpha")
            compare(field.text, "y")
            panel.destroy()
        }

        function test_R11_aTextFieldCommitsOnceForOneEnter() {
            const panel = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\n'
                + 'Item { id: panel; width: 400; height: 120; property string stored: ""\n'
                + '  TextField { objectName: "field"; width: panel.width; value: panel.stored\n'
                + '    onEdited: entered => panel.stored = entered } }', root)
            const field = findChild(panel, "field")
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "edited" }', root)
            spy.target = field
            field.forceActiveFocus(Qt.TabFocusReason)
            keyClick("a")
            keyClick(Qt.Key_Return)
            compare(spy.count, 1)
            compare(spy.signalArguments[0][0], "a")
            compare(panel.stored, "a")
            panel.destroy()
            spy.destroy()
        }

        function test_R11_aTextFieldThatOnlySetsTextKeepsWhatIsTyped() {
            const field = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nTextField { objectName: "field"; text: "start" }', root)
            compare(field.text, "start")
            field.forceActiveFocus(Qt.TabFocusReason)
            field.selectAll()
            keyClick("q")
            keyClick(Qt.Key_Return)
            compare(field.text, "q")
            root.forceActiveFocus()
            compare(field.text, "q")
            field.destroy()
        }

        function test_R10_aSettingsRowSwitchFollowsTheStoredValue() {
            const row = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\n'
                + 'SettingsRow { id: setting; width: 480; title: "A"; property bool stored: true\n'
                + '  Switch { objectName: "rowToggle"; checked: setting.stored; onToggled: value => setting.stored = value } }', root)
            const box = findChild(row, "rowToggle")
            verify(box.checked)
            mouseClick(box, box.width / 2, box.height / 2)
            verify(!row.stored)
            verify(!box.checked)
            row.stored = true
            verify(box.checked)
            row.destroy()
        }

        function test_R10_pageHostResizesItsPagesWithTheHost() {
            compare(pageOne.width, pages.width)
            compare(pageOne.height, pages.height)
            pages.width = 320
            pages.height = 140
            compare(pageOne.width, 320)
            compare(pageOne.height, 140)
            compare(pageTwo.width, 320)
            pages.width = 200
            pages.height = 100
            compare(pageThree.width, 200)
        }

        function test_R10_aPanelShowsTheTaskItWasGiven() {
            const panel = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\n'
                + 'Item { id: panel; width: 400; height: 200\n'
                + '  property var task: ({ id: "a", name: "Morning", time: "09:00", wake: false })\n'
                + '  TextField { objectName: "panelName"; x: 0; y: 0; width: 200; value: panel.task.name }\n'
                + '  TextField { objectName: "panelTime"; x: 0; y: 40; width: 100; value: panel.task.time }\n'
                + '  Switch { objectName: "panelWake"; x: 0; y: 80; checked: panel.task.wake } }', root)
            const nameBox = findChild(panel, "panelName")
            const timeBox = findChild(panel, "panelTime")
            const wakeBox = findChild(panel, "panelWake")
            nameBox.forceActiveFocus(Qt.TabFocusReason)
            nameBox.selectAll()
            keyClick("x")
            compare(nameBox.text, "x")
            root.forceActiveFocus()
            panel.task = ({ id: "b", name: "Evening", time: "18:00", wake: true })
            compare(nameBox.text, "Evening")
            compare(timeBox.text, "18:00")
            verify(wakeBox.checked)
            panel.destroy()
        }

        function test_r10DialogCanRefuseItsAcceptButton() {
            const dialog = createTemporaryQmlObject('import QtQuick\nimport GameScrcpy.Controls\nDialog { acceptText: "Start" }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "accepted" }', root)
            spy.target = dialog
            dialog.open()
            tryVerify(() => dialog.opened)
            const accept = findChild(dialog, "accept")
            dialog.acceptEnabled = false
            verify(!accept.enabled)
            dialog.activateFocused()
            compare(spy.count, 0)
            dialog.acceptEnabled = true
            verify(accept.enabled)
            dialog.activateFocused()
            compare(spy.count, 1)
        }

        function test_settingsRowStacksWhatGoesBelow() {
            const stacked = createTemporaryQmlObject('import QtQuick\nimport GameScrcpy.Controls\nSettingsRow {\nwidth: 480\ntitle: "Bit rate"\nNumberField { objectName: "field"; value: 8 }\nbelow: [Rectangle { objectName: "wide"; width: parent ? parent.width : 0; height: 40 }]\n}', root)
            verify(stacked.stacked)
            verify(!settingsRow.stacked)
            const field = findChild(stacked, "field")
            const wide = findChild(stacked, "wide")
            compare(wide.width, 480 - 2 * stacked.inset)
            verify(wide.mapToItem(stacked, 0, 0).y >= field.mapToItem(stacked, 0, field.height).y)
            compare(stacked.implicitHeight, stacked.headHeight + 2 * Theme.size.settingRowPaddingV + Theme.space.md
                                            - Theme.space.xxs + 40)
        }

        function test_filterChipShowsItsCountAndSelection() {
            const chip = createTemporaryQmlObject('import GameScrcpy.Controls\nFilterChip { x: 40; y: 320; text: "All"; count: 12 }', root)
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "clicked" }', root)
            spy.target = chip
            const count = findChild(chip, "count")
            compare(count.text, "12")
            verify(count.visible)
            compare(chip.Accessible.name, "All 12")
            verify(!chip.Accessible.selected)
            mouseClick(chip)
            compare(spy.count, 1)
            compare(findChild(chip.background, "face").color, Qt.rgba(0, 0, 0, 0))
            chip.selected = true
            verify(chip.Accessible.selected)
            compare(findChild(chip.background, "face").color, Theme.glass.thumb)
            chip.count = -1
            verify(!count.visible)
            compare(chip.Accessible.name, "All")
        }

        function test_tileTakesItsToneFromTheHueTable() {
            const tile = createTemporaryQmlObject('import GameScrcpy.Controls\nTile { iconName: "monitor"; tone: "teal" }', root)
            verify(Qt.colorEqual(tile.color, "#262DD4BF"))
            compare(Theme.toneInk("teal"), Qt.color("#4FD8C4"))
            Theme.dark = false
            compare(Theme.toneInk("teal"), Qt.color("#0F8A7A"))
            Theme.dark = true
            tile.tone = "accent"
            fuzzyCompare(tile.color.a, 0.15, 0.01)
            compare(Theme.toneInk("accent"), Theme.colors.accentText)
            tile.tone = "nothing"
            compare(tile.color, Theme.glass.chip)
            compare(Theme.toneInk("nothing"), Theme.colors.textSecondary)
        }

        function test_toastWithAnActionStaysForItsOwnLongerTime() {
            quickToast.show("Saved", "ok")
            tryVerify(() => quickToast.opened)
            tryVerify(() => !quickToast.visible)
            actionToast.open()
            tryVerify(() => actionToast.opened)
            wait(actionToast.duration * 2)
            verify(actionToast.visible)
            tryVerify(() => !actionToast.visible)
            actionToast.open()
            tryVerify(() => actionToast.opened)
            mouseClick(findChild(actionToast.contentItem, "action"))
            compare(toastActions.count, 1)
            tryVerify(() => !actionToast.visible)
        }

        function test_toastsWithAnActionStayAsLongAsAnUndo() {
            const made = createTemporaryQmlObject('import GameScrcpy.Controls\nToast { actionText: "Undo" }', root)
            compare(made.actionDuration, Theme.motion.undoStay)
        }

        function test_R11_aDialogRegistersItselfWhileItIsOpen() {
            compare(ModalStack.openCount, 0)
            const first = createTemporaryQmlObject('import GameScrcpy.Controls\nDialog { title: "One" }', root)
            const second = createTemporaryQmlObject('import GameScrcpy.Controls\nDialog { title: "Two" }', root)
            first.open()
            tryVerify(() => first.opened)
            compare(ModalStack.openCount, 1)
            verify(ModalStack.anyOpen)
            second.open()
            tryVerify(() => second.opened)
            compare(ModalStack.openCount, 2)
            first.close()
            tryVerify(() => !first.visible)
            compare(ModalStack.openCount, 1)
            second.close()
            tryVerify(() => !second.visible)
            compare(ModalStack.openCount, 0)
            verify(!ModalStack.anyOpen)
            first.destroy()
            second.destroy()
        }

        function test_R11_theRegistryTellsWhichWindowHasALayer() {
            const dialog = createTemporaryQmlObject('import GameScrcpy.Controls\nDialog { title: "Mine" }', root)
            dialog.open()
            tryVerify(() => dialog.opened)
            verify(ModalStack.anyOpenIn(root.Window.window))
            verify(!ModalStack.anyOpenIn(null))
            compare(ModalStack.openCountIn(root.Window.window), 1)
            dialog.close()
            tryVerify(() => !dialog.visible)
            verify(!ModalStack.anyOpenIn(root.Window.window))
            dialog.destroy()
        }

        function test_R11_theRegistryAnnouncesEveryChange() {
            const spy = createTemporaryQmlObject('import QtTest\nSignalSpy { signalName: "layersChanged" }', root)
            spy.target = ModalStack
            const only = createTemporaryQmlObject('import GameScrcpy.Controls\nDialog { title: "Only" }', root)
            only.open()
            tryVerify(() => only.opened)
            compare(spy.count, 1)
            only.close()
            tryVerify(() => !only.visible)
            compare(spy.count, 2)
            only.destroy()
            spy.destroy()
        }

        function test_R11_theRegistryCountsEachLayerOnce() {
            const dialog = createTemporaryQmlObject('import GameScrcpy.Controls\nDialog { title: "Twice" }', root)
            dialog.open()
            tryVerify(() => dialog.opened)
            compare(ModalStack.openCount, 1)
            dialog.close()
            tryVerify(() => !dialog.visible)
            compare(ModalStack.openCount, 0)
            verify(!ModalStack.anyOpen)
            dialog.destroy()
        }

        function test_dialogRejectsOnEscapeAndAcceptsOnItsButton() {
            dialog.open()
            tryVerify(() => dialog.opened)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !dialog.visible)
            compare(rejects.count, 1)
            dialog.open()
            tryVerify(() => dialog.opened)
            mouseClick(findChild(dialog.footer, "accept"))
            compare(accepts.count, 1)
            tryVerify(() => !dialog.visible)
        }

        function test_dialogOffersAThirdChoiceOnlyWhenNamed() {
            verify(!findChild(dialog.footer, "alternative").visible)
            dialog.alternativeText = "Don't save"
            dialog.open()
            tryVerify(() => dialog.opened)
            const alternative = findChild(dialog.footer, "alternative")
            verify(alternative.visible)
            mouseClick(alternative)
            compare(alternatives.count, 1)
            tryVerify(() => !dialog.visible)
            dialog.alternativeText = ""
        }

        function test_pageHostShowsOnePageAtATime() {
            verify(pageOne.visible)
            verify(!pageTwo.visible && !pageThree.visible)
            compare(pageTwo.width, pages.width)
            compare(pageTwo.height, pages.height)
            pages.currentIndex = 1
            tryVerify(() => pageTwo.visible && pageTwo.opacity === 1 && pageTwo.y === 0)
            verify(!pageOne.visible)
            pages.currentIndex = 2
            pages.currentIndex = 0
            tryVerify(() => pageOne.visible && pageOne.opacity === 1 && pageOne.y === 0)
            verify(!pageTwo.visible && !pageThree.visible)
        }

        function test_contentPanelBuildsInEitherTheme() {
            const panel = createTemporaryQmlObject(
                "import QtQuick\nimport GameScrcpy.Controls\nContentPanel { width: 300; height: 200; Item {} }", root)
            verify(panel.radius > 0)
            Theme.dark = false
            Theme.dark = true
        }

        function test_inlineAlertActsOnlyWhenEnabled() {
            const action = findChild(alert, "action")
            verify(action.visible)
            mouseClick(action)
            compare(alertActions.count, 1)
            alert.actionEnabled = false
            mouseClick(action)
            compare(alertActions.count, 1)
        }

        function test_inlineAlertShowsAndCopiesTheTechnicalDetail() {
            const made = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nInlineAlert { width: 480; tone: "bad"; title: "The folder could not be read"; technicalDetail: "adb: device offline" }',
                root)
            verify(findChild(made, "details").visible)
            verify(!made.detailsShown)
            mouseClick(findChild(made, "details"))
            verify(made.detailsShown)
            mouseClick(findChild(made, "copyDetails"))
            verify(made.copiedDetails)
        }

        function test_aListRowOverlayCoversTheWholeRowAndTrailingItemsSitAtTheEnd() {
            const row = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nListRow { width: 300; text: "logic.ts"; property int taps: 0\n'
                + 'overlay: TapHandler { acceptedButtons: Qt.RightButton; onTapped: parent.parent.taps += 1 }\n'
                + 'Text { objectName: "tail"; textFormat: Text.PlainText; text: "end" } }',
                root)
            waitForItemPolished(row)
            mouseClick(row, 10, row.height / 2, Qt.RightButton)
            compare(row.taps, 1)
            const tail = findChild(row, "tail")
            verify(tail.mapToItem(row, 0, 0).x > row.width / 2)
        }

        function test_menuItemOfAChoiceMarksTheChosenOne() {
            const menu = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nMenu { MenuItem { choice: true; chosen: true; text: "Portrait" } MenuItem { choice: true; text: "Landscape" } }',
                root)
            verify(menu.itemAt(0).marked)
            verify(!menu.itemAt(1).marked)
            menu.open()
            tryVerify(() => menu.opened)
            verify(findChild(menu.itemAt(1), "checkMark").visible)
            menu.itemAt(1).chosen = true
            verify(menu.itemAt(1).marked)
            menu.close()
        }

        function test_R12_aChosenMarkIsDrawnInTheSecondaryInk() {
            const menu = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nMenu { MenuItem { choice: true; chosen: true; text: "Portrait" } }', root)
            menu.open()
            tryVerify(() => menu.opened)
            const mark = findChild(menu.itemAt(0), "checkMark").children[0]
            verify(mark.visible)
            compare(mark.color, Theme.colors.textSecondary)
            menu.close()
        }

        function test_R12_aSideNavRowDrawsItsCurrentTileInTheAccentInk() {
            const row = createTemporaryQmlObject('import GameScrcpy.Controls\nListRow { width: 240; text: "Guides"; '
                                                 + 'iconName: "doc"; tileTone: "teal"; sideNav: true }', root)
            const tile = findChild(row, "rowTile")
            compare(tile.ink, Theme.toneInk("teal"))
            compare(tile.children[0].color, Theme.toneInk("teal"))
            row.current = true
            compare(tile.ink, Theme.colors.accentText)
            compare(tile.children[0].color, Theme.colors.accentText)
            row.sideNav = false
            compare(tile.ink, Theme.toneInk("teal"))
        }

        function test_R12_aSelectedCardKeepsItsRestingGlass() {
            const panel = createTemporaryQmlObject('import GameScrcpy.Controls\nGlassPanel { level: GlassPanel.Card; '
                                                   + 'solid: false; width: 120; height: 80 }', root)
            verify(Qt.colorEqual(panel.tint, Theme.glass.cardClear))
            panel.selected = true
            verify(Qt.colorEqual(panel.tint, Theme.glass.cardClear))
            panel.hovered = true
            verify(Qt.colorEqual(panel.tint, Theme.glass.cardHoverClear))
        }
        function test_R12_aCardDrawsItsFocusRingWithoutTakingAContentSlot() {
            const card = createTemporaryQmlObject('import QtQuick\nimport GameScrcpy.Controls\n'
                                                  + 'Card { width: 200; activeFocusOnTab: true; '
                                                  + 'Item { implicitWidth: 100; implicitHeight: 40 } }', root)
            waitForItemPolished(card)
            compare(card.contentChildren.length, 1)
            compare(card.contentHeight, 40)
            verify(card.implicitHeight >= 40 + card.topPadding + card.bottomPadding)
            const ring = findChild(card, "cardFocusRing")
            verify(ring !== null, "Card has no cardFocusRing")
            verify(!ring.visible)
            card.forceActiveFocus(Qt.TabFocusReason)
            tryVerify(() => card.visualFocus)
            verify(ring.visible)
            root.forceActiveFocus()
            tryVerify(() => !card.visualFocus)
            verify(!ring.visible)
        }

        function test_connectionStepperPhases() {
            const stepper = createTemporaryQmlObject("import GameScrcpy.Controls\nConnectionStepper { current: 2 }", root)
            compare([0, 1, 2, 3, 4].map(i => stepper.phaseOf(i)), ["done", "done", "current", "pending", "pending"])
            stepper.failed = true
            compare(stepper.phaseOf(2), "failed")
            stepper.failed = false
            stepper.current = stepper.steps.length
            verify([0, 1, 2, 3, 4].every(i => stepper.phaseOf(i) === "done"))
        }

        function stepperParts(stepper: var): var {
            const segments = []
            const track = findChild(stepper, "stepTrack")
            for (let i = 0; i < track.children.length; ++i) {
                if (track.children[i].objectName === "stepSegment")
                    segments.push(track.children[i])
            }
            return { name: findChild(stepper, "stepName"), icon: findChild(stepper, "stepIcon"), track: track,
                     segments: segments }
        }

        function test_R12_aLongSettingTitleElidesBeforeItsControl() {
            const setting = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nSettingsRow {\nwidth: 480\n'
                + 'title: "Show the floating toolbar whenever the mouse comes near the top edge"\n'
                + 'description: "Why"\nSwitch { objectName: "toggle" }\n}', root)
            waitForItemPolished(setting)
            const title = findChild(setting, "title")
            verify(title.width > 0)
            verify(title.truncated)
            const toggle = findChild(setting, "toggle")
            const info = findChild(setting, "info")
            const infoAt = info.mapToItem(setting, 0, 0)
            verify(infoAt.x + info.width <= toggle.mapToItem(setting, 0, 0).x)
            compare(TextFit.overflows(setting), [])
        }

        function test_R12_theStepperDefaultsToTheConnectionStageNames() {
            const stepper = createTemporaryQmlObject("import GameScrcpy.Controls\nConnectionStepper {}", root)
            compare(Array.from(stepper.steps), ["Connect", "Start the service", "Handshake", "Picture"])
        }

        function test_R12_theStepperNamesOnlyTheCurrentStep() {
            const stepper = createTemporaryQmlObject("import GameScrcpy.Controls\nConnectionStepper { current: 1 }", root)
            const parts = stepperParts(stepper)
            compare(parts.name.text, stepper.steps[1])
            compare(parts.segments.length, stepper.steps.length)
            compare(parts.segments.map(segment => segment.color.toString()),
                    [Theme.colors.success, Theme.colors.accent, Theme.colors.textDisabled, Theme.colors.textDisabled]
                    .map(color => color.toString()))
            verify(!parts.icon.visible)
            compare(stepper.Accessible.name, stepper.steps[1] + ", step 2 of 4")
        }

        function test_R12_aFailedStepTurnsItsSegmentRed() {
            const stepper = createTemporaryQmlObject(
                "import GameScrcpy.Controls\nConnectionStepper { current: 2; failed: true }", root)
            const parts = stepperParts(stepper)
            compare(parts.name.text, stepper.steps[2])
            compare(parts.segments[2].color, Theme.colors.danger)
            compare(parts.segments[1].color, Theme.colors.success)
            compare(parts.segments[3].color, Theme.colors.textDisabled)
            verify(parts.icon.visible)
            compare(parts.icon.name, "xc")
            compare(parts.name.color, Theme.colors.dangerText)
        }

        function test_R12_aFinishedStepperFillsEverySegment() {
            const stepper = createTemporaryQmlObject("import GameScrcpy.Controls\nConnectionStepper { current: 4 }", root)
            const parts = stepperParts(stepper)
            compare(parts.name.text, stepper.steps[3])
            verify(parts.segments.every(segment => Qt.colorEqual(segment.color, Theme.colors.success)))
            verify(parts.icon.visible)
            compare(parts.icon.name, "okc")
            compare(stepper.Accessible.name, stepper.steps[3] + ", step 4 of 4")
        }

        function test_R12_aNarrowStepperElidesTheNameInsteadOfSpilling() {
            const stepper = createTemporaryQmlObject(
                "import GameScrcpy.Controls\nConnectionStepper { width: 120; current: 3; steps: [\"One\", \"Two\", "
                + "\"Three\", \"A very long final step name that cannot fit\"] }", root)
            const parts = stepperParts(stepper)
            verify(parts.name.truncated)
            verify(parts.track.x + parts.track.width <= stepper.width)
            compare(TextFit.overflows(stepper), [])
        }

        function test_workbenchLeavesTheCanvasBetweenItsBars() {
            const bench = createTemporaryQmlObject(
                "import QtQuick\nimport GameScrcpy.Controls\nWorkbench { width: 1000; height: 700 }", root)
            const gap = Theme.size.workbenchGap
            compare(bench.canvasRect.x, gap)
            compare(bench.canvasRect.y, Theme.size.workbenchBar)
            compare(bench.canvasRect.width, 1000 - 3 * gap - Theme.size.workbenchRight)
            compare(bench.canvasRect.height, 700 - Theme.size.workbenchBar - gap)
            verify(!findChild(bench, "workbenchBottom").visible)
            bench.bottomOpen = true
            compare(bench.canvasRect.height,
                    700 - Theme.size.workbenchBar - gap - Theme.size.workbenchBottom - Theme.size.stroke)
            verify(findChild(bench, "workbenchBottom").visible)
            compare(findChild(bench, "workbenchSidebar").width, Theme.size.workbenchRight)
            compare(findChild(bench, "workbenchSidebar").x, 1000 - gap - Theme.size.workbenchRight)
        }

        function test_workbenchToolsStepAsideOnRequest() {
            const bench = createTemporaryQmlObject(
                "import QtQuick\nimport GameScrcpy.Controls\nWorkbench { width: 1000; height: 700; "
                + "toolsContent: [ToolbarButton { iconName: \"plus\"; text: \"Zoom in\" }] }", root)
            const tools = findChild(bench, "workbenchTools")
            tryVerify(() => tools.visible)
            bench.toolsShown = false
            verify(!tools.visible)
            bench.toolsShown = true
            verify(tools.visible)
        }

        function test_workbenchLeftPanelShiftsTheCanvasOnlyWhenOpen() {
            const bench = createTemporaryQmlObject(
                "import QtQuick\nimport GameScrcpy.Controls\nWorkbench {\n    width: 1000; height: 700; bottomOpen: true\n"
                + "    toolsContent: [ToolbarButton { iconName: \"plus\"; text: \"Zoom in\" }]\n"
                + "    leftContent: [Item { objectName: \"files\"; anchors.fill: parent }]\n}", root)
            const gap = Theme.size.workbenchGap
            const left = findChild(bench, "workbenchLeft")
            const bottom = findChild(bench, "workbenchBottom")
            const tools = findChild(bench, "workbenchTools")
            tryVerify(() => tools.visible)
            verify(!left.visible)
            compare(bench.canvasRect.x, gap)
            compare(bench.canvasRect.width, 1000 - 3 * gap - Theme.size.workbenchRight)
            compare(bottom.mapToItem(bench, 0, 0).x, gap)
            compare(bottom.width, bench.canvasRect.width)
            compare(tools.x, gap + (bench.canvasRect.width - tools.width) / 2)

            bench.leftOpen = true
            verify(left.visible)
            compare(left.x, gap)
            compare(left.width, Theme.size.workbenchLeft)
            compare(left.y, Theme.size.workbenchBar)
            compare(left.height, 700 - Theme.size.workbenchBar - gap)
            compare(findChild(bench, "files").width, Theme.size.workbenchLeft)
            compare(bench.canvasRect.x, 2 * gap + Theme.size.workbenchLeft)
            compare(bench.canvasRect.y, Theme.size.workbenchBar)
            compare(bench.canvasRect.width, 1000 - 4 * gap - Theme.size.workbenchRight - Theme.size.workbenchLeft)
            compare(bench.canvasRect.height,
                    700 - Theme.size.workbenchBar - gap - Theme.size.workbenchBottom - Theme.size.stroke)
            compare(bottom.mapToItem(bench, 0, 0).x, bench.canvasRect.x)
            compare(bottom.width, bench.canvasRect.width)
            compare(tools.x, bench.canvasRect.x + (bench.canvasRect.width - tools.width) / 2)
            compare(findChild(bench, "workbenchSidebar").width, Theme.size.workbenchRight)

            bench.leftOpen = false
            verify(!left.visible)
            compare(bench.canvasRect.x, gap)
            compare(bottom.mapToItem(bench, 0, 0).x, gap)
        }

        function test_R10_settingsRowReadsItsTitleAndExplanation() {
            compare(settingsRow.Accessible.role, Accessible.Grouping)
            compare(settingsRow.Accessible.name, "Setting")
            verify(findChild(settingsRow, "title").Accessible.ignored)
            settingsRow.description = "How many frames per second"
            settingsRow.note = "Global default: 60"
            compare(settingsRow.Accessible.description, "How many frames per second")
            compare(findChild(settingsRow, "note").Accessible.name, "Global default: 60")
            settingsRow.description = ""
            settingsRow.note = ""
        }

        function test_R10_switchAndCheckboxReadTheirState() {
            compare(toggle.Accessible.role, Accessible.CheckBox)
            compare(toggle.Accessible.checked, false)
            toggle.checked = true
            compare(toggle.Accessible.checked, true)
            check.checkState = Qt.PartiallyChecked
            compare(check.Accessible.role, Accessible.CheckBox)
            compare(check.Accessible.checked, false)
            compare(check.Accessible.checkStateMixed, true)
            check.checkState = Qt.Checked
            compare(check.Accessible.checked, true)
            compare(check.Accessible.checkStateMixed, false)
            check.checkState = Qt.Unchecked
        }

        function test_R10_tabsAndSegmentsReadWhichOneIsChosen() {
            const tabRow = findChild(tabs, "tabsRow")
            tabs.currentIndex = 1
            compare(tabRow.children[0].Accessible.role, Accessible.PageTab)
            compare(tabRow.children[0].Accessible.selected, false)
            compare(tabRow.children[1].Accessible.selected, true)
            verify(tabRow.children[1].Accessible.selectable)
            compare(tabRow.children[0].Accessible.checked, false)
            compare(tabRow.children[1].Accessible.checked, true)

            const segmentRow = segmented.contentItem.children[1]
            segmented.currentIndex = 2
            compare(segmentRow.children[0].Accessible.selected, false)
            compare(segmentRow.children[2].Accessible.selected, true)
            verify(segmentRow.children[2].Accessible.selectable)
            compare(segmentRow.children[2].Accessible.role, Accessible.RadioButton)
            compare(segmentRow.children[0].Accessible.checked, false)
            compare(segmentRow.children[2].Accessible.checked, true)
            segmented.currentIndex = 0
            tabs.currentIndex = 0
        }

        function test_R10_filterChipIsCheckedWhileChosen() {
            const chip = createTemporaryQmlObject('import GameScrcpy.Controls\nFilterChip { text: "All"; count: 3; selected: true }', root)
            compare(chip.Accessible.role, Accessible.RadioButton)
            verify(chip.checked)
            chip.selected = false
            verify(!chip.checked)
        }

        function test_R10_scrollBarSaysItScrolls() {
            const bar = createTemporaryQmlObject('import QtQuick\nimport GameScrcpy.Controls\nScrollBar { }', root)
            compare(bar.Accessible.role, Accessible.ScrollBar)
        }

        function test_R10_infoBubbleTextIsReadable() {
            const info = createTemporaryQmlObject('import GameScrcpy.Controls\nInfoButton { x: 40; y: 40; title: "Frame rate"; info: "How many frames"; delay: 50 }', root)
            mouseClick(info)
            verify(info.shown)
            compare(findChild(info, "bubbleTitle").Accessible.role, Accessible.StaticText)
            compare(findChild(info, "bubbleTitle").Accessible.name, "Frame rate")
            compare(findChild(info, "bubbleText").Accessible.name, "How many frames")
        }

        function test_R10_dialogHeaderIsAHeading() {
            compare(dialog.header.Accessible.role, Accessible.Heading)
            compare(dialog.header.Accessible.name, "Confirm")
        }

        function helpText(html) {
            const component = Qt.createComponent(Qt.resolvedUrl("../../../src/app/qml/HelpText.qml"))
            compare(component.status, Component.Ready, component.errorString())
            const text = component.createObject(root, { html: html, width: 400 })
            verify(text !== null)
            return text
        }

        function test_R10_helpTextSplitsItsLinksIntoReadableItems() {
            const markup = helpText('<a href="help:x"> <span style="color:#fff">X</span> </a>')
            compare(markup.links.length, 1)
            compare(markup.links[0].label, "X")
            const empty = helpText("no links")
            compare(empty.links.length, 0)

            const text = helpText('See <a href="help:connect">连接手机</a> and <a href="help:guide">Guide</a>.')
            compare(text.Accessible.role, Accessible.StaticText)
            compare(text.Accessible.name, "See 连接手机 and Guide.")
            const links = []
            for (let index = 0; index < text.children.length; ++index) {
                const child = text.children[index]
                if (child.Accessible !== undefined && child.Accessible.role === Accessible.Link)
                    links.push(child)
            }
            compare(links.length, 2)
            compare(links[0].Accessible.name, "连接手机")
            compare(links[1].Accessible.name, "Guide")
            const followed = []
            text.linkActivated.connect(link => followed.push(link))
            links[0].Accessible.pressAction()
            links[1].Accessible.pressAction()
            compare(followed.length, 2)
            compare(followed[0], "help:connect")
            compare(followed[1], "help:guide")
            text.destroy()
            empty.destroy()
            markup.destroy()
        }

        function test_R10_settingsGroupNamesItsHeading() {
            const group = createTemporaryQmlObject('import QtQuick\nimport QtQuick.Layouts\nimport GameScrcpy.Controls\nColumnLayout { SettingsGroup { title: "Parameters"; Item { implicitHeight: 10 } } }', root)
            const title = findChild(group, "groupTitle")
            compare(title.Accessible.role, Accessible.Heading)
            compare(title.Accessible.name, "Parameters")
        }

        function test_everyControlBuildsInEitherTheme_data() {
            return [
                { tag: "Button", qml: 'Button { tone: "primary"; iconName: "plus"; text: "Add" }' },
                { tag: "joined Buttons", qml: 'Row { Button { tone: "primary"; joined: "start"; text: "Launch" } Button { tone: "primary"; joined: "end"; iconName: "chevron-down" } }' },
                { tag: "icon Button", qml: 'Button { tone: "ghost"; iconName: "x"; description: "Close" }' },
                { tag: "Switch", qml: 'Switch { text: "On"; checked: true }' },
                { tag: "Checkbox", qml: 'Checkbox { text: "Some"; tristate: true; checkState: Qt.PartiallyChecked }' },
                { tag: "SegmentedControl", qml: 'SegmentedControl { model: [{ text: "A", icon: "monitor" }, { icon: "x", description: "Close" }] }' },
                { tag: "Tabs", qml: 'Tabs { model: ["A", { text: "B", count: 3 }] }' },
                { tag: "StatusPill", qml: 'StatusPill { tone: "live"; text: "Live" }' },
                { tag: "Keycap", qml: 'Keycap { text: "Space" }' },
                { tag: "large Keycap", qml: 'Keycap { large: true; text: "Right button"; iconName: "mouse" }' },
                { tag: "KeyCaptureField", qml: 'KeyCaptureField { keys: [{ text: "Ctrl" }, { text: "F" }]; conflictText: "Also bound" }' },
                { tag: "empty KeyCaptureField", qml: 'KeyCaptureField { clearable: false }' },
                { tag: "TextField", qml: 'TextField { text: "8"; suffix: "Mbps"; errorText: "Too high"; mono: true }' },
                { tag: "CodeField", qml: 'CodeField { text: "482"; description: "Pairing code" }' },
                { tag: "SearchField", qml: 'SearchField { placeholderText: "Search"; shortcut: "Ctrl K" }' },
                { tag: "Select", qml: 'Select { model: [{ name: "A" }, { name: "B" }]; textRole: "name" }' },
                { tag: "Slider", qml: 'Slider { value: 0.5; valueText: "50%" }' },
                { tag: "ticked Slider", qml: 'Slider { automatic: true; showValue: false; ticks: [{ position: 0, text: "1", current: true }] }' },
                { tag: "NumberField", qml: 'NumberField { value: 8; unit: "Mb/s"; numbers: NumberScale { decimals: 1 } }' },
                { tag: "prefixed NumberField", qml: 'NumberField { value: 76; prefix: "X"; unit: "%"; numbers: NumberScale { decimals: 1 } }' },
                { tag: "Menu", qml: 'Menu { MenuItem { text: "A"; iconName: "camera"; shortcut: "Ctrl S" } MenuSeparator {} MenuItem { text: "B"; checkable: true; danger: true } }' },
                { tag: "MenuItem with description", qml: 'Menu { MenuItem { iconName: "play"; text: "Launch"; description: "On the phone screen" } }' },
                { tag: "Tooltip", qml: 'Tooltip { text: "Settings"; shortcut: "Ctrl ," }' },
                { tag: "Card", qml: 'Card { active: true; Item { implicitWidth: 100; implicitHeight: 40 } }' },
                { tag: "SettingsRow", qml: 'SettingsRow { title: "A"; description: "B"; note: "C"; overridden: true; Switch {} }' },
                { tag: "InfoButton", qml: 'InfoButton { title: "A"; info: "B" }' },
                { tag: "Tile", qml: 'Tile { iconName: "monitor"; tone: "orange" }' },
                { tag: "large Tile", qml: 'Tile { iconName: "crosshair"; large: true }' },
                { tag: "bare TextField", qml: 'TextField { text: "Fire"; bare: true; dense: true }' },
                { tag: "FilterChip", qml: 'FilterChip { text: "All"; count: 3; iconName: "gamepad-2"; selected: true }' },
                { tag: "NavRail", qml: 'NavRail { model: [{ text: "A", icon: "house" }]; NavItem { text: "Help"; iconName: "circle-help" } }' },
                { tag: "Toast", qml: 'Toast { text: "Saved"; tone: "ok"; actionText: "Undo" }' },
                { tag: "ConnectionStepper", qml: 'ConnectionStepper { current: 1; failed: true }' },
                { tag: "Dialog", qml: 'Dialog { title: "Forget?"; danger: true }' },
                { tag: "InlineAlert", qml: 'InlineAlert { tone: "bad"; title: "Failed"; detail: "Why"; actionText: "Retry" }' }
            ]
        }

        function test_everyControlBuildsInEitherTheme(data) {
            const control = createTemporaryQmlObject("import QtQuick\nimport GameScrcpy.Controls\n" + data.qml, root)
            verify(control.implicitWidth > 0)
            verify(control.implicitHeight > 0)
            Theme.dark = false
            Theme.accentName = "lime"
            Theme.dark = true
            Theme.accentName = "ember"
        }
    }

    TestCase {
        name: "LazyButtonParts"
        when: windowShown

        function test_R12_aButtonBuildsItsSpinnerOnlyWhenItIsBusy() {
            const button = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nButton { x: 10; y: 10; text: "Run" }', root)
            compare(findChild(button, "spinner"), null)
            button.busy = true
            tryVerify(() => findChild(button, "spinner") !== null, 5000)
            const spinner = findChild(button, "spinner")
            verify(spinner.visible)
            button.busy = false
            verify(!spinner.visible)
            compare(findChild(button, "spinner"), spinner)
            button.destroy()
        }

        function test_R12_aButtonBuildsItsToolTipOnlyWhenItIsWanted() {
            const plain = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nButton { x: 10; y: 10; text: "Plain" }', root)
            compare(findChild(plain, "toolTip"), null)
            plain.destroy()
            const button = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nButton { x: 10; y: 120; text: "Tip"; toolTip: "Hint"; shortcut: "Ctrl+K" }',
                root)
            compare(findChild(button, "toolTip"), null)
            mouseMove(button, button.width / 2, button.height / 2)
            tryVerify(() => findChild(button, "toolTip") !== null, 5000)
            const tip = findChild(button, "toolTip")
            tryVerify(() => tip.shown, 5000)
            compare(tip.text, "Hint")
            compare(tip.shortcut, "Ctrl+K")
            mouseMove(root, root.width - 1, root.height - 1)
            tryVerify(() => !tip.shown, 5000)
            compare(findChild(button, "toolTip"), tip)
            button.destroy()
        }

        function test_R12_aButtonBuildsItsFocusRingOnlyWhenItHasFocus() {
            const button = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nButton { x: 10; y: 240; text: "Focus" }', root)
            compare(findChild(button, "focusRing"), null)
            button.forceActiveFocus(Qt.TabFocusReason)
            tryVerify(() => findChild(button, "focusRing") !== null, 5000)
            verify(findChild(button, "focusRing").visible)
            button.destroy()
        }

        function test_R12_aButtonBuildsItsKeycapsOnlyWhenItHasKeys() {
            const button = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nButton { x: 10; y: 300; text: "Keys" }', root)
            compare(findChild(button, "keycapRow"), null)
            button.keys = ["Ctrl", "K"]
            tryVerify(() => findChild(button, "keycapRow") !== null, 5000)
            const row = findChild(button, "keycapRow")
            verify(row.visible)
            button.keys = []
            verify(!row.visible)
            button.destroy()
        }

        function test_R12_aButtonBuildsItsChevronOnlyWhenItHasOne() {
            const button = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nButton { x: 10; y: 360; text: "Chevron" }', root)
            compare(findChild(button, "chevron"), null)
            button.chevron = true
            tryVerify(() => findChild(button, "chevron") !== null, 5000)
            verify(findChild(button, "chevron").visible)
            button.chevron = false
            verify(!findChild(button, "chevron").visible)
            button.destroy()
        }

        function test_R12_aHiddenTextButtonBuildsItsBackgroundOnlyWhenShown() {
            const holder = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\n'
                + 'Item { objectName: "hiddenHolder"; visible: false; width: 200; height: 80\n'
                + '  Button { objectName: "hiddenButton"; x: 10; y: 10; text: "Apply" } }', root)
            const button = findChild(holder, "hiddenButton")
            const reference = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nButton { x: 10; y: 500; text: "Apply" }', root)
            verify(button !== null)
            compare(button.implicitWidth, reference.implicitWidth)
            compare(button.implicitHeight, reference.implicitHeight)
            const width = button.implicitWidth
            const height = button.implicitHeight
            compare(findChild(button, "face"), null)
            compare(findChild(button, "edgeShadow"), null)
            holder.visible = true
            tryVerify(() => findChild(button, "face") !== null, 5000)
            tryVerify(() => findChild(button, "edgeShadow") !== null, 5000)
            const face = findChild(button, "face")
            verify(face.visible)
            compare(face.color, button.fill)
            compare(button.implicitWidth, width)
            compare(button.implicitHeight, height)
            compare(button.implicitWidth, reference.implicitWidth)
            compare(button.implicitHeight, reference.implicitHeight)
            holder.destroy()
            reference.destroy()
        }

        function test_R12_aHiddenIconButtonBuildsItsBackgroundOnlyWhenShown() {
            const holder = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\n'
                + 'Item { objectName: "hiddenHolder"; visible: false; width: 240; height: 80\n'
                + '  Button { objectName: "hiddenButton"; x: 10; y: 10; text: "Open"; iconName: "folder" } }', root)
            const button = findChild(holder, "hiddenButton")
            const reference = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nButton { x: 10; y: 560; text: "Open"; iconName: "folder" }', root)
            verify(button !== null)
            compare(button.implicitWidth, reference.implicitWidth)
            compare(button.implicitHeight, reference.implicitHeight)
            const width = button.implicitWidth
            const height = button.implicitHeight
            compare(findChild(button, "face"), null)
            compare(findChild(button, "edgeShadow"), null)
            holder.visible = true
            tryVerify(() => findChild(button, "face") !== null, 5000)
            tryVerify(() => findChild(button, "edgeShadow") !== null, 5000)
            const face = findChild(button, "face")
            verify(face.visible)
            compare(face.color, button.fill)
            compare(button.implicitWidth, width)
            compare(button.implicitHeight, height)
            compare(button.implicitWidth, reference.implicitWidth)
            compare(button.implicitHeight, reference.implicitHeight)
            holder.destroy()
            reference.destroy()
        }

        function test_R12_anInfoButtonBuildsItsFocusRingOnlyWhenItHasFocus() {
            const info = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nInfoButton { x: 10; y: 420; title: "Info"; info: "More" }', root)
            compare(findChild(info, "focusRing"), null)
            info.forceActiveFocus(Qt.TabFocusReason)
            tryVerify(() => findChild(info, "focusRing") !== null, 5000)
            verify(findChild(info, "focusRing").visible)
            info.destroy()
        }
    }

    TestCase {
        name: "LazyEffects"
        when: windowShown

        function hasSoftShadow(item) {
            for (let index = 0; index < item.children.length; ++index) {
                if (item.children[index].objectName === "softShadow")
                    return true
            }
            return false
        }

        function test_R12_shadowsWaitUntilTheyAreVisible() {
            const holder = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nItem { width: 80; height: 80\n'
                + '  Shadows { objectName: "lazyShadows"; visible: false; anchors.fill: parent\n'
                + '    specs: [{ color: "#000000", blur: 4, spread: 0, y: 1 }] } }', root)
            const shadows = findChild(holder, "lazyShadows")
            verify(!hasSoftShadow(shadows))
            shadows.visible = true
            tryVerify(() => hasSoftShadow(shadows), 5000)
            holder.destroy()
        }

        function test_R12_theGlintBuildsItsShaderWhenItIsVisible() {
            const holder = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Controls\nItem { width: 80; height: 80\n'
                + '  Glint { objectName: "lazyGlint"; visible: false; anchors.fill: parent; color: "#40ffffff" } }',
                root)
            const glint = findChild(holder, "lazyGlint")
            compare(findChild(glint, "glintEffect"), null)
            glint.visible = true
            tryVerify(() => findChild(glint, "glintEffect") !== null, 5000)
            holder.destroy()
        }

        function test_R12_anIconBuildsItsShapeWhenItIsVisible() {
            const holder = createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Icons\nItem { width: 40; height: 40\n'
                + '  Icon { objectName: "lazyIcon"; visible: false; name: "phone"; anchors.fill: parent } }',
                root)
            const icon = findChild(holder, "lazyIcon")
            compare(findChild(icon, "iconShape"), null)
            icon.visible = true
            tryVerify(() => findChild(icon, "iconShape") !== null, 5000)
            holder.destroy()
        }
    }

    TestCase {
        name: "Icon"
        when: windowShown

        function test_unknownNameWarns() {
            ignoreWarning(/no icon named nonexistent/)
            createTemporaryQmlObject('import GameScrcpy.Icons\nIcon { name: "nonexistent" }', root)
        }
    }
}
