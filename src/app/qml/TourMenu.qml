pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls

Menu {
    id: menu

    objectName: "tourMenu"

    signal chosen(string key)

    property var extensionTours: []
    property var chapters: []

    readonly property var builtIn: [
        { key: "devices", name: qsTr("Devices") },
        { key: "mirror", name: qsTr("The mirror window") },
        { key: "keymap", name: qsTr("The key mapping editor") },
        { key: "logic", name: qsTr("The logic view") },
        { key: "profiles", name: qsTr("Profiles") },
        { key: "tasks", name: qsTr("Tasks") },
        { key: "extensions", name: qsTr("Extensions") },
        { key: "settings", name: qsTr("Settings") },
        { key: "assistant", name: qsTr("The AI assistant") }
    ]

    readonly property var entries: {
        const list = [{ key: "setup", name: qsTr("Getting started") }]
        for (let i = 0; i < menu.chapters.length; ++i) {
            const chapter = menu.chapters[i]
            list.push({ key: chapter.key, name: qsTr("The tour · %1").arg(chapter.name) })
        }
        for (let i = 0; i < menu.builtIn.length; ++i)
            list.push(menu.builtIn[i])
        for (let i = 0; i < menu.extensionTours.length; ++i) {
            const tour = menu.extensionTours[i]
            list.push({ key: tour.key, name: tour.title, note: tour.extensionName })
        }
        return list
    }

    function openAt(parentItem: Item) {
        if (parentItem !== null) {
            menu.x = parentItem.width + Theme.space.xs
            menu.y = parentItem.height - menu.height
        }
        menu.open()
    }

    Instantiator {
        model: menu.entries

        delegate: MenuItem {
            required property var modelData

            objectName: "tour-" + modelData.key.replace(/:/g, "-")
            text: modelData.name
            description: modelData.note ?? ""

            onTriggered: {
                menu.close()
                menu.chosen(modelData.key)
            }
        }

        onObjectAdded: (index, object) => menu.insertItem(index, object as Item)
        onObjectRemoved: (index, object) => menu.removeItem(object as Item)
    }
}
