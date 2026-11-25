pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import QtQuick.Templates as T
import GameScrcpy.Theme

T.Control {
    id: control

    property var model: []
    property int currentIndex: 0
    default property alias footer: bottomItems.data
    readonly property Item currentItem: {
        const items = topItems.children
        for (let index = 0; index < items.length; ++index) {
            if (items[index].index === control.currentIndex)
                return items[index]
        }
        return null
    }

    signal activated(int index)

    function select(index: int) {
        const page = Math.max(0, Math.min(index, pages.count - 1))
        if (page === currentIndex)
            return
        activated(page)
    }

    implicitWidth: Theme.size.navRail
    implicitHeight: topItems.implicitHeight + bottomItems.implicitHeight + topPadding + bottomPadding
    topPadding: Theme.space.sm
    bottomPadding: Theme.space.md
    focusPolicy: Qt.StrongFocus

    Accessible.role: Accessible.PageTabList

    Keys.onUpPressed: select(currentIndex - 1)
    Keys.onDownPressed: select(currentIndex + 1)

    contentItem: Item {
        Rectangle {
            objectName: "navRailPill"
            readonly property Item target: control.currentItem

            visible: target !== null
            x: target ? topItems.x + target.x : 0
            y: target ? topItems.y + target.y : 0
            width: target ? target.width : 0
            height: target ? target.height : 0
            radius: Theme.radius.lg
            color: Theme.colors.stateSelected
            border.width: Theme.size.stroke
            border.color: Theme.glass.edge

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
                id: pages

                model: control.model

                delegate: NavItem {
                    required property var modelData
                    required property int index

                    objectName: "navItem" + index
                    text: modelData.text ?? ""
                    iconName: modelData.icon ?? ""
                    current: index === control.currentIndex
                    focusShown: current && control.visualFocus
                    onClicked: control.select(index)
                }
            }
        }

        RectangularShadow {
            visible: indicator.visible
            anchors.fill: indicator
            radius: indicator.radius
            blur: Theme.shadow.keyBlur
            color: Theme.glass.accentGlow
        }

        Rectangle {
            id: indicator

            objectName: "navRailIndicator"
            readonly property Item target: control.currentItem

            visible: target !== null
            x: -control.leftPadding
            y: target ? topItems.y + target.y + (target.height - height) / 2 : 0
            width: Theme.size.navIndicatorWidth
            height: Theme.size.navIndicatorHeight
            radius: width / 2
            color: Theme.colors.accent

            Behavior on y {
                enabled: !Theme.reducedMotion

                SpringAnimation {
                    spring: Theme.motion.springStrength
                    damping: Theme.motion.springDamping
                }
            }
        }

        Column {
            id: bottomItems

            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            spacing: Theme.space.xs
        }
    }
}
