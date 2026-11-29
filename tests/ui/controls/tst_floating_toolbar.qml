import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: root

    width: 640
    height: 480

    FloatingToolbar {
        id: toolbar

        x: (root.width - width) / 2
        y: Theme.space.lg

        ToolbarButton {
            id: back

            iconName: "arrow-left"
            text: "Back"
            shortcut: "Esc"
        }
        ToolbarSeparator {}
        ToolbarButton {
            id: mute

            iconName: "volume-2"
            text: "Mute"
            checkable: true
        }
        ToolbarButton {
            id: unavailable

            iconName: "camera"
            text: "Screenshot"
            enabled: false
        }
        ToolbarButton {
            id: diagnostics

            iconName: "activity"
            text: "Diagnostics"
        }
    }

    StatusCapsule {
        id: capsule

        x: root.width - width - Theme.space.lg
        y: root.height - height - Theme.space.lg
    }

    SignalSpy {
        id: backClicks

        target: back
        signalName: "clicked"
    }
    SignalSpy {
        id: unavailableClicks

        target: unavailable
        signalName: "clicked"
    }
    SignalSpy {
        id: diagnosticsClicks

        target: diagnostics
        signalName: "clicked"
    }

    TestCase {
        name: "FloatingToolbar"
        when: windowShown

        function moveAway() {
            mouseMove(root, Theme.space.xs, root.height - 1)
        }

        function showToolbar() {
            toolbar.reveal()
            tryCompare(toolbar, "opacity", 1)
        }

        function init() {
            failOnWarning(/.?/)
            moveAway()
            root.forceActiveFocus()
            toolbar.pinned = false
            toolbar.hideDelay = Theme.motion.toolbarHideDelay
            toolbar.conceal()
            tryVerify(() => !toolbar.visible)
            mute.checked = false
            diagnostics.selected = false
            backClicks.clear()
            unavailableClicks.clear()
            diagnosticsClicks.clear()
            capsule.framesPerSecond = -1
            capsule.latencyMs = -1
            capsule.transport = ""
            capsule.profileName = ""
            capsule.cameraLocked = false
            capsule.problem = ""
        }

        function test_capsuleMarksTheLockedCamera() {
            const mark = findChild(capsule, "lockMark")
            verify(!capsule.visible)
            capsule.cameraLocked = true
            verify(capsule.visible)
            verify(mark.visible)
            compare(findChild(capsule, "lockText").text, "Camera locked")
            compare(capsule.Accessible.name, "Camera locked")
            verify(!findChild(capsule, "transportPill").visible)
            capsule.transport = "USB"
            verify(findChild(capsule, "transportPill").visible)
            compare(capsule.Accessible.name, "Camera locked · USB")
            capsule.cameraLocked = false
            verify(!mark.visible)
            verify(capsule.visible)
        }

        function test_capsuleLeadsWithAProblem() {
            const mark = findChild(capsule, "problemMark")
            verify(!capsule.visible)
            verify(!mark.visible)
            capsule.problem = "Delay is high"
            verify(capsule.visible)
            verify(mark.visible)
            compare(findChild(capsule, "problemText").text, "Delay is high")
            compare(capsule.Accessible.name, "Delay is high")
            capsule.latencyMs = 96
            capsule.transport = "WiFi"
            compare(capsule.Accessible.name, "Delay is high · 96 ms · WiFi")
            capsule.problem = ""
            verify(!mark.visible)
            verify(capsule.visible)
        }

        function test_capsuleNamesTheProfileFirst() {
            capsule.profileName = "Shooter"
            verify(capsule.visible)
            compare(findChild(capsule, "profileText").text, "Shooter")
            compare(capsule.summary, "Shooter")
            capsule.framesPerSecond = 60
            capsule.transport = "USB"
            compare(capsule.summary, "Shooter · 60 fps · USB")
            compare(findChild(capsule, "rateText").text, "60 fps")
            compare(findChild(capsule, "transportText").text, "USB")
            const profile = findChild(capsule, "profilePill")
            const transport = findChild(capsule, "transportPill")
            waitForItemPolished(profile.parent)
            verify(profile.mapToItem(capsule, 0, 0).x < transport.mapToItem(capsule, 0, 0).x)
        }

        function test_R12_theRecordingCapsuleShowsTheClockAndWhatItKeeps() {
            const recording = createTemporaryQmlObject(
                "import QtQuick\nimport GameScrcpy.Controls\n"
                + 'RecordingCapsule { time: "00:42"; label: "Recording 00:42"; note: "Picture · Operations" }', root)
            compare(findChild(recording, "recordingTime").text, "00:42")
            compare(findChild(recording, "recordingTime").font.family, Theme.type.capBold.figures.family)
            compare(findChild(recording, "recordingNote").text, "Picture · Operations")
            compare(findChild(recording, "recordingNote").color, Theme.colors.textTertiary)
            compare(findChild(recording, "recordingDot").color, Theme.colors.danger)
            compare(recording.Accessible.name, "Recording 00:42 · Picture · Operations")
            compare(recording.implicitHeight, capsule.implicitHeight)
        }

        function test_R12_theStatusCapsuleKeepsItsPillsWhileRecording() {
            capsule.profileName = "Shooter"
            capsule.transport = "USB"
            verify(findChild(capsule, "profilePill").visible)
            verify(findChild(capsule, "transportPill").visible)
            compare(findChild(capsule, "recordingMark"), null)
        }

        function test_compactButtonKeepsTheSquareAndShrinksItsIcon() {
            const chevron = createTemporaryQmlObject(
                "import GameScrcpy.Controls\nToolbarButton { compact: true; iconName: \"chevron-down\"; text: \"Options\" }", root)
            compare(chevron.implicitWidth, Theme.size.toolButton)
            compare(chevron.implicitHeight, Theme.size.toolButton)
            compare(chevron.contentItem.children[0].size, Theme.size.iconSmall)
            compare(back.contentItem.children[0].size, Theme.size.icon)
        }

        function test_keyHintGrowsWithItsTextAndShowsItsTag() {
            const hint = createTemporaryQmlObject("import GameScrcpy.Controls\nKeyHint { text: \"W\" }", root)
            compare(hint.implicitHeight, Theme.size.keyCap)
            compare(hint.implicitWidth, Theme.size.keyCap)
            verify(!findChild(hint, "tag").visible)
            const wide = hint.implicitWidth
            hint.text = "Space"
            tryVerify(() => hint.implicitWidth > wide)
            hint.small = true
            compare(hint.implicitHeight, Theme.size.keyCapSmall)
            hint.tagIcon = "refresh-cw"
            verify(findChild(hint, "tag").visible)
            compare(hint.Accessible.name, "Space")
        }

        function test_keyHintShapes_data() {
            return [
                { tag: "tap", shape: "tap" },
                { tag: "long press", shape: "longPress" },
                { tag: "turbo", shape: "turbo" },
                { tag: "camera", shape: "camera" },
                { tag: "free look", shape: "freeLook" },
                { tag: "skill", shape: "aim" },
                { tag: "zoom in", shape: "zoomIn" },
                { tag: "zoom out", shape: "zoomOut" }
            ]
        }

        function test_keyHintShapes(data) {
            const hint = createTemporaryQmlObject("import GameScrcpy.Controls\nKeyHint { text: \"Q\"; shape: \"" + data.shape + "\" }", root)
            compare(hint.implicitHeight, Theme.size.keyCap)
            compare(hint.implicitWidth, Theme.size.keyCap)
            compare(hint.corner, hint.side / 2)
            compare(findChild(hint, "face").radius, hint.side / 2)
            hint.text = "Ctrl+Shift+F"
            tryVerify(() => hint.implicitWidth > Theme.size.keyCap)
        }

        function test_keyHintIsRoundUnlessSquare() {
            const hint = createTemporaryQmlObject("import GameScrcpy.Controls\nKeyHint { text: \"W\"; small: true }", root)
            compare(hint.form, "tap")
            compare(hint.corner, hint.side / 2)
            compare(hint.implicitHeight, Theme.size.keyCapSmall)
            compare(hint.shownIcon, "")
            hint.square = true
            compare(hint.corner, Theme.size.keyCapSquareRadius)
            compare(findChild(hint, "face").radius, Theme.size.keyCapSquareRadius)
        }

        function test_keyHintDrawsMouseButtons_data() {
            return [
                { tag: "left", button: "left" },
                { tag: "right", button: "right" },
                { tag: "middle", button: "middle" },
                { tag: "wheel up", button: "wheelUp" },
                { tag: "wheel left", button: "wheelLeft" },
                { tag: "back", button: "back" }
            ]
        }

        function test_keyHintDrawsMouseButtons(data) {
            const hint = createTemporaryQmlObject("import GameScrcpy.Controls\nKeyHint { shape: \"tap\"; mouseButton: \"" + data.button + "\" }", root)
            compare(hint.shownIcon, "mouse")
            compare(hint.implicitWidth, Theme.size.keyCap)
            hint.text = "Shift+"
            tryVerify(() => hint.implicitWidth > Theme.size.keyCap)
        }

        function test_mappingPreviewPlacesItsMarkers() {
            const preview = createTemporaryQmlObject("import GameScrcpy.Controls\nMappingPreview {}", root)
            compare(preview.implicitWidth, Theme.size.previewLong)
            compare(preview.implicitHeight, Theme.size.previewShort)
            preview.markers = [{ type: "tap", x: 0.5, y: 0.25, rx: 0, ry: 0 },
                               { type: "wasd", x: 0.2, y: 0.8, rx: 0.1, ry: 0.15 }]
            const marker = findChild(preview, "marker")
            verify(marker !== null)
            compare(marker.x, preview.width / 2)
            compare(marker.y, preview.height / 4)
            const markers = Array.from(marker.parent.children).filter(child => child.objectName === "marker")
            compare(markers.length, 2)
            const stick = markers[1].children[0]
            compare(stick.type, "wasd")
            compare(stick.scale, Theme.hint.thumbScale)
            verify(!stick.shaded)
            compare(stick.rx * stick.scale, 0.1 * preview.width)
            compare(stick.ry * stick.scale, 0.15 * preview.height)
            preview.portrait = true
            compare(preview.implicitWidth, Theme.size.previewPortrait)
        }

        function test_edgeGlowFadesInWhileActive() {
            const glow = createTemporaryQmlObject("import GameScrcpy.Controls\nEdgeGlow { width: 200; height: 100 }", root)
            verify(!glow.visible)
            glow.active = true
            tryCompare(glow, "opacity", 1)
            compare(findChild(glow, "edge").border.width, Theme.size.edgeLine)
            glow.active = false
            tryVerify(() => !glow.visible)
        }

        function test_R11_theToolbarSaysHowWideItIsAtEachTier() {
            const bar = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nFloatingToolbar { ToolbarButton { objectName: "one"; iconName: "house"; text: "One" } '
                + 'ToolbarSeparator { objectName: "line"; tier: "tight" } '
                + 'ToolbarButton { objectName: "two"; iconName: "monitor"; text: "Two"; tier: "compact" } '
                + 'ToolbarButton { objectName: "three"; iconName: "camera"; text: "Three"; tier: "tight" } }', root)
            const one = findChild(bar, "one")
            const two = findChild(bar, "two")
            const three = findChild(bar, "three")
            const line = findChild(bar, "line")
            verify(one !== null && two !== null && three !== null && line !== null)
            fuzzyCompare(bar.widthOf("tight"), one.implicitWidth, 0.5)
            fuzzyCompare(bar.widthOf("compact"),
                         one.implicitWidth + line.implicitWidth + three.implicitWidth + 2 * Theme.space.xxs, 0.5)
            fuzzyCompare(bar.widthOf("full"),
                         one.implicitWidth + two.implicitWidth + three.implicitWidth + line.implicitWidth
                         + 3 * Theme.space.xxs, 0.5)
            compare(bar.widthOf("full") > bar.widthOf("compact"), true)
            bar.destroy()
        }

        function test_R11_theToolbarCountsAHiddenButtonAtTheTiersThatShowIt() {
            const bar = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nFloatingToolbar { ToolbarButton { objectName: "one"; iconName: "house"; text: "One" } '
                + 'ToolbarButton { objectName: "two"; iconName: "monitor"; text: "Two"; tier: "tight"; visible: false } '
                + 'ToolbarButton { objectName: "three"; iconName: "camera"; text: "Three"; available: false } }', root)
            const one = findChild(bar, "one")
            const two = findChild(bar, "two")
            verify(one !== null && two !== null)
            fuzzyCompare(bar.widthOf("full"), one.implicitWidth + two.implicitWidth + Theme.space.xxs, 0.5)
            fuzzyCompare(bar.widthOf("compact"), bar.widthOf("full"), 0.5)
            fuzzyCompare(bar.widthOf("tight"), one.implicitWidth, 0.5)
            bar.destroy()
        }

        function swatchBar() {
            const swatch = (name, tone) => 'Rectangle { objectName: "' + name + '"; property bool placed: true; '
                                          + 'width: Theme.size.capsuleButton; height: width; color: Theme.colors.' + tone + ' }\n'
            return createTemporaryQmlObject(
                'import QtQuick\nimport GameScrcpy.Theme\nimport GameScrcpy.Controls\nFloatingToolbar {\npinned: true\n'
                + swatch("red", "danger") + swatch("green", "success") + swatch("yellow", "warning")
                + swatch("blue", "info") + '}', root)
        }

        function test_R12_theToolbarLaysItsPiecesOutInTheOrderItIsGiven() {
            const bar = swatchBar()
            const red = findChild(bar, "red")
            const green = findChild(bar, "green")
            const yellow = findChild(bar, "yellow")
            const blue = findChild(bar, "blue")
            green.visible = false
            bar.arrange([blue, yellow, red])
            verify(!green.placed)
            verify(red.placed && yellow.placed && blue.placed)
            compare(bar.pieces.indexOf(blue) < bar.pieces.indexOf(yellow), true)
            compare(bar.pieces.indexOf(yellow) < bar.pieces.indexOf(red), true)
            waitForItemPolished(red.parent)
            verify(blue.x < yellow.x)
            verify(yellow.x < red.x)
            fuzzyCompare(bar.widthOf("full"), 3 * Theme.size.capsuleButton + 2 * Theme.space.xxs, 0.5)
            bar.arrange([red, green, yellow, blue])
            verify(green.placed)
            fuzzyCompare(bar.widthOf("full"), 4 * Theme.size.capsuleButton + 3 * Theme.space.xxs, 0.5)
            bar.destroy()
        }

        function test_R12_aPieceShownAfterTheToolbarReorderedItIsDrawn() {
            const bar = swatchBar()
            bar.x = Theme.space.lg
            bar.y = Theme.space.lg
            bar.reveal()
            tryCompare(bar, "opacity", 1)
            const pieces = ["red", "green", "yellow", "blue"].map(name => findChild(bar, name))
            const drawn = () => {
                const image = grabImage(bar)
                const scale = image.width / bar.width
                return pieces.every(piece => {
                    const at = piece.mapToItem(bar, piece.width / 2, piece.height / 2)
                    return Qt.colorEqual(image.pixel(Math.round(at.x * scale), Math.round(at.y * scale)), piece.color)
                })
            }
            verify(drawn())
            pieces[1].visible = false
            pieces[2].visible = false
            bar.arrange([pieces[3], pieces[0]])
            waitForItemPolished(pieces[0].parent)
            bar.arrange([pieces[2], pieces[0], pieces[1], pieces[3]])
            pieces[1].visible = true
            pieces[2].visible = true
            waitForItemPolished(pieces[0].parent)
            verify(pieces[2].x < pieces[0].x && pieces[0].x < pieces[1].x && pieces[1].x < pieces[3].x)
            tryVerify(drawn)
            bar.destroy()
        }

        function test_R12_childOrderRefusesItemsOfDifferentParents() {
            const bar = swatchBar()
            const red = findChild(bar, "red")
            const blue = findChild(bar, "blue")
            const before = bar.pieces.indexOf(red)
            ignoreWarning(/takes children of one parent/)
            ChildOrder.arrange([blue, root])
            ignoreWarning(/takes each item once/)
            ChildOrder.arrange([blue, red, blue])
            compare(bar.pieces.indexOf(red), before)
            bar.destroy()
        }

        function test_flatToolbarDrawsNoSurface() {
            const flat = createTemporaryQmlObject(
                "import GameScrcpy.Controls\nFloatingToolbar { flat: true; ToolbarButton { iconName: \"pin\"; text: \"Pin\" } }", root)
            flat.reveal()
            tryCompare(flat, "opacity", 1)
            verify(!findChild(flat, "face").visible)
            flat.flat = false
            verify(findChild(flat, "face").visible)
            compare(flat.implicitHeight, Theme.size.capsule)
        }

        function test_toolbarStartsHidden() {
            const fresh = createTemporaryQmlObject("import GameScrcpy.Controls\nFloatingToolbar {}", root)
            verify(!fresh.shown)
            verify(!fresh.visible)
            compare(fresh.opacity, 0)
        }

        function test_revealShowsAndConcealHides() {
            toolbar.reveal()
            verify(toolbar.shown)
            tryVerify(() => toolbar.visible)
            tryCompare(toolbar, "opacity", 1)
            toolbar.conceal()
            verify(!toolbar.shown)
            tryVerify(() => !toolbar.visible)
        }

        function test_pinnedToolbarIgnoresConcealUntilUnpinned() {
            toolbar.hideDelay = 20
            toolbar.pinned = true
            toolbar.reveal()
            toolbar.conceal()
            verify(toolbar.shown)
            wait(100)
            verify(toolbar.shown)
            toolbar.pinned = false
            tryCompare(toolbar, "shown", false)
            tryVerify(() => !toolbar.visible)
        }

        function test_toolbarHidesByItselfAfterTheDelay() {
            toolbar.hideDelay = 50
            toolbar.reveal()
            verify(toolbar.shown)
            tryCompare(toolbar, "shown", false)
            tryCompare(toolbar, "visible", false)
        }

        function test_hoverKeepsTheToolbarShown() {
            toolbar.reveal()
            tryVerify(() => toolbar.visible)
            tryVerify(() => {
                if (!toolbar.hovered)
                    mouseMove(toolbar, toolbar.width / 2, toolbar.height / 2)
                return toolbar.hovered
            })
            toolbar.hideDelay = 50
            toolbar.conceal()
            wait(150)
            verify(toolbar.shown)
            moveAway()
            tryVerify(() => !toolbar.hovered)
            tryCompare(toolbar, "shown", false)
            tryVerify(() => !toolbar.visible)
        }

        function test_checkableButtonTogglesOnClick() {
            showToolbar()
            mouseClick(mute)
            verify(mute.checked)
            mouseClick(mute)
            verify(!mute.checked)
        }

        function test_selectedButtonLeavesTheStateToItsOwner() {
            showToolbar()
            const face = findChild(diagnostics.background, "face")
            verify(Qt.colorEqual(face.color, "transparent"))
            diagnostics.selected = true
            verify(Qt.colorEqual(face.color, Theme.colors.stateSelected))
            mouseClick(diagnostics)
            compare(diagnosticsClicks.count, 1)
            verify(diagnostics.selected)
            verify(!diagnostics.checkable)
            verify(!diagnostics.checked)
            diagnostics.selected = false
            mouseClick(diagnostics)
            compare(diagnosticsClicks.count, 2)
            verify(!diagnostics.selected)
            verify(!diagnostics.checked)
        }

        function test_disabledButtonIgnoresClicks() {
            showToolbar()
            mouseClick(back)
            compare(backClicks.count, 1)
            mouseClick(unavailable)
            compare(unavailableClicks.count, 0)
        }

        function test_buttonTakesKeyboardFocusOnlyByTab() {
            showToolbar()
            mouseClick(back)
            verify(!back.activeFocus)
            back.forceActiveFocus(Qt.TabFocusReason)
            verify(back.visualFocus)
            keyClick(Qt.Key_Space)
            compare(backClicks.count, 2)
        }

        function test_toolTipNamesTheShortcut() {
            compare(findChild(back, "toolTip").text, "Back")
            compare(findChild(back, "toolTip").shortcut, "Esc")
            compare(findChild(mute, "toolTip").text, "Mute")
            compare(findChild(mute, "toolTip").shortcut, "")
        }

        function test_R12_aDisabledButtonsNoteShowsOnHover() {
            const run = createTemporaryQmlObject(
                'import GameScrcpy.Controls\nToolbarButton { x: 8; y: 240; showText: true; iconName: "play"; '
                + 'text: "Run"; note: "No phone is mirroring"; enabled: false }', root)
            const tip = findChild(run, "toolTip")
            verify(tip !== null)
            compare(tip.text, "Run")
            compare(tip.detail, "No phone is mirroring")
            compare(run.Accessible.description, "No phone is mirroring")
            verify(!tip.shown)
            mouseMove(run, run.width / 2, run.height / 2)
            tryCompare(tip, "shown", true)
            tryCompare(tip, "opacity", 1)
            compare(findChild(tip, "tooltipDetail").text, "No phone is mirroring")
            moveAway()
            tryVerify(() => !tip.shown)
            run.destroy()
        }

        function test_capsuleShowsOnlyTheKnownValues() {
            verify(!capsule.visible)
            capsule.framesPerSecond = 59.6
            compare(capsule.summary, "60 fps")
            verify(capsule.visible)
            capsule.transport = "USB"
            compare(capsule.summary, "60 fps · USB")
            capsule.latencyMs = 12.4
            compare(capsule.summary, "60 fps · 12 ms · USB")
            compare(findChild(capsule, "rateText").text, "60 fps · 12 ms")
            capsule.framesPerSecond = -1
            compare(capsule.summary, "12 ms · USB")
            capsule.latencyMs = 0
            capsule.transport = ""
            compare(capsule.summary, "0 ms")
            verify(!findChild(capsule, "transportPill").visible)
            capsule.latencyMs = -1
            compare(capsule.summary, "")
            verify(!capsule.visible)
        }

        function test_toastsArePillsThatShowTheirIcon() {
            const toast = createTemporaryQmlObject(
                "import GameScrcpy.Controls\nToast { capsule: true; iconName: \"keyboard\" }", root)
            toast.show("Rest the pointer at the top to show the toolbar", "info")
            tryVerify(() => toast.opened)
            const badge = findChild(toast.contentItem, "iconBadge")
            verify(badge.visible)
            compare(toast.background.radius, toast.height / 2)
            toast.iconName = ""
            verify(!badge.visible)
            toast.close()
            tryVerify(() => !toast.visible)
        }

        function test_plainToastIsAPillToo() {
            const toast = createTemporaryQmlObject(
                "import GameScrcpy.Controls\nToast { iconName: \"keyboard\" }", root)
            toast.show("Saved", "ok")
            tryVerify(() => toast.opened)
            verify(findChild(toast.contentItem, "iconBadge").visible)
            compare(toast.background.radius, toast.height / 2)
            toast.close()
            tryVerify(() => !toast.visible)
        }

        function test_longToastStaysInsideANarrowWindow() {
            const narrow = createTemporaryQmlObject("import QtQuick\nItem { width: 300; height: 200 }", root)
            const toast = createTemporaryQmlObject(
                "import GameScrcpy.Controls\nToast { capsule: true; iconName: \"triangle-alert\" }", root)
            toast.parent = narrow
            toast.show("Logic error: logic.ts line 3: Error: something went wrong far away from the start", "info")
            tryVerify(() => toast.opened)
            tryVerify(() => toast.width <= narrow.width - 2 * Theme.space.sm)
            verify(toast.x >= Theme.space.sm)
            verify(findChild(toast.contentItem, "message").truncated)
            narrow.width = 1000
            const message = findChild(toast.contentItem, "message")
            tryVerify(() => !message.truncated || toast.width === Theme.size.toastMaxWidth)
            verify(toast.width <= Theme.size.toastMaxWidth)
            toast.close()
            tryVerify(() => !toast.visible)
        }

        function test_buildsInEitherTheme_data() {
            return [
                { tag: "FloatingToolbar", qml: 'FloatingToolbar { ToolbarButton { iconName: "house"; text: "Home" } ToolbarSeparator {} ToolbarButton { iconName: "maximize-2"; text: "Full screen"; checkable: true; checked: true } }' },
                { tag: "ToolbarButton", qml: 'ToolbarButton { iconName: "rotate-cw"; text: "Rotate"; shortcut: "Ctrl R" }' },
                { tag: "ToolbarSeparator", qml: 'ToolbarSeparator {}' },
                { tag: "StatusCapsule", qml: 'StatusCapsule { framesPerSecond: 60; latencyMs: 12; transport: "USB"; profileName: "Shooter"; cameraLocked: true; problem: "Delay is high" }' },
                { tag: "RecordingCapsule", qml: 'RecordingCapsule { time: "00:42"; note: "Picture · Sound · Operations" }' },
                { tag: "KeyHint", qml: 'KeyHint { text: "L"; iconName: "mouse"; tagIcon: "history" }' },
                { tag: "turbo KeyHint", qml: 'KeyHint { shape: "turbo"; mouseButton: "left" }' },
                { tag: "modified mouse KeyHint", qml: 'KeyHint { small: true; text: "Shift+"; mouseButton: "wheelDown" }' },
                { tag: "long press KeyHint", qml: 'KeyHint { shape: "longPress"; text: "Ctrl+E" }' },
                { tag: "camera KeyHint", qml: 'KeyHint { shape: "camera"; text: "Tab" }' },
                { tag: "free look KeyHint", qml: 'KeyHint { shape: "freeLook"; text: "Alt" }' },
                { tag: "skill KeyHint", qml: 'KeyHint { shape: "aim"; text: "1" }' },
                { tag: "zoom KeyHint", qml: 'KeyHint { shape: "zoomOut"; small: true; text: "Wheel ↓" }' },
                { tag: "MappingPreview", qml: 'MappingPreview { markers: [{ type: "camera", x: 0.5, y: 0.5, rx: 0, ry: 0 }] }' }
            ]
        }

        function test_buildsInEitherTheme(data) {
            const control = createTemporaryQmlObject("import QtQuick\nimport GameScrcpy.Controls\n" + data.qml, root)
            verify(control.implicitWidth > 0)
            verify(control.implicitHeight > 0)
            Theme.dark = false
            Theme.reducedTransparency = true
            Theme.dark = true
            Theme.reducedTransparency = false
        }
    }
}
