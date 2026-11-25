import QtQuick
import QtTest
import GameScrcpy.Theme
import GameScrcpy.Blueprint

Item {
    id: root

    width: 600
    height: 700

    BlueprintKeymap {
        id: keymap

        objectName: "probeKeymap"
        width: Theme.size.bpKeymap
        current: "fire"
        hints: [
            { id: "fire", control: 0, type: "hold", x: 0.8, y: 0.6, keys: [{ text: "F" }] },
            { id: "jump", control: 1, type: "tap", x: 0.9, y: 0.5, keys: [{ text: "Space" }] },
            { id: "move", control: 2, type: "wasd", x: 0.2, y: 0.7, keys: [{ text: "W" }] }
        ]
    }

    SignalSpy {
        id: chosen

        target: keymap
        signalName: "controlChosen"
    }

    TestCase {
        name: "BlueprintKeymap"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
            chosen.clear()
        }

        function test_r12_everyKeyOfThePictureHasAMark() {
            verify(findChild(keymap, "bpKeymap_fire") !== null)
            verify(findChild(keymap, "bpKeymap_jump") !== null)
            verify(findChild(keymap, "bpKeymap_move") !== null)
        }

        function test_r12_clickingAKeyOpensItsFile() {
            const jump = findChild(keymap, "bpKeymap_jump")
            verify(jump !== null)
            mouseClick(jump, jump.width / 2, jump.height / 2)
            compare(chosen.count, 1)
            compare(chosen.signalArguments[0][0], "jump")
        }
    }
}