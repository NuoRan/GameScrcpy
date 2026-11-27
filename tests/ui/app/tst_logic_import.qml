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
    }
}
