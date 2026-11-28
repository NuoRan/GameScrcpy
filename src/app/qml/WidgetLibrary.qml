pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

T.Popup {
    id: library

    readonly property PopupFollower follower: PopupFollower {
        target: library
        dismissible: true
        pressOutside: PopupFollower.Closes
    }

    focus: true
    modal: !library.follower.passesInput
    dim: false
    closePolicy: T.Popup.CloseOnEscape

    property var catalog: []
    property var groups: []
    property var chosen: []
    property var tucked: []
    property var fixedKeys: []
    property bool pinned: false
    property string capsuleMode: "auto"
    property string dragged
    readonly property real tileWidth: (library.availableWidth - (Theme.size.widgetColumns - 1) * Theme.space.sm)
                                      / Theme.size.widgetColumns
    property real most: T.Overlay.overlay ? T.Overlay.overlay.height - 2 * Theme.space.xxl : 0
    readonly property var capsuleModes: ["auto", "always", "hidden"]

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

    function textOf(key: string): string {
        const entry = library.entryOf(key)
        return entry !== null ? entry.text : key
    }

    function iconOf(key: string): string {
        const entry = library.entryOf(key)
        return entry !== null ? entry.icon : ""
    }

    objectName: "widgetLibrary"
    implicitWidth: Theme.size.widgetLibrary
    implicitHeight: Math.min(implicitContentHeight + topPadding + bottomPadding,
                             library.most > 0 ? library.most : implicitContentHeight + topPadding + bottomPadding)
    topPadding: Theme.space.lg
    bottomPadding: Theme.space.md + Theme.space.xxs
    leftPadding: Theme.size.widgetLibraryPadding
    rightPadding: Theme.size.widgetLibraryPadding
    transformOrigin: Item.TopLeft
    onClosed: search.clear()

    enter: Transition {
        ParallelAnimation {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.motion.snappy
            }
            NumberAnimation {
                property: "scale"
                from: Theme.motion.dialogScale
                to: 1
                duration: Theme.motion.bouncy
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.spring
            }
        }
    }

    exit: Transition {
        ParallelAnimation {
            NumberAnimation {
                property: "opacity"
                to: 0
                duration: Theme.motion.fast
            }
            NumberAnimation {
                property: "scale"
                to: Theme.motion.dialogScale
                duration: Theme.motion.fast
            }
        }
    }

    background: PopupSurface {
        radius: Theme.radius.lg
    }

    contentItem: Item {
        implicitHeight: body.implicitHeight + foot.implicitHeight

        Flickable {
            objectName: "widgetLibraryBody"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: foot.top
            contentWidth: width
            contentHeight: body.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height && library.dragged === ""
            clip: true

            T.ScrollBar.vertical: ScrollBar {}

            Column {
                id: body

                width: parent.width

                Column {
                    objectName: "tuckedWidgets"
                    width: parent.width
                    visible: library.tucked.length > 0
                    bottomPadding: Theme.space.md + Theme.space.xxs
                    spacing: Theme.space.sm + Theme.space.xxs

                    Text {
                        textFormat: Text.PlainText
                        text: qsTr("Tucked away")
                        color: Theme.colors.textPrimary
                        font: Theme.type.head.font
                    }

                    Flow {
                        width: parent.width
                        spacing: Theme.space.xs + Theme.space.xxs

                        Repeater {
                            model: library.tucked

                            delegate: WidgetChip {
                                required property string modelData

                                objectName: "tuckedWidget"
                                key: modelData
                                onClicked: {
                                    library.close()
                                    library.runWanted(modelData)
                                }
                            }
                        }
                    }
                }

                Text {
                    textFormat: Text.PlainText
                    text: qsTr("Widgets on the capsule")
                    color: Theme.colors.textPrimary
                    font: Theme.type.head.font
                }

                Item {
                    width: parent.width
                    height: Theme.space.sm + Theme.space.xxs
                }

                Flow {
                    id: chips

                    objectName: "chosenWidgets"
                    width: parent.width
                    spacing: Theme.space.xs + Theme.space.xxs

                    Repeater {
                        model: library.chosen

                        delegate: WidgetChip {
                            id: chip

                            required property string modelData
                            required property int index

                            objectName: "chosenWidget"
                            key: modelData
                            movable: true
                            removable: !library.fixedKeys.includes(modelData)
                            target: drop.containsDrag
                            opacity: library.dragged === modelData ? Theme.disabledOpacity : 1
                            onRemoveWanted: library.removeWanted(chip.modelData)
                            onDragStarted: {
                                const at = chip.mapToItem(ghost.parent, 0, 0)
                                ghost.x = at.x
                                ghost.y = at.y
                                ghost.key = chip.modelData
                                library.dragged = chip.modelData
                            }
                            onDragFinished: {
                                ghost.Drag.drop()
                                library.dragged = ""
                            }
                            dragTarget: ghost

                            DropArea {
                                id: drop

                                anchors.fill: parent
                                keys: ["gs-widget"]
                                onDropped: drop => {
                                    drop.accept()
                                    library.moveWanted(library.dragged, chip.index)
                                }
                            }
                        }
                    }
                }

                Item {
                    width: parent.width
                    height: Theme.space.md + Theme.space.xxs
                }

                Item {
                    width: parent.width
                    height: search.height

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("All widgets")
                        color: Theme.colors.textPrimary
                        font: Theme.type.head.font
                    }

                    SearchField {
                        id: search

                        objectName: "widgetSearch"
                        anchors.right: parent.right
                        width: Theme.size.widgetSearch
                        dense: true
                        placeholderText: qsTr("Search widgets")
                    }
                }

                Repeater {
                    model: library.groups

                    delegate: Column {
                        id: group

                        required property var modelData
                        readonly property var members: library.catalog.filter(entry => entry.group === group.modelData.key
                            && !library.chosen.includes(entry.key)
                            && (search.text === "" || entry.text.toLowerCase().includes(search.text.toLowerCase())))

                        width: parent.width
                        visible: group.members.length > 0
                        topPadding: Theme.space.md
                        spacing: Theme.space.xs + Theme.space.xxs

                        Text {
                            textFormat: Text.PlainText
                            text: group.modelData.text
                            color: Theme.colors.textTertiary
                            font: Theme.type.micro.font
                        }

                        Grid {
                            width: parent.width
                            columns: Theme.size.widgetColumns
                            spacing: Theme.space.sm

                            Repeater {
                                model: group.members

                                delegate: T.AbstractButton {
                                    id: tile

                                    required property var modelData

                                    objectName: "widgetTile"
                                    width: library.tileWidth
                                    implicitHeight: Theme.size.widgetTile
                                    hoverEnabled: true
                                    focusPolicy: Qt.StrongFocus
                                    text: modelData.text
                                    Accessible.name: qsTr("Add %1").arg(modelData.text)
                                    onClicked: library.addWanted(modelData.key)

                                    contentItem: Item {
                                        Column {
                                            anchors.centerIn: parent
                                            width: parent.width
                                            spacing: Theme.space.xs + Theme.size.stroke

                                            Icon {
                                                anchors.horizontalCenter: parent.horizontalCenter
                                                name: tile.modelData.icon
                                                size: Theme.size.iconToolLabel
                                                color: Theme.colors.textPrimary
                                            }

                                            Text {
                                                width: parent.width
                                                horizontalAlignment: Text.AlignHCenter
                                                textFormat: Text.PlainText
                                                text: tile.modelData.text
                                                elide: Text.ElideRight
                                                color: Theme.colors.textSecondary
                                                font: Theme.type.tiny.font
                                            }
                                        }
                                    }

                                    background: Rectangle {
                                        id: tileFace

                                        radius: Theme.radius.lg
                                        color: tile.hovered ? Theme.glass.cardHover : Theme.glass.card

                                        Shadows {
                                            z: -1
                                            anchors.fill: parent
                                            radius: tileFace.radius
                                            specs: Theme.glass.cardShadow
                                        }

                                        StateLayer {
                                            anchors.fill: parent
                                            radius: tileFace.radius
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
            }

            Rectangle {
                id: ghost

                property string key

                visible: library.dragged !== ""
                width: ghostRow.implicitWidth + Theme.size.widgetChipLead + Theme.size.widgetChipTail
                height: Theme.size.widgetChip
                radius: height / 2
                rotation: Theme.size.dragTilt
                color: Theme.glass.thick
                border.width: Theme.size.strokeBold
                border.color: Theme.colors.accent
                Drag.active: library.dragged !== ""
                Drag.keys: ["gs-widget"]
                Drag.hotSpot.x: width / 2
                Drag.hotSpot.y: height / 2

                Shadows {
                    z: -1
                    anchors.fill: parent
                    radius: ghost.radius
                    specs: Theme.glass.floatShadow
                }

                Row {
                    id: ghostRow

                    x: Theme.size.widgetChipLead
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.space.xs + Theme.space.xxs

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: library.iconOf(ghost.key)
                        size: Theme.size.widgetChipIcon
                        color: Theme.colors.accentText
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: library.textOf(ghost.key)
                        color: Theme.colors.textPrimary
                        font: Theme.type.cap.font
                    }
                }
            }
        }

        Column {
            id: foot

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom

            Item {
                width: parent.width
                height: Theme.space.md + Theme.space.xxs + Theme.size.stroke + Theme.space.sm + Theme.space.xxs

                Rectangle {
                    x: -library.leftPadding
                    y: Theme.space.md + Theme.space.xxs
                    width: library.width
                    height: Theme.size.stroke
                    color: Theme.glass.divider
                }
            }

            Item {
                width: parent.width
                height: Math.max(footRow.implicitHeight, footEnd.implicitHeight)

                Row {
                    id: footRow

                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.space.md + Theme.space.xxs

                    Switch {
                        objectName: "pinToolbar"
                        anchors.verticalCenter: parent.verticalCenter
                        text: qsTr("Pin the toolbar")
                        checked: library.pinned
                        onToggled: on => library.pinWanted(on)
                    }

                    Row {
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Theme.space.sm

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: qsTr("Status capsule")
                            color: Theme.colors.textSecondary
                            font: Theme.type.cap.font
                        }

                        SegmentedControl {
                            objectName: "capsuleMode"
                            anchors.verticalCenter: parent.verticalCenter
                            small: true
                            model: [qsTr("Automatic"), qsTr("Always shown"), qsTr("Hidden")]
                            currentIndex: library.capsuleModes.indexOf(library.capsuleMode)
                            Accessible.name: qsTr("Status capsule")
                            onActivated: index => library.capsuleWanted(library.capsuleModes[index])
                        }
                    }
                }

                Row {
                    id: footEnd

                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.space.xxs

                    Button {
                        objectName: "moreActions"
                        small: true
                        tone: "ghost"
                        iconName: "dots"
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
                        iconName: "reset"
                        text: qsTr("Restore default")
                        onClicked: library.resetWanted()
                    }
                }
            }
        }
    }

    component WidgetChip: T.AbstractButton {
        id: chipButton

        property string key
        property bool movable: false
        property bool removable: false
        property bool target: false
        property Item dragTarget: null

        signal removeWanted()
        signal dragStarted()
        signal dragFinished()

        implicitWidth: chipRow.implicitWidth + Theme.size.widgetChipLead + Theme.size.widgetChipTail
        implicitHeight: Theme.size.widgetChip
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        text: library.textOf(key)
        Accessible.role: movable ? Accessible.ListItem : Accessible.Button
        Accessible.name: text

        background: Rectangle {
            id: chipFace

            radius: height / 2
            color: chipButton.target ? Theme.colors.accentSubtle
                                     : chipButton.hovered && !chipButton.movable ? Theme.glass.cardHover : Theme.glass.card
            border.width: chipButton.target ? Theme.size.strokeBold : 0
            border.color: Theme.colors.accentLine

            Shadows {
                z: -1
                anchors.fill: parent
                radius: chipFace.radius
                specs: Theme.glass.cardShadow
            }

            FocusRing {
                visible: chipButton.visualFocus
                baseRadius: chipFace.radius
            }
        }

        contentItem: Item {
            Row {
                id: chipRow

                x: Theme.size.widgetChipLead
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.xs + Theme.space.xxs

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: chipButton.movable
                    name: "grip"
                    size: Theme.size.widgetChipIcon
                    color: Theme.colors.textDisabled

                    DragHandler {
                        enabled: chipButton.movable && chipButton.dragTarget !== null
                        target: chipButton.dragTarget
                        onActiveChanged: {
                            if (active)
                                chipButton.dragStarted()
                            else
                                chipButton.dragFinished()
                        }
                    }
                }

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: library.iconOf(chipButton.key)
                    size: Theme.size.widgetChipIcon
                    color: Theme.colors.textPrimary
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: chipButton.text
                    color: Theme.colors.textPrimary
                    font: Theme.type.cap.font
                }

                Button {
                    objectName: "removeWidget"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: chipButton.removable
                    width: Theme.size.widgetChipRemove
                    height: Theme.size.widgetChipRemove
                    tiny: true
                    tone: "ghost"
                    iconName: "x"
                    description: qsTr("Take %1 off").arg(chipButton.text)
                    onClicked: chipButton.removeWanted()
                }
            }
        }
    }
}
