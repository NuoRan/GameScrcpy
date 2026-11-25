pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme

T.Control {
    id: control

    property var model: []
    property int currentIndex: 0
    property bool compact: false
    default property alias footer: footerItems.data
    readonly property var topEntries: control.model.map((entry, page) => ({ entry: entry, page: page }))
                                                   .filter(item => !(item.entry.bottom ?? false))
    readonly property var bottomEntries: control.model.map((entry, page) => ({ entry: entry, page: page }))
                                                      .filter(item => item.entry.bottom ?? false)
    readonly property Item currentItem: {
        for (const column of [topItems, bottomPages]) {
            const items = column.children
            for (let index = 0; index < items.length; ++index) {
                if (items[index].page === control.currentIndex)
                    return items[index]
            }
        }
        return null
    }

    signal activated(int index)

    function select(index: int) {
        const page = Math.max(0, Math.min(index, control.model.length - 1))
        if (page === currentIndex)
            return
        activated(page)
    }

    implicitWidth: compact ? Theme.size.navRailCompact : Theme.size.navRail
    implicitHeight: topItems.implicitHeight + bottomColumn.implicitHeight + topPadding + bottomPadding
    topPadding: Theme.space.xs + Theme.space.xxs
    bottomPadding: Theme.space.md
    focusPolicy: Qt.StrongFocus

    Accessible.role: Accessible.PageTabList

    Keys.onUpPressed: select(currentIndex - 1)
    Keys.onDownPressed: select(currentIndex + 1)

    component Entry: NavItem {
        required property var modelData
        readonly property int page: modelData.page
        readonly property var entry: modelData.entry

        objectName: "navItem" + page
        text: entry.text ?? ""
        iconName: entry.icon ?? ""
        badge: entry.badge ?? ""
        dot: entry.dot ?? false
        compact: control.compact
        current: page === control.currentIndex
        focusShown: current && control.visualFocus
        onClicked: control.select(page)
    }

    contentItem: Item {
        SoftShadow {
            visible: pill.visible
            anchors.fill: pill
            radius: pill.radius
            color: Theme.glass.pillNear.color
            blur: Theme.glass.pillNear.blur
            offset: Theme.glass.pillNear.offset
        }

        Rectangle {
            id: pill

            objectName: "navRailPill"
            readonly property Item target: control.currentItem
            readonly property bool low: target !== null && target.parent === bottomPages

            visible: target !== null
            x: target === null ? 0 : low ? bottomColumn.x + bottomPages.x + target.x : topItems.x + target.x
            y: target === null ? 0 : low ? bottomColumn.y + bottomPages.y + target.y : topItems.y + target.y
            width: target ? target.width : 0
            height: target ? target.height : 0
            radius: Theme.radius.lg
            color: Theme.glass.navPill

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: pill.radius
                anchors.rightMargin: pill.radius
                height: Theme.size.stroke
                color: Theme.glass.glintSoft
            }

            Behavior on y {
                enabled: !Theme.reducedMotion

                SpringAnimation {
                    spring: Theme.motion.springStrength
                    damping: Theme.motion.springDamping
                }
            }
        }

        Column {
            id: topItems

            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Theme.space.xs

            Repeater {
                model: control.topEntries

                delegate: Entry {}
            }
        }

        Column {
            id: bottomColumn

            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            spacing: Theme.space.xs

            Column {
                id: footerItems

                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Theme.space.xs
            }

            Column {
                id: bottomPages

                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Theme.space.xs

                Repeater {
                    model: control.bottomEntries

                    delegate: Entry {}
                }
            }
        }
    }
}
