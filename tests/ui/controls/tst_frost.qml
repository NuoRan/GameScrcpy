import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: root

    property bool edgeShown: false
    property bool surfaceShown: true

    width: 480
    height: 320

    AmbientBackdrop {
        id: backdrop

        anchors.fill: parent
        seed: 1
        pinnedTime: 0
        frostSource: true
    }

    Rectangle {
        id: lightHalf

        width: root.width / 2
        height: root.height
        color: "#FFFFFF"
    }

    Rectangle {
        id: darkHalf

        x: root.width / 2
        width: root.width / 2
        height: root.height
        color: "#000000"
    }

    Item {
        id: edge

        anchors.fill: parent
        visible: root.edgeShown

        Rectangle {
            width: root.width / 2
            height: root.height
            color: "#FFFFFF"
        }

        Rectangle {
            x: root.width / 2
            width: root.width / 2
            height: root.height
            color: "#000000"
        }
    }

    FrostSource {
        item: edge
    }

    Item {
        id: lineup

        property bool listed: false

        x: 400
        y: 280
        width: 60
        height: 30

        Rectangle {
            id: lower

            width: 10
            height: 10
            color: "#FF0000"
        }

        Rectangle {
            id: upper

            x: 20
            width: 10
            height: 10
            color: "#0000FF"
        }

        Item {
            id: readerHolder

            x: 40
            width: 10
            height: 10

            Item {
                id: reader

                width: 10
                height: 10
            }
        }

        FrostSource {
            item: lineup.listed ? lower : null
        }

        FrostSource {
            item: lineup.listed ? upper : null
        }

        FrostSource {
            item: lineup.listed ? readerHolder : null
        }

        FrostSources {
            id: readerSources

            item: reader
        }
    }

    Item {
        id: geometry

        visible: false

        Item {
            id: stage

            x: 10
            y: 20
            width: 200
            height: 100
            transform: Translate {
                id: shift
            }

            Item {
                id: middle

                x: 5
                y: 5
                width: 100
                height: 50

                Item {
                    id: probe

                    x: 3
                    y: 4
                    width: 20
                    height: 10
                }
            }
        }

        Item {
            id: elsewhere

            x: 300
            y: 200
            width: 10
            height: 10
        }
    }

    MappedRect {
        id: mapped

        item: probe
        margin: 2
    }

    MappedRect {
        id: mappedToStage

        item: probe
        to: elsewhere
    }

    SignalSpy {
        id: remapped

        target: mapped
        signalName: "rectChanged"
    }

    Item {
        id: holder

        x: 40
        y: 120
        width: 80
        height: 80

        Frosted {
            id: following

            anchors.fill: parent
            blur: 32
            visible: root.edgeShown
        }
    }

    Frosted {
        id: across

        x: 200
        y: 120
        width: 80
        height: 80
        blur: 32
        visible: false
    }

    PopupSurface {
        id: surface

        x: 80
        y: 60
        width: 320
        height: 200
        deep: false
        visible: root.surfaceShown && !root.edgeShown
    }

    Dialog {
        id: dialog

        title: "Close the main window"
        acceptText: ""
        rejectText: ""
        closable: false
        implicitWidth: 200
    }

    SignalSpy {
        id: opened

        target: dialog
        signalName: "opened"
    }

    Item {
        id: cleanParent

        x: 10
        y: 10
        width: 200
        height: 200
    }

    TestCase {
        id: test

        name: "Frost"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            Theme.reducedMotion = true
        }

        function cleanup() {
            readerHolder.z = 0
            dialog.close()
            tryCompare(dialog, "visible", false)
            opened.clear()
            remapped.clear()
            root.edgeShown = false
            root.surfaceShown = true
            backdrop.frostSource = true
            across.visible = false
            holder.x = 40
            lineup.listed = false
            lineup.z = 0
            lower.z = 0
            upper.visible = true
            probe.parent = middle
            stage.x = 10
            shift.x = 0
            middle.scale = 1
            elsewhere.x = 300
            elsewhere.y = 200
            Theme.reducedMotion = false
            Theme.reducedTransparency = false
            Theme.dark = true
        }

        function needsShaders() {
            if (root.GraphicsInfo.api === GraphicsInfo.Software)
                skip("the software scene graph runs no shaders; gs_frost_blur checks this on the graphics card")
        }

        function pixelAt(image: var, x: real, y: real): color {
            const scale = image.width / root.width
            return image.pixel(Math.floor(x * scale), Math.floor(y * scale))
        }

        function shade(image: var, x: real, y: real): real {
            const pixel = pixelAt(image, x, y)
            return (pixel.r + pixel.g + pixel.b) / 3
        }

        function expectedRect(item: Item, to: Item, margin: real): rect {
            return item.mapToItem(to, -margin, -margin, item.width + 2 * margin, item.height + 2 * margin)
        }

        function compareRect(actual: rect, expected: rect) {
            fuzzyCompare(actual.x, expected.x, 0.001)
            fuzzyCompare(actual.y, expected.y, 0.001)
            fuzzyCompare(actual.width, expected.width, 0.001)
            fuzzyCompare(actual.height, expected.height, 0.001)
        }

        function itemsInAWindow(item: Item): list<Item> {
            const found = []
            const walk = at => {
                if (at.Window.window !== null)
                    found.push(at)
                for (const child of at.children)
                    walk(child)
            }
            walk(item)
            return found
        }

        function itemsUnder(item: Item): list<Item> {
            let found = [item]
            for (const child of item.children)
                found = found.concat(itemsUnder(child))
            return found
        }

        function grabsOf(item: Item): list<Item> {
            return itemsUnder(item).filter(at => at.objectName === "frostGrab")
        }

        function makeFrostHolder() {
            return createTemporaryQmlObject('import QtQuick\nimport GameScrcpy.Controls\n'
                                            + 'Item { width: 120; height: 120; '
                                            + 'Rectangle { id: picture; objectName: "picture"; width: 120; height: 120; color: "#808080" } '
                                            + 'FrostSource { item: picture } '
                                            + 'Frosted { objectName: "glass"; x: 10; y: 10; width: 60; height: 60 } }',
                                            cleanParent)
        }

        function test_R12_aFrostedBuildsItsBlurOnlyWhenItIsActive() {
            const holder = createTemporaryQmlObject('import QtQuick\nimport GameScrcpy.Controls\n'
                                                    + 'Item { width: 120; height: 120; '
                                                    + 'Rectangle { id: picture; objectName: "picture"; width: 120; height: 120; color: "#808080" } '
                                                    + 'FrostSource { item: picture } '
                                                    + 'Frosted { objectName: "glass"; visible: false; x: 10; y: 10; width: 60; height: 60 } }',
                                                    cleanParent)
            const glass = findChild(holder, "glass")
            const blur = findChild(glass, "frostBlur")
            verify(!blur.blurEnabled, "the hidden glass builds its blur")
            const shape = findChild(glass, "frostShape")
            verify(shape !== null, "the glass has no shape to mask with")
            verify(!shape.layer.enabled, "the hidden glass enables its mask layer")
            glass.visible = true
            tryVerify(() => blur.blurEnabled, 5000)
            verify(shape.layer.enabled, "the shown glass does not enable its mask layer")
        }

        function test_R12_aFrostedWithoutAVisibleSourceBuildsNoBlur() {
            backdrop.frostSource = false
            const glass = createTemporaryQmlObject('import GameScrcpy.Controls\n'
                                                   + 'Frosted { objectName: "empty"; x: 10; y: 10; width: 60; height: 60 }',
                                                   cleanParent)
            const blur = findChild(glass, "frostBlur")
            const shape = findChild(glass, "frostShape")
            verify(!blur.blurEnabled, "the glass without a source builds its blur")
            verify(!shape.layer.enabled, "the glass without a source enables its mask layer")
            backdrop.frostSource = true
            tryVerify(() => blur.blurEnabled, 5000)
            verify(shape.layer.enabled, "the glass with a source does not enable its mask layer")
        }

        function test_R12_onlyAThickPanelBuildsTheFrosted() {
            const card = createTemporaryQmlObject('import GameScrcpy.Controls\n'
                                                  + 'GlassPanel { level: GlassPanel.Card; solid: false; width: 120; height: 80 }',
                                                  cleanParent)
            compare(findChild(card, "frostBlur"), null)
            const island = createTemporaryQmlObject('import GameScrcpy.Controls\n'
                                                    + 'GlassPanel { level: GlassPanel.Island; solid: false; width: 120; height: 80 }',
                                                    cleanParent)
            compare(findChild(island, "frostBlur"), null)
            const thick = createTemporaryQmlObject('import GameScrcpy.Controls\n'
                                                   + 'GlassPanel { level: GlassPanel.Thick; solid: false; width: 120; height: 80 }',
                                                   cleanParent)
            tryVerify(() => findChild(thick, "frostBlur") !== null, 5000, "a thick panel has no glass")
            const bare = createTemporaryQmlObject('import GameScrcpy.Controls\n'
                                                  + 'GlassPanel { level: GlassPanel.Thick; bare: true; solid: false; width: 120; height: 80 }',
                                                  cleanParent)
            compare(findChild(bare, "frostBlur"), null)
            const solid = createTemporaryQmlObject('import GameScrcpy.Controls\n'
                                                   + 'GlassPanel { level: GlassPanel.Thick; solid: true; width: 120; height: 80 }',
                                                   cleanParent)
            compare(findChild(solid, "frostBlur"), null)
        }

        function test_R12_aThickPanelInAHiddenParentBuildsTheFrostedOnlyWhenItIsShown() {
            const holder = createTemporaryQmlObject('import QtQuick\nimport GameScrcpy.Controls\n'
                                                    + 'Item { objectName: "hiddenHolder"; visible: false; width: 120; height: 90; '
                                                    + 'GlassPanel { objectName: "hiddenPanel"; anchors.fill: parent; '
                                                    + 'level: GlassPanel.Thick; solid: false } }', cleanParent)
            const panel = findChild(holder, "hiddenPanel")
            verify(panel !== null)
            verify(!panel.reached, "the hidden panel latched as reached")
            compare(findChild(holder, "frostBlur"), null)
            holder.visible = true
            tryVerify(() => findChild(holder, "frostBlur") !== null, 5000,
                      "the shown panel has no glass")
            verify(panel.reached)
            const blur = findChild(holder, "frostBlur")
            tryVerify(() => blur.blurEnabled, 5000)
            holder.visible = false
            compare(findChild(holder, "frostBlur"), blur)
            tryVerify(() => !blur.blurEnabled, 5000)
            holder.visible = true
            tryVerify(() => blur.blurEnabled, 5000)
        }

        function test_R12_aKeyHintBuildsGlassOnlyWhenItWantsIt() {
            const plain = createTemporaryQmlObject('import GameScrcpy.Controls\nKeyHint { text: "W"; frosted: false }',
                                                   cleanParent)
            compare(findChild(plain, "frostBlur"), null)
            const tiny = createTemporaryQmlObject('import GameScrcpy.Controls\nKeyHint { text: "W"; tiny: true }',
                                                  cleanParent)
            compare(findChild(tiny, "frostBlur"), null)
            const glass = createTemporaryQmlObject('import GameScrcpy.Controls\nKeyHint { text: "W" }', cleanParent)
            tryVerify(() => findChild(glass, "frostBlur") !== null, 5000, "a full key hint has no glass")
        }

        function test_R12_aStatusCapsuleBuildsGlassOnlyWhenItIsNotFlat() {
            const flat = createTemporaryQmlObject('import GameScrcpy.Controls\n'
                                                  + 'StatusCapsule { flat: true; framesPerSecond: 60; transport: "USB" }',
                                                  cleanParent)
            compare(findChild(flat, "frostBlur"), null)
            const glass = createTemporaryQmlObject('import GameScrcpy.Controls\n'
                                                   + 'StatusCapsule { framesPerSecond: 60; transport: "USB" }',
                                                   cleanParent)
            tryVerify(() => findChild(glass, "frostBlur") !== null, 5000, "a raised status capsule has no glass")
        }

        function test_theThickTintAndTheScrimAreAtLeastAsOpaqueAsTheMockups_data() {
            return [{ tag: "dark", dark: true, thick: 0.9, scrim: 0.48 }, { tag: "light", dark: false, thick: 0.94, scrim: 0.22 }]
        }

        function test_theThickTintAndTheScrimAreAtLeastAsOpaqueAsTheMockups(data) {
            Theme.dark = data.dark
            verify(Theme.glass.thickClear.a >= data.thick - 1 / 255, Theme.glass.thickClear.a)
            verify(Theme.colors.scrim.a >= data.scrim - 1 / 255, Theme.colors.scrim.a)
        }

        function test_whatIsBehindAPopupSurfaceCannotBeRead_data() {
            return [{ tag: "dark", dark: true, solid: false }, { tag: "light", dark: false, solid: false },
                    { tag: "dark solid", dark: true, solid: true }, { tag: "light solid", dark: false, solid: true }]
        }

        function test_whatIsBehindAPopupSurfaceCannotBeRead(data) {
            Theme.dark = data.dark
            Theme.reducedTransparency = data.solid
            waitForRendering(root)
            const image = grabImage(root)
            const overLight = pixelAt(image, surface.x + 60, surface.y + surface.height / 2)
            const overDark = pixelAt(image, surface.x + surface.width - 60, surface.y + surface.height / 2)
            const apart = Math.max(Math.abs(overLight.r - overDark.r), Math.abs(overLight.g - overDark.g),
                                   Math.abs(overLight.b - overDark.b))
            verify(apart <= 6 / 255, "white and black behind the surface differ by " + Math.round(apart * 255))
        }

        function test_anOpenDialogDimsTheWindowBehindIt_data() {
            return [{ tag: "dark", dark: true, under: 0.6 }, { tag: "light", dark: false, under: 0.85 }]
        }

        function test_anOpenDialogDimsTheWindowBehindIt(data) {
            Theme.dark = data.dark
            root.surfaceShown = false
            waitForRendering(root)
            const before = pixelAt(grabImage(root), 10, 10)
            compare(before.r, 1)
            dialog.open()
            opened.wait()
            waitForRendering(root)
            const after = pixelAt(grabImage(root), 10, 10)
            verify(after.r < data.under, "the page next to the dialog is not dimmed: " + Math.round(after.r * 255))
        }

        function test_R12_aDialogOnTheOverlayReadsWhatTheWindowShowsBehindIt() {
            Theme.dark = true
            root.surfaceShown = false
            root.edgeShown = true
            waitForRendering(root)
            dialog.open()
            opened.wait()
            tryVerify(() => findChild(dialog.background, "frostBlur") !== null, 5000,
                      "the dialog never builds its glass")
            const frosted = findChild(dialog.background, "frostBlur").parent
            tryVerify(() => grabsOf(frosted).length > 0, 5000, "the dialog on the overlay reads nothing behind it")
            const read = grabsOf(frosted).map(grab => grab.sourceItem)
            verify(read.indexOf(backdrop) >= 0, "the dialog on the overlay does not read the backdrop behind it")
            verify(read.indexOf(edge) >= 0, "the dialog on the overlay does not read the edge behind it")
        }

        function test_R12_aDialogOnTheOverlayDrawsWhatTheWindowShowsBehindIt() {
            needsShaders()
            Theme.dark = true
            root.surfaceShown = false
            root.edgeShown = true
            waitForRendering(root)
            dialog.open()
            opened.wait()
            waitForRendering(root)
            const middle = dialog.y + dialog.height / 2
            const sample = () => {
                const image = grabImage(root)
                return {
                    glass: shade(image, dialog.x + 14, middle) - shade(image, dialog.x + dialog.width - 14, middle),
                    scene: shade(image, 10, middle) - shade(image, root.width - 10, middle)
                }
            }
            tryVerify(() => sample().glass > 0, 5000, "the dialog on the overlay never draws the light half behind it")
            const withSource = sample()
            root.edgeShown = false
            backdrop.frostSource = false
            tryVerify(() => !findChild(dialog.background, "frostBase").visible, 5000,
                      "the dialog still reads a source after the window lost them")
            waitForRendering(root)
            const withoutSource = sample()
            verify(Math.abs(withoutSource.scene - withSource.scene) < withSource.scene * 0.1,
                   "the scene behind the dialog changed while the glass lost its source: " + withSource.scene
                   + " then " + withoutSource.scene)
            verify(withoutSource.glass > 0,
                   "the dialog without a source hides the light half behind it: " + withoutSource.glass)
            verify(withSource.glass > withoutSource.glass * 1.5,
                   "the dialog gains too little from the glass: " + withSource.glass + " with a source, "
                   + withoutSource.glass + " without")
        }

        function test_aSharpEdgeBehindTheGlassIsBlurred() {
            needsShaders()
            root.edgeShown = true
            across.visible = true
            waitForRendering(root)
            const middle = across.y + across.height / 2
            tryVerify(() => shade(grabImage(root), across.x + across.width - 2, middle) < 0.5, 5000,
                      "the glass never drew the dark half behind it")
            const image = grabImage(root)
            const nearLeft = shade(image, root.width / 2 - 4, middle)
            const nearRight = shade(image, root.width / 2 + 4, middle)
            verify(nearLeft - nearRight < 0.4, "the edge is still sharp: " + nearLeft + " / " + nearRight)
            const lightSide = shade(image, across.x + 2, middle)
            const darkSide = shade(image, across.x + across.width - 2, middle)
            verify(lightSide > darkSide, "the glass does not keep the light side on the left: " + lightSide + " / " + darkSide)
        }

        function test_R12_theGlassBlursAgainWhenItIsShownAfterBeingHidden() {
            needsShaders()
            root.edgeShown = true
            const glass = createTemporaryQmlObject("import GameScrcpy.Controls\n"
                                                   + "Frosted { x: 200; y: 120; width: 80; height: 80; blur: 32 }", root)
            const middle = glass.y + glass.height / 2
            tryVerify(() => shade(grabImage(root), glass.x + glass.width - 2, middle) < 0.5, 5000,
                      "the glass that was there from the start never drew the dark half behind it")
            glass.visible = false
            waitForRendering(root)
            glass.visible = true
            tryVerify(() => shade(grabImage(root), glass.x + glass.width - 2, middle) < 0.5, 5000,
                      "shown again, the glass no longer draws the dark half behind it")
            const image = grabImage(root)
            const lightSide = shade(image, glass.x + 2, middle)
            const darkSide = shade(image, glass.x + glass.width - 2, middle)
            verify(lightSide > darkSide, "shown again, the glass does not keep the light side on the left: " + lightSide
                                         + " / " + darkSide)
        }

        function test_theGlassFollowsWhenAnAncestorMoves() {
            needsShaders()
            root.edgeShown = true
            waitForRendering(root)
            const overLight = shade(grabImage(root), holder.x + holder.width / 2, holder.y + holder.height / 2)
            verify(overLight > 0.9, "over the white half the glass shows " + overLight)
            holder.x = 330
            waitForRendering(root)
            const overDark = shade(grabImage(root), holder.x + holder.width / 2, holder.y + holder.height / 2)
            verify(overDark < 0.1, "after moving over the black half the glass shows " + overDark)
        }

        function test_reducedTransparencyTurnsTheBlurOff() {
            root.edgeShown = true
            verify(findChild(following, "frostBlur").visible)
            Theme.reducedTransparency = true
            verify(!findChild(following, "frostBlur").visible)
            verify(!findChild(following, "frostBase").visible)
        }

        function test_theGlassBlursOnlyWhatIsShownBehindItInPaintOrder() {
            lineup.listed = true
            let items = readerSources.items
            verify(items.indexOf(backdrop) >= 0)
            verify(items.indexOf(lower) >= 0)
            verify(items.indexOf(upper) >= 0)
            compare(items.indexOf(readerHolder), -1)
            compare(items.indexOf(edge), -1)
            verify(items.indexOf(backdrop) < items.indexOf(lower))
            verify(items.indexOf(lower) < items.indexOf(upper))
            readerHolder.z = 2
            lower.z = 1
            items = readerSources.items
            verify(items.indexOf(upper) >= 0)
            verify(items.indexOf(upper) < items.indexOf(lower))
            readerHolder.z = 0
            compare(readerSources.items.indexOf(lower), -1)
            readerHolder.z = 2
            upper.visible = false
            compare(readerSources.items.indexOf(upper), -1)
            root.edgeShown = true
            verify(readerSources.items.indexOf(edge) >= 0)
            verify(readerSources.items.indexOf(edge) < readerSources.items.indexOf(lower))
            lineup.z = -1
            compare(readerSources.items.indexOf(edge), -1)
        }

        function test_aMappedRectFollowsEveryAncestor() {
            compareRect(mapped.rect, expectedRect(probe, null, 2))
            compareRect(mappedToStage.rect, expectedRect(probe, elsewhere, 0))
            stage.x = 50
            verify(remapped.count > 0)
            compareRect(mapped.rect, expectedRect(probe, null, 2))
            compareRect(mappedToStage.rect, expectedRect(probe, elsewhere, 0))
            remapped.clear()
            shift.x = 7
            verify(remapped.count > 0)
            compareRect(mapped.rect, expectedRect(probe, null, 2))
            remapped.clear()
            middle.scale = 2
            verify(remapped.count > 0)
            compareRect(mapped.rect, expectedRect(probe, null, 2))
            remapped.clear()
            elsewhere.y = 210
            compareRect(mappedToStage.rect, expectedRect(probe, elsewhere, 0))
            probe.parent = elsewhere
            verify(remapped.count > 0)
            compareRect(mapped.rect, expectedRect(probe, null, 2))
            remapped.clear()
            elsewhere.x = 320
            verify(remapped.count > 0)
            compareRect(mapped.rect, expectedRect(probe, null, 2))
            remapped.clear()
            stage.x = 60
            compare(remapped.count, 0)
        }

        function test_R12_aMappedRectKnowsThePartItsClippingAncestorsShow() {
            const box = createTemporaryQmlObject('import QtQuick\nItem { x: 10; y: 20; width: 100; height: 50; clip: true; '
                                                 + 'Item { objectName: "inner"; x: 60; y: -10; width: 80; height: 40 } }', root)
            const inner = findChild(box, "inner")
            const spot = createTemporaryQmlObject("import GameScrcpy.Controls\nMappedRect {}", root)
            spot.item = inner
            spot.to = root
            compareRect(spot.rect, Qt.rect(70, 10, 80, 40))
            compareRect(spot.clippedRect, Qt.rect(70, 20, 40, 30))
            box.clip = false
            compareRect(spot.clippedRect, Qt.rect(70, 10, 80, 40))
            box.clip = true
            box.x = 30
            compareRect(spot.clippedRect, Qt.rect(90, 20, 40, 30))
            box.width = 120
            compareRect(spot.clippedRect, Qt.rect(90, 20, 60, 30))
            inner.x = 200
            compareRect(spot.clippedRect, Qt.rect(230, 20, 0, 30))
        }

        function test_R12_theGlassLetsGoOfEveryPartWhenItLeavesTheWindow() {
            const holder = makeFrostHolder()
            const glass = findChild(holder, "glass")
            verify(findChild(glass, "frostGrab") !== null, "the glass reads nothing behind it")
            verify(itemsInAWindow(glass).length > 0, "the glass is not in a window at all")
            holder.parent = null
            compare(itemsInAWindow(glass).map(item => String(item)), [])
        }

        function test_R12_theGlassLetsGoOfEveryPartWhenAnotherGlassStandsBesideIt() {
            const holder = makeFrostHolder()
            const glass = findChild(holder, "glass")
            const companion = createTemporaryQmlObject("import GameScrcpy.Controls\n"
                                                       + "Frosted { objectName: \"companion\"; x: 140; y: 120; width: 50; height: 50 }",
                                                       cleanParent)
            const picture = findChild(holder, "picture")
            verify(grabsOf(companion).some(grab => grab.sourceItem === picture),
                   "the glass beside it does not read the same part")
            holder.parent = null
            compare(itemsInAWindow(glass).map(item => String(item)), [])
        }

        function test_R12_theGlassReadsThePartAgainWhenItComesBack() {
            const holder = makeFrostHolder()
            const glass = findChild(holder, "glass")
            const picture = findChild(holder, "picture")
            verify(grabsOf(glass).some(grab => grab.sourceItem === picture), "the glass does not read the picture at all")
            holder.parent = null
            compare(grabsOf(glass).length, 0)
            verify(!findChild(glass, "frostBase").visible, "the glass still calls itself active outside the window")
            holder.parent = cleanParent
            verify(grabsOf(glass).some(grab => grab.sourceItem === picture),
                   "the glass does not read the picture again after it comes back")
            compare(itemsInAWindow(glass).length, itemsUnder(glass).length)
        }
    }
}
