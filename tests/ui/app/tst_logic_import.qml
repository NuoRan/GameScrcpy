import QtQuick
import QtTest

Item {
    id: root

    width: 900
    height: 700

    Loader {
        id: loader

        source: "../../../src/app/qml/LogicImportDialog.qml"
    }

    TestCase {
        name: "LogicImportDialog"
        when: windowShown

        function init() {
            failOnWarning(/.?/)
        }

        function test_askListsTheLogicOfEveryImportedProfile() {
            const dialog = loader.item
            verify(dialog !== null)
            dialog.ask([
                { url: "file:///a.gsprofile", file: "a.gsprofile", logic: ["logic.gsbp", "controls/F.gsbp"] },
                { url: "file:///b.gsprofile", file: "b.gsprofile" },
                { url: "file:///c.gsprofile", file: "c.gsprofile", logic: ["helper.ts"] }
            ])
            tryVerify(() => dialog.opened)
            compare(dialog.urls, ["file:///a.gsprofile", "file:///b.gsprofile", "file:///c.gsprofile"])
            compare(dialog.files, ["a.gsprofile", "b.gsprofile", "c.gsprofile"])
            compare(dialog.logic, ["logic.gsbp", "controls/F.gsbp", "helper.ts"])
            dialog.close()
            tryVerify(() => !dialog.visible)
        }

        SignalSpy {
            id: keysSpy

            target: loader.item
            signalName: "keysChosen"
        }

        SignalSpy {
            id: logicSpy

            target: loader.item
            signalName: "confirmed"
        }

        function test_R12_onlyTheKeysIsItsOwnChoiceBesideTurningOnTheLogic() {
            const dialog = loader.item
            keysSpy.clear()
            logicSpy.clear()
            dialog.ask([{ url: "file:///a.gsprofile", file: "a.gsprofile", logic: ["logic.ts"] }])
            tryVerify(() => dialog.opened)
            const keys = findChild(dialog.footer, "alternative")
            const accept = findChild(dialog.footer, "accept")
            const reject = findChild(dialog.footer, "reject")
            verify(keys.visible)
            verify(!reject.visible)
            verify(keys.x > dialog.footer.width / 2)
            verify(keys.x + keys.width < accept.mapToItem(dialog.footer, 0, 0).x)
            mouseClick(keys)
            tryVerify(() => !dialog.visible)
            compare(keysSpy.count, 1)
            compare(keysSpy.signalArguments[0][0], ["file:///a.gsprofile"])
            compare(logicSpy.count, 0)

            dialog.ask([{ url: "file:///a.gsprofile", file: "a.gsprofile", logic: ["logic.ts"] }])
            tryVerify(() => dialog.opened)
            keyClick(Qt.Key_Escape)
            tryVerify(() => !dialog.visible)
            compare(keysSpy.count, 1)
            compare(logicSpy.count, 0)
        }
    }
}
