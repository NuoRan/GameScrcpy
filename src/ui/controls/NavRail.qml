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
    readonly property var topEntries: control.model.map((entry, page) => ({ entry: entry, page: entry.page ?? page }))
                                                   .filter(item => !(item.entry.bottom ?? false))
    readonly property var bottomEntries: control.model.map((entry, page) => ({ entry: entry, page: entry.page ?? page }))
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

    readonly property var drawnPages: control.topEntries.concat(control.bottomEntries).map(item => item.page)
    readonly property int itemCount: control.topEntries.length + control.bottomEntries.length
                                     + footerItems.visibleChildren.length
    readonly property real naturalItemHeight: control.compact ? Theme.size.railItemCompact : Theme.size.railItemHeight
    readonly property real itemHeight: control.itemCount === 0 ? control.naturalItemHeight
                                       : Math.min(control.naturalItemHeight,
                                                  (control.availableHeight - Theme.size.railGap * control.itemCount)
                                                  / control.itemCount)

    signal activated(int index)

    function select(index: int) {
        const pages = control.model.map((entry, page) => entry.page ?? page)
        const page = Math.max(Math.min(...pages), Math.min(index, Math.max(...pages)))
        if (page === currentIndex)
            return
        activated(page)
    }

    function step(direction: int) {
        const order = control.drawnPages
        if (order.length === 0)
            return
        const at = order.indexOf(control.currentIndex)
        const next = at < 0 ? 0 : Math.max(0, Math.min(at + direction, order.length - 1))
        if (order[next] !== control.currentIndex)
            activated(order[next])
    }

    implicitWidth: compact ? Theme.size.railCompact : Theme.size.rail
    implicitHeight: control.naturalItemHeight * control.itemCount + Theme.size.railGap * control.itemCount
                    + topPadding + bottomPadding
    topPadding: Theme.size.railTop
    bottomPadding: Theme.size.railBottom
    leftPadding: 0
    rightPadding: 0
    focusPolicy: Qt.StrongFocus

    Accessible.role: Accessible.PageTabList

    Keys.onUpPressed: step(-1)
    Keys.onDownPressed: step(1)

    component Entry: NavItem {
        required property var modelData
        readonly property int page: modelData.page
        readonly property var entry: modelData.entry

        objectName: "navItem" + page
        height: control.itemHeight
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
        Item {
            id: pill

            objectName: "navRailPill"
            readonly property Item target: control.currentItem
            readonly property bool low: target !== null && target.parent === bottomPages

            visible: target !== null
            x: target === null ? 0 : low ? bottomColumn.x + bottomPages.x + target.x : topItems.x + target.x
            y: target === null ? 0 : low ? bottomColumn.y + bottomPages.y + target.y : topItems.y + target.y
            width: target ? target.width : 0
            height: target ? control.naturalItemHeight : 0

            Behavior on y {
                NumberAnimation {
                    duration: Theme.motion.slow
                    easing.type: Easing.BezierSpline
                    easing.bezierCurve: Theme.motion.spring
                }
            }

            Shadows {
                anchors.fill: parent
                radius: Theme.radius.rail
                specs: Theme.glass.controlShadow
            }

            Rectangle {
                anchors.fill: parent
                radius: Theme.radius.rail
                color: Theme.glass.navPill
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: Theme.radius.rail
                anchors.rightMargin: Theme.radius.rail
                height: Theme.size.stroke
                color: Theme.glass.glintSoft
            }
        }

        Column {
            id: topItems

            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Theme.size.railGap

            Repeater {
                model: control.topEntries

                delegate: Entry {}
            }
        }

        Column {
            id: bottomColumn

            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            spacing: Theme.size.railGap

            Column {
                id: footerItems

                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Theme.size.railGap
            }

            Column {
                id: bottomPages

                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Theme.size.railGap

                Repeater {
                    model: control.bottomEntries

                    delegate: Entry {}
                }
            }
        }
    }
}
