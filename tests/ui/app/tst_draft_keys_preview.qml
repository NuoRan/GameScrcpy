import QtQuick
import QtTest
import GameScrcpy.App
import "../../../src/app/qml" as Source

Item {
    id: root

    width: 600
    height: 400

    Component {
        id: previewComponent

        Source.DraftKeysPreview {
            width: 400
            height: 120
        }
    }

    TestCase {
        name: "DraftKeysPreview"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            DeviceManager.pictureObjects = ({})
            DeviceManager.mirrors = []
        }

        function framed(serial, width, height) {
            const picture = DeviceManager.pictureOf(serial)
            picture.size = Qt.size(width, height)
            picture.hasImage = true
            return picture
        }

        function test_R12_withoutAPhoneTheDraftShowsOnlyTheBackdropInThePictureShape() {
            const preview = createTemporaryObject(previewComponent, root, { keys: [{ x: 0.5, y: 0.5, key: "W" }] })
            verify(preview !== null)
            compare(preview.picture, null)
            const picture = findChild(preview, "draftPicture")
            compare(picture.item, null)
            const area = findChild(preview, "draftScreen")
            fuzzyCompare(area.width / area.height, 16 / 9, 0.001)
            compare(area.height, 120)
            fuzzyCompare(area.x, (400 - area.width) / 2, 1)
        }

        function test_R12_aPhoneWithoutAFrameLeavesTheBackdropEmpty() {
            DeviceManager.pictureOf("p1")
            const preview = createTemporaryObject(previewComponent, root, { serial: "p1" })
            verify(preview.picture !== null)
            compare(findChild(preview, "draftPicture").item, null)
        }

        function test_R12_thePhonesLatestFrameFillsTheSameAreaAsTheKeys() {
            const preview = createTemporaryObject(previewComponent, root,
                                                  { serial: "p1", keys: [{ x: 0.25, y: 0.5, key: "A" }] })
            compare(findChild(preview, "draftPicture").item, null)
            framed("p1", 2400, 1080)
            const loader = findChild(preview, "draftPicture")
            const shot = loader.item
            verify(shot !== null)
            verify(shot.visible)
            const area = findChild(preview, "draftScreen")
            fuzzyCompare(area.width / area.height, 2400 / 1080, 0.001)
            compare(shot.width, area.width)
            compare(shot.height, area.height)
            compare(shot.image, DeviceManager.pictureOf("p1").image)
            const mark = findChild(preview, "draftKey")
            verify(mark !== null)
            fuzzyCompare(mark.x + mark.width / 2, area.x + 0.25 * area.width, 0.5)
            fuzzyCompare(mark.y + mark.height / 2, area.y + 0.5 * area.height, 0.5)
            DeviceManager.pictureOf("p1").hasImage = false
            compare(findChild(preview, "draftPicture").item, null)
        }

        function test_R12_aFrameTurnedTheOtherWayIsNotUsedUnderTheDraft() {
            framed("p1", 2400, 1080)
            const preview = createTemporaryObject(previewComponent, root, { serial: "p1", portrait: true })
            compare(findChild(preview, "draftPicture").item, null)
            const area = findChild(preview, "draftScreen")
            fuzzyCompare(area.width / area.height, 9 / 16, 0.001)
        }

        function test_R12_aProfileDraftUsesThePhoneMirroringWithThatProfile() {
            DeviceManager.mirrors = [{ serial: "p1", profileId: "other" }, { serial: "p2", profileId: "abc" },
                                     { serial: "p3", profileId: "abc" }]
            const preview = createTemporaryObject(previewComponent, root, { target: "profile:abc" })
            compare(preview.phone, "p2")
            compare(preview.picture.serial, "p2")
            preview.target = "component:abc"
            compare(preview.phone, "")
            compare(preview.picture, null)
            preview.target = "profile:none"
            compare(preview.phone, "")
            preview.serial = "p1"
            preview.target = "profile:abc"
            compare(preview.phone, "p1")
        }
    }
}
