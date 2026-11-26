pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls

T.Popup {
    id: library

    property var catalog: []
    property var groups: []
    property var chosen: []
    property var tucked: []
    property var fixedKeys: []
    property bool pinned: false
    property string capsuleMode: "auto"
    property string dragged
    readonly property real tileWidth: (library.availableWidth - 6 * Theme.space.sm) / 7
    readonly property real most: T.Overlay.overlay ? T.Overlay.overlay.height - 2 * Theme.space.xxl : 0

    signal addWanted(string key)
    signal removeWanted(string key)
    signal moveWanted(string key, int to)
    signal resetWanted()
    signal pinWanted(bool on)
    signal capsuleWanted(string mode)
    signal runWanted(string key)
    signal moreWanted()

    function entryOf(key: string): var {
        return library.catalog.find(entry => entry.key === key) ?? null
    }

    objectName: "widgetLibrary"
    implicitWidth: Theme.size.sheetWidth
    implicitHeight: Math.min(implicitContentHeight + topPadding + bottomPadding,
                             library.most > 0 ? library.most : implicitContentHeight + topPadding + bottomPadding)
    padding: Theme.space.lg
    transformOrigin: Item.TopRight
    onClosed: search.clear()

    enter: Transition {
        ParallelAnimation {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.reducedMotion ? 0 : Theme.motion.snappy
            }
            NumberAnimation {
                property: "scale"
                from: Theme.motion.dialogScale
                to: 1
                duration: Theme.reducedMotion ? 0 : Theme.motion.bouncy
                easing.type: Easing.OutBack
                easing.overshoot: Theme.motion.overshoot
            }
        }
    }

    exit: Transition {
        ParallelAnimation {
            NumberAnimation {
                property: "opacity"
                to: 0
                duration: Theme.reducedMotion ? 0 : Theme.motion.fast
            }
            NumberAnimation {
                property: "scale"
                to: Theme.motion.dialogScale
                duration: Theme.reducedMotion ? 0 : Theme.motion.fast
            }
        }
    }

    background: PopupSurface {
        radius: Theme.radius.xl
    }

    contentItem: Flickable {
        implicitHeight: body.implicitHeight
        contentWidth: width
        contentHeight: body.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentHeight > height && library.dragged === ""
        clip: true

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: body

            width: parent.width - Theme.space.md
            spacing: Theme.space.md

            Row {
                spacing: Theme.space.sm

                Text {
                    id: chosenTitle

                    textFormat: Text.PlainText
                    text: qsTr("Widgets on the toolbar")
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.label.size
                    font.weight: Font.DemiBold
                }

                Text {
                    anchors.baseline: chosenTitle.baseline
                    textFormat: Text.PlainText
                    text: qsTr("Drag to reorder · × takes one off")
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                }
            }

            Flow {
                id: chips

                objectName: "chosenWidgets"
                width: parent.width
                spacing: Theme.space.xs

                Repeater {
                    model: library.chosen

                    delegate: Rectangle {
                        id: chip

                        required property string modelData
                        required property int index
                        readonly property var entry: library.entryOf(modelData)
                        readonly property bool fixed: library.fixedKeys.includes(modelData)

                        objectName: "chosenWidget"
                        width: chipRow.implicitWidth + 2 * Theme.space.sm
                        height: Theme.size.controlSmall
                        radius: height / 2
                        opacity: library.dragged === modelData ? Theme.disabledOpacity : 1
                        color: drop.containsDrag ? Theme.colors.accentSubtle : Theme.colors.bgRaised
                        border.width: Theme.size.stroke
                        border.color: library.tucked.includes(modelData) ? Theme.colors.strokeSubtle
                                      : drop.containsDrag ? Theme.colors.accent : Theme.colors.strokeDefault
                        Accessible.role: Accessible.ListItem
                        Accessible.name: chip.entry !== null ? chip.entry.text : chip.modelData

                        DropArea {
                            id: drop

                            anchors.fill: parent
                            keys: ["gs-widget"]
                            onDropped: drop => {
                                drop.accept()
                                library.moveWanted(library.dragged, chip.index)
                            }
                        }

                        Row {
                            id: chipRow

                            anchors.centerIn: parent
                            spacing: Theme.space.xs

                            Icon {
                                anchors.verticalCenter: parent.verticalCenter
                                name: "grip"
                                size: Theme.size.iconSmall
                                color: Theme.colors.textTertiary

                                DragHandler {
                                    id: grab

                                    target: ghost
                                    onActiveChanged: {
                                        if (active) {
                                            const at = chip.mapToItem(ghost.parent, 0, 0)
                                            ghost.x = at.x
                                            ghost.y = at.y
                                            ghost.text = chip.entry !== null ? chip.entry.text : chip.modelData
                                            ghost.iconName = chip.entry !== null ? chip.entry.icon : ""
                                            library.dragged = chip.modelData
                                        } else {
                                            ghost.Drag.drop()
                                            library.dragged = ""
                                        }
                                    }
                                }
                            }

                            Icon {
                                anchors.verticalCenter: parent.verticalCenter
                                name: chip.entry !== null ? chip.entry.icon : ""
                                size: Theme.size.iconSmall
                                color: Theme.colors.textSecondary
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                textFormat: Text.PlainText
                                text: chip.entry !== null ? chip.entry.text : chip.modelData
                                color: Theme.colors.textPrimary
                                font.pixelSize: Theme.type.caption.size
                            }

                            T.AbstractButton {
                                id: removeChip

                                objectName: "removeWidget"
                                anchors.verticalCenter: parent.verticalCenter
                                visible: !chip.fixed
                                width: Theme.size.iconSmall + Theme.space.xs
                                height: width
                                hoverEnabled: true
                                Accessible.name: qsTr("Take %1 off").arg(chip.entry !== null ? chip.entry.text : chip.modelData)
                                onClicked: library.removeWanted(chip.modelData)

                                contentItem: Icon {
                                    name: "x"
                                    size: Theme.size.iconSmall
                                    color: removeChip.hovered ? Theme.colors.textPrimary : Theme.colors.textTertiary
                                }

                                background: StateLayer {
                                    radius: width / 2
                                    hovered: removeChip.hovered
                                    pressed: removeChip.down
                                }
                            }
                        }
                    }
                }
            }

            Column {
                width: parent.width
                visible: library.tucked.length > 0
                spacing: Theme.space.xs

                Text {
                    textFormat: Text.PlainText
                    text: qsTr("Tucked away because the window is narrow")
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                }

                Flow {
                    objectName: "tuckedWidgets"
                    width: parent.width
                    spacing: Theme.space.xs

                    Repeater {
                        model: library.tucked

                        delegate: Button {
                            required property string modelData
                            readonly property var entry: library.entryOf(modelData)

                            small: true
                            iconName: entry !== null ? entry.icon : ""
                            text: entry !== null ? entry.text : modelData
                            onClicked: {
                                library.close()
                                library.runWanted(modelData)
                            }
                        }
                    }
                }
            }

            Item {
                width: parent.width
                height: search.implicitHeight

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("All widgets")
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.label.size
                    font.weight: Font.DemiBold
                }

                SearchField {
                    id: search

                    objectName: "widgetSearch"
                    anchors.right: parent.right
                    width: Theme.size.fieldWidth
                    placeholderText: qsTr("Search widgets")
                }
            }

            Repeater {
                model: library.groups

                delegate: Column {
                    id: group

                    required property var modelData
                    readonly property var members: library.catalog.filter(entry => entry.group === group.modelData.key
                        && (search.text === "" || entry.text.toLowerCase().includes(search.text.toLowerCase())))

                    width: parent.width
                    visible: group.members.length > 0
                    spacing: Theme.space.xs

                    Text {
                        textFormat: Text.PlainText
                        text: group.modelData.text
                        color: Theme.colors.textTertiary
                        font.pixelSize: Theme.type.caption.size
                    }

                    Flow {
                        width: parent.width
                        spacing: Theme.space.sm

                        Repeater {
                            model: group.members

                            delegate: T.AbstractButton {
                                id: tile

                                required property var modelData
                                readonly property bool onToolbar: library.chosen.includes(modelData.key)

                                objectName: "widgetTile"
                                width: library.tileWidth
                                implicitHeight: Theme.size.componentTile
                                hoverEnabled: true
                                focusPolicy: Qt.StrongFocus
                                enabled: !tile.onToolbar
                                Accessible.name: tile.onToolbar ? qsTr("%1 (on the toolbar)").arg(modelData.text)
                                                                : qsTr("Add %1").arg(modelData.text)
                                onClicked: library.addWanted(modelData.key)

                                contentItem: Column {
                                    spacing: Theme.space.xxs
                                    topPadding: Theme.space.sm

                                    Icon {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        name: tile.modelData.icon
                                        size: Theme.size.icon
                                        color: tile.onToolbar ? Theme.colors.accentText : Theme.colors.textSecondary
                                    }

                                    Text {
                                        width: parent.width
                                        horizontalAlignment: Text.AlignHCenter
                                        textFormat: Text.PlainText
                                        text: tile.modelData.text
                                        color: Theme.colors.textPrimary
                                        font.pixelSize: Theme.type.micro.size
                                        elide: Text.ElideRight
                                    }
                                }

                                background: Rectangle {
                                    id: tileFace

                                    radius: Theme.radius.md
                                    color: Theme.colors.bgRaised
                                    border.width: Theme.size.stroke
                                    border.color: tile.onToolbar ? Theme.colors.accentLine : Theme.colors.strokeSubtle

                                    StateLayer {
                                        anchors.fill: parent
                                        radius: tileFace.radius
                                        hovered: tile.hovered
                                        pressed: tile.down
                                    }

                                    FocusRing {
                                        visible: tile.visualFocus
                                        baseRadius: tileFace.radius
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Rectangle {
                width: parent.width
                height: Theme.size.stroke
                color: Theme.colors.strokeSubtle
            }

            Item {
                width: parent.width
                height: footRow.implicitHeight

                Row {
                    id: footRow

                    spacing: Theme.space.md

                    Switch {
                        objectName: "pinToolbar"
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Pin the toolbar")
                        checked: library.pinned
                        onToggled: on => library.pinWanted(on)
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("Status capsule")
                        color: Theme.colors.textSecondary
                        font.pixelSize: Theme.type.caption.size
                    }

                    SegmentedControl {
                        objectName: "capsuleMode"
                        anchors.verticalCenter: parent.verticalCenter
                        model: [qsTr("Automatic"), qsTr("Always shown"), qsTr("Hidden")]
                        currentIndex: ["auto", "always", "hidden"].indexOf(library.capsuleMode)
                        Accessible.name: qsTr("Status capsule")
                        onActivated: index => library.capsuleWanted(["auto", "always", "hidden"][index])
                    }
                }

                Row {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.space.xxs

                    Button {
                        objectName: "moreActions"
                        small: true
                        tone: "ghost"
                        iconName: "ellipsis"
                        text: qsTr("More…")
                        onClicked: {
                            library.close()
                            library.moreWanted()
                        }
                    }

                    Button {
                        objectName: "resetWidgets"
                        small: true
                        tone: "ghost"
                        iconName: "rotate-ccw"
                        text: qsTr("Restore default")
                        onClicked: library.resetWanted()
                    }
                }
            }
        }

        Rectangle {
            id: ghost

            property string text
            property string iconName

            visible: library.dragged !== ""
            width: ghostRow.implicitWidth + 2 * Theme.space.sm
            height: Theme.size.controlSmall
            radius: height / 2
            color: Theme.glass.thick
            border.width: Theme.size.stroke
            border.color: Theme.colors.accent
            Drag.active: library.dragged !== ""
            Drag.keys: ["gs-widget"]
            Drag.hotSpot.x: width / 2
            Drag.hotSpot.y: height / 2

            Row {
                id: ghostRow

                anchors.centerIn: parent
                spacing: Theme.space.xs

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: ghost.iconName
                    size: Theme.size.iconSmall
                    color: Theme.colors.accentText
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: ghost.text
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.caption.size
                }
            }
        }
    }
}
