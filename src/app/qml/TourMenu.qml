pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls

Menu {
    id: tourMenu

    objectName: "tourMenu"

    signal chosen(string key)

    property var extensionTours: []
    property var chapters: []
    property var seen: ({})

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
        for (let i = 0; i < tourMenu.chapters.length; ++i) {
            const chapter = tourMenu.chapters[i]
            list.push({ key: chapter.key, name: qsTr("The tour · %1").arg(chapter.name) })
        }
        for (let i = 0; i < tourMenu.builtIn.length; ++i)
            list.push(tourMenu.builtIn[i])
        for (let i = 0; i < tourMenu.extensionTours.length; ++i) {
            const tour = tourMenu.extensionTours[i]
            list.push({ key: tour.key, name: tour.title, note: tour.extensionName })
        }
        return list
    }

    function openAt(parentItem: Item) {
        if (parentItem !== null) {
            tourMenu.x = parentItem.width + Theme.space.xs
            tourMenu.y = parentItem.height - tourMenu.height
        }
        tourMenu.open()
    }

    Instantiator {
        model: tourMenu.entries

        delegate: MenuItem {
            required property var modelData

            objectName: "tour-" + modelData.key.replace(/:/g, "-")
            text: modelData.name
            description: modelData.note ?? ""
            choice: true
            chosen: tourMenu.seen[modelData.key] === true

            onTriggered: {
                tourMenu.close()
                tourMenu.chosen(modelData.key)
            }
        }

        onObjectAdded: (index, object) => tourMenu.insertItem(index, object as Item)
        onObjectRemoved: (index, object) => tourMenu.removeItem(object as Item)
    }
}
