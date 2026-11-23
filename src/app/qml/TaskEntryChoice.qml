pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Item {
    id: entryChoice

    property var task: null
    property bool readOnly: false

    readonly property var entries: entryChoice.task !== null ? (entryChoice.task.entries ?? []) : []
    readonly property bool offered: entryChoice.entries.length > 1
    readonly property bool clash: entryChoice.task !== null && entryChoice.task.entryClash === true

    signal notify(string message, string tone)

    function shownIndex(): int {
        if (entryChoice.task === null)
            return -1
        if (entryChoice.task.entry === "task.gsbp")
            return 0
        return entryChoice.task.entry === "task.ts" ? 1 : -1
    }

    width: parent ? parent.width : implicitWidth
    height: entryChoice.offered ? column.implicitHeight : 0
    visible: entryChoice.offered

    Column {
        id: column

        width: parent.width
        spacing: Theme.space.xs

        Text {
            id: title

            objectName: "taskEntryTitle"
            textFormat: Text.PlainText
            text: qsTr("Entry")
            color: Theme.colors.textPrimary
            font.pixelSize: Theme.type.label.size
            font.weight: Font.Medium
        }

        SegmentedControl {
            id: segments

            objectName: "taskEntryChoice"
            width: Math.min(column.width, implicitWidth)
            enabled: !entryChoice.readOnly
            model: [qsTr("Blueprint"), qsTr("Code")]
            currentIndex: entryChoice.shownIndex()
            Accessible.name: title.text
            onActivated: index => {
                if (entryChoice.task === null)
                    return
                const wanted = index === 0 ? "task.gsbp" : "task.ts"
                if (!TaskLibrary.setEntry(entryChoice.task.id, wanted)) {
                    entryChoice.notify(qsTr("The entry could not be changed"), "bad")
                }
                segments.currentIndex = Qt.binding(() => entryChoice.shownIndex())
            }
        }

        Text {
            objectName: "taskEntryProblem"
            width: parent.width
            visible: entryChoice.clash
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: TaskLibrary.entryClashText()
            color: Theme.colors.warningText
            font.pixelSize: Theme.type.caption.size
        }
    }
}
