pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: materials

    required property VisionWorkbench bench
    readonly property var items: materials.bench.requestItems
    property int menuIndex: -1

    function iconOf(kind: string): string {
        switch (kind) {
        case "template":
            return "image"
        case "region":
            return "region"
        case "point":
            return "point"
        }
        return "drop"
    }

    function kindText(kind: string): string {
        switch (kind) {
        case "template":
            return qsTr("Template")
        case "region":
            return qsTr("Region")
        case "point":
            return qsTr("Point")
        }
        return qsTr("Color")
    }

    function stateText(item: var): string {
        switch (item.state) {
        case "done":
            return item.resource === "" ? qsTr("Done") : qsTr("Done: %1").arg(item.resource)
        case "existing":
            return qsTr("Uses %1").arg(item.resource)
        case "skipped":
            return qsTr("Skipped")
        }
        return item.current === true ? qsTr("Now") : ""
    }

    function stateTone(item: var): color {
        switch (item.state) {
        case "done":
            return Theme.colors.successText
        case "existing":
            return Theme.colors.accentText
        case "skipped":
            return Theme.colors.textTertiary
        }
        return Theme.colors.accentText
    }

    Item {
        id: head

        width: parent.width
        height: Theme.space.md + Theme.type.head.lineHeight + Theme.space.xxs + Theme.type.cap.lineHeight + Theme.space.sm

        Text {
            id: title

            objectName: "materialsTitle"
            x: Theme.space.md + Theme.space.xxs
            y: Theme.space.md
            width: parent.width - 2 * x
            textFormat: Text.PlainText
            text: qsTr("An AI is asking you for materials")
            elide: Text.ElideRight
            color: Theme.colors.textPrimary
            font: Theme.type.head.font
        }

        Text {
            objectName: "materialsProgress"
            x: title.x
            y: title.y + title.height + Theme.space.xxs
            width: title.width
            textFormat: Text.PlainText
            text: qsTr("%1 of %2 answered").arg(materials.bench.requestDoneCount).arg(materials.items.length)
            elide: Text.ElideRight
            color: Theme.colors.textTertiary
            font: Theme.type.cap.font
        }
    }

    Button {
        id: give

        objectName: "materialsGive"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Theme.space.lg
        tone: "primary"
        iconName: "sparkles"
        text: qsTr("Give to AI")
        enabled: materials.bench.requestAnswered
        toolTip: materials.bench.requestAnswered
                 ? qsTr("Saves these into the AI's draft of the profile and answers it")
                 : qsTr("Answer, skip or choose an existing resource for every item first")
        onClicked: materials.bench.giveRequest()
    }

    ListView {
        id: rows

        objectName: "materialsList"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: head.bottom
        anchors.bottom: give.top
        anchors.leftMargin: Theme.space.sm
        anchors.rightMargin: Theme.space.sm
        anchors.bottomMargin: Theme.space.md
        clip: true
        spacing: Theme.space.xxs
        boundsBehavior: Flickable.StopAtBounds
        model: materials.items

        T.ScrollBar.vertical: ScrollBar {}

        delegate: Rectangle {
            id: row

            required property int index
            required property var modelData

            readonly property bool pending: row.modelData.state === "pending"
            readonly property bool current: row.modelData.current === true
            readonly property var existing: row.modelData.existing ?? []

            objectName: "materialRow"
            width: ListView.view.width
            height: content.implicitHeight + 2 * (Theme.space.md - Theme.space.xxs)
            radius: Theme.radius.resource
            color: row.current ? Theme.colors.stateSelected : rowHover.hovered && row.pending ? Theme.colors.stateHover : "transparent"

            HoverHandler {
                id: rowHover
            }

            MouseArea {
                objectName: "materialRowPick"
                anchors.fill: parent
                enabled: row.pending
                onClicked: materials.bench.chooseRequest(row.index)
            }

            Rectangle {
                id: swatch

                x: Theme.space.md - Theme.space.xxs
                y: Theme.space.md - Theme.space.xxs
                width: Theme.size.visionSwatch
                height: Theme.size.visionSwatch
                radius: Theme.radius.swatch
                color: Theme.glass.chip
                border.width: Theme.size.stroke
                border.color: row.current ? Theme.colors.accent : Theme.colors.strokeDefault

                Icon {
                    anchors.centerIn: parent
                    name: materials.iconOf(row.modelData.kind)
                    color: row.current ? Theme.colors.accentText : Theme.colors.textSecondary
                }
            }

            Column {
                id: content

                anchors.left: swatch.right
                anchors.leftMargin: Theme.space.md - Theme.space.xxs
                anchors.right: parent.right
                anchors.rightMargin: Theme.space.md - Theme.space.xxs
                y: Theme.space.md - Theme.space.xxs
                spacing: Theme.space.xxs

                Text {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: row.modelData.name
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font: Theme.type.smallMedium.font
                }

                Text {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: {
                        const state = materials.stateText(row.modelData)
                        const kind = materials.kindText(row.modelData.kind)
                        return state === "" ? kind : qsTr("%1 · %2").arg(kind).arg(state)
                    }
                    elide: Text.ElideRight
                    color: materials.stateTone(row.modelData)
                    font: Theme.type.cap.font
                }

                Text {
                    width: parent.width
                    visible: (row.modelData.note ?? "") !== ""
                    wrapMode: Text.Wrap
                    maximumLineCount: 3
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    text: row.modelData.note ?? ""
                    color: Theme.colors.textSecondary
                    font: Theme.type.cap.font
                }

                Row {
                    visible: row.pending
                    topPadding: Theme.space.xs
                    spacing: Theme.space.xs

                    Button {
                        objectName: "materialSkip"
                        tiny: true
                        text: qsTr("Skip")
                        Accessible.name: qsTr("Skip %1").arg(row.modelData.name)
                        onClicked: materials.bench.skipRequest(row.index)
                    }

                    Button {
                        objectName: "materialUseExisting"
                        tiny: true
                        visible: row.existing.length > 0
                        text: qsTr("Use existing…")
                        Accessible.name: qsTr("Use an existing resource for %1").arg(row.modelData.name)
                        onClicked: {
                            materials.menuIndex = row.index
                            const spot = row.mapToItem(materials, 0, row.height)
                            existingMenu.x = spot.x
                            existingMenu.y = spot.y
                            existingMenu.open()
                        }
                    }
                }
            }
        }
    }

    Text {
        objectName: "materialsEmpty"
        x: Theme.space.lg
        y: head.height + Theme.space.xxs
        width: parent.width - 2 * Theme.space.lg
        visible: materials.items.length === 0
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        text: qsTr("The list is empty")
        color: Theme.colors.textSecondary
        font: Theme.type.small.font
    }

    Menu {
        id: existingMenu

        objectName: "materialsExisting"
        parent: materials

        Instantiator {
            model: materials.menuIndex >= 0 && materials.menuIndex < materials.items.length
                   ? (materials.items[materials.menuIndex].existing ?? []) : []

            delegate: MenuItem {
                id: existingItem

                required property string modelData

                text: existingItem.modelData
                onTriggered: materials.bench.useExistingRequest(materials.menuIndex, existingItem.modelData)
            }

            onObjectAdded: (index, object) => existingMenu.insertItem(index, object as Item)
            onObjectRemoved: (index, object) => existingMenu.removeItem(object as Item)
        }
    }
}
