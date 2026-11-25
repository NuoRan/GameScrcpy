pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

Item {
    id: tree

    property var files: []
    property string current: ""

    readonly property var groups: {
        const wanted = [
            { key: "global", title: qsTr("Global"), note: qsTr("Shared") },
            { key: "key", title: qsTr("Keys"), note: qsTr("One file per key") },
            { key: "library", title: qsTr("Function library"), note: "" },
            { key: "interface", title: qsTr("Interfaces"), note: "" },
            { key: "unfiled", title: qsTr("Unfiled"), note: "" }
        ]
        const made = []
        for (const group of wanted) {
            const items = []
            for (const file of tree.files ?? []) {
                if (groupKeyOf(file) !== group.key)
                    continue
                items.push(file)
            }
            if (items.length === 0)
                continue
            made.push({ key: group.key, title: group.title, note: group.note, items: items })
        }
        return made
    }

    signal fileChosen(string file)
    signal restoreRequested(string file)
    signal locateRequested()

    objectName: "bpFileTree"
    Accessible.role: Accessible.Tree
    Accessible.name: qsTr("Files")

    function groupKeyOf(file: var): string {
        switch (String(file.role ?? "")) {
        case "start":
        case "variables":
            return "global"
        case "key":
            return "key"
        case "library":
            return "library"
        case "interface":
            return "interface"
        default:
            return "unfiled"
        }
    }

    function shapeName(file: var): string {
        const shape = String(file.shape ?? "")
        if (String(file.role ?? "") === "key" && shape !== "")
            return shape
        switch (String(file.role ?? "")) {
        case "key":
            return qsTr("Key")
        case "start":
            return qsTr("Event")
        case "variables":
            return qsTr("Variables")
        case "library":
            return qsTr("Function")
        case "interface":
            return qsTr("Interface")
        default:
            return qsTr("File")
        }
    }

    function changed(file: var): bool {
        return String(file.role ?? "") === "key" && file.default === false
    }

    readonly property var restoreFile: restoreMenu.file

    Menu {
        id: restoreMenu

        objectName: "bpFileActions"
        parent: T.Overlay.overlay

        property string file: ""
        property bool changed: false

        MenuItem {
            objectName: "bpFileRestore"
            iconName: "rotate-ccw"
            text: qsTr("Restore Default Logic")
            enabled: restoreMenu.changed
            onTriggered: tree.restoreRequested(restoreMenu.file)
        }
    }

    Flickable {
        id: scroller

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: locateButton.top
        contentHeight: column.implicitHeight + 2 * Theme.space.sm
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: column

            x: Theme.space.sm
            y: Theme.space.xs
            width: scroller.width - 2 * x
            spacing: Theme.space.xxs

            Repeater {
                model: tree.groups

                delegate: Column {
                    id: group

                    required property var modelData

                    width: column.width

                    Item {
                        objectName: "bpFileGroup_" + group.modelData.key
                        width: parent.width
                        height: Theme.size.bpSection

                        Text {
                            x: Theme.space.xs
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: Theme.space.xs
                            textFormat: Text.PlainText
                            text: group.modelData.title
                            color: Theme.colors.textTertiary
                            font.pixelSize: Theme.type.micro.size
                            font.weight: Theme.type.micro.weight
                        }

                        Text {
                            anchors.right: parent.right
                            anchors.rightMargin: Theme.space.sm
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: Theme.space.xs
                            visible: group.modelData.note !== ""
                            textFormat: Text.PlainText
                            text: group.modelData.note
                            color: Theme.colors.textDisabled
                            font.pixelSize: Theme.type.micro.size
                        }
                    }

                    Repeater {
                        model: group.modelData.items

                        delegate: Item {
                            id: row

                            required property var modelData
                            readonly property bool chosen: String(row.modelData.file ?? "") === tree.current

                            objectName: "bpFile_" + String(row.modelData.file ?? "")
                            width: group.width
                            height: Theme.size.bpItem

                            Accessible.role: Accessible.TreeItem
                            Accessible.name: String(row.modelData.title ?? "")
                            Accessible.selected: row.chosen

                            Rectangle {
                                anchors.fill: parent
                                radius: Theme.radius.sm
                                color: row.chosen ? Theme.colors.stateSelected
                                       : rowHover.hovered ? Theme.colors.stateHover : "transparent"
                            }

                            HoverHandler {
                                id: rowHover
                            }

                            TapHandler {
                                onTapped: tree.fileChosen(String(row.modelData.file ?? ""))
                            }

                            Row {
                                anchors.left: parent.left
                                anchors.leftMargin: Theme.space.xs
                                anchors.right: kind.left
                                anchors.rightMargin: Theme.space.xs
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: Theme.space.xs

                                Row {
                                    id: keys

                                    anchors.verticalCenter: parent.verticalCenter
                                    spacing: 2
                                    visible: (row.modelData.keys ?? []).length > 0

                                    Repeater {
                                        model: row.modelData.keys ?? []

                                        delegate: Rectangle {
                                            required property string modelData

                                            width: Math.max(Theme.size.keyHintTag, keyText.implicitWidth + 2 * Theme.space.xxs)
                                            height: Theme.size.keyHintTag
                                            radius: Theme.radius.xs
                                            color: Theme.colors.bgOverlay
                                            border.width: Theme.size.stroke
                                            border.color: Theme.colors.strokeSubtle

                                            Text {
                                                id: keyText

                                                anchors.centerIn: parent
                                                textFormat: Text.PlainText
                                                text: parent.modelData
                                                color: Theme.colors.textPrimary
                                                font.pixelSize: Theme.type.micro.size
                                                font.weight: Font.DemiBold
                                            }
                                        }
                                    }
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: Math.max(0, parent.width - keys.width - (keys.visible ? parent.spacing : 0))
                                    textFormat: Text.PlainText
                                    text: String(row.modelData.title ?? "")
                                    elide: Text.ElideRight
                                    color: row.chosen ? Theme.colors.textPrimary : Theme.colors.textSecondary
                                    font.pixelSize: Theme.type.caption.size
                                }
                            }

                            Text {
                                id: kind

                                anchors.right: dot.left
                                anchors.rightMargin: Theme.space.xs
                                anchors.verticalCenter: parent.verticalCenter
                                textFormat: Text.PlainText
                                text: tree.shapeName(row.modelData)
                                color: Theme.colors.textTertiary
                                font.pixelSize: Theme.type.micro.size
                            }

                            Rectangle {
                                id: dot

                                objectName: "bpFileDot_" + String(row.modelData.file ?? "")
                                anchors.right: rowMenu.visible ? rowMenu.left : parent.right
                                anchors.rightMargin: rowMenu.visible ? Theme.space.xxs : Theme.space.sm
                                anchors.verticalCenter: parent.verticalCenter
                                visible: tree.changed(row.modelData)
                                width: Theme.size.bpPin
                                height: width
                                radius: width / 2
                                color: Theme.colors.warning
                            }

                            Button {
                                id: rowMenu

                                objectName: "bpFileMenu_" + String(row.modelData.file ?? "")
                                anchors.right: parent.right
                                anchors.rightMargin: Theme.space.xxs
                                anchors.verticalCenter: parent.verticalCenter
                                visible: rowHover.hovered || row.chosen
                                small: true
                                tone: "ghost"
                                iconName: "ellipsis"
                                description: qsTr("File actions")
                                focusPolicy: Qt.NoFocus
                                onClicked: {
                                    restoreMenu.file = String(row.modelData.file ?? "")
                                    restoreMenu.changed = tree.changed(row.modelData)
                                    const at = rowMenu.mapToItem(tree, rowMenu.width - restoreMenu.implicitWidth,
                                                                 rowMenu.height)
                                    restoreMenu.popup(at.x, at.y)
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Menu {
        id: restoreMenu

        objectName: "bpFileActions"

        property string file: ""
        property bool changed: false

        MenuItem {
            objectName: "bpFileRestore"
            iconName: "rotate-ccw"
            text: qsTr("Restore Default Logic")
            enabled: restoreMenu.changed
            onTriggered: tree.restoreRequested(restoreMenu.file)
        }
    }

    Button {
        id: locateButton

        objectName: "bpLocateInKeymap"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Theme.space.xs
        small: true
        tone: "ghost"
        iconName: "crosshair"
        text: qsTr("Find in keymap")
        onClicked: tree.locateRequested()
    }
}