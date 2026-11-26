import QtQuick
import GameScrcpy.Theme

Item {
    id: workbench

    property alias barContent: barSlot.data
    property alias leftContent: leftSlot.data
    property alias sidebarContent: sidebarSlot.data
    property alias toolsContent: tools.content
    property alias bottomContent: bottomSlot.data
    property bool leftOpen: false
    property bool bottomOpen: false
    property bool barShown: true
    property bool barOnFrame: false
    property bool bodyShown: true
    property bool toolsShown: true
    property bool toolsBelow: false
    property bool islands: false
    property int sidebarWidth: Theme.size.workbenchSidebar
    property int leftSize: Theme.size.workbenchLeft
    readonly property int barHeight: barShown ? Theme.size.workbenchBar : 0
    readonly property int leftWidth: leftOpen ? leftSize : 0
    readonly property int toolsRoom: toolsBelow ? tools.height + 2 * Theme.space.md : 0
    readonly property rect canvasRect: Qt.rect(leftWidth, barHeight,
                                               Math.max(0, width - sidebarWidth - leftWidth),
                                               Math.max(0, height - barHeight - toolsRoom
                                                        - (bottomOpen ? Theme.size.workbenchBottom : 0)))

    Rectangle {
        id: barArea

        objectName: "workbenchBar"
        visible: workbench.barShown
        width: parent.width
        height: workbench.barHeight
        color: workbench.barOnFrame ? "transparent" : Theme.colors.bgBase

        Item {
            id: barSlot

            anchors.fill: parent
            anchors.leftMargin: Theme.space.lg
            anchors.rightMargin: Theme.space.lg
        }

        Rectangle {
            visible: !workbench.barOnFrame
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: Theme.size.stroke
            color: Theme.colors.strokeSubtle
        }
    }

    Rectangle {
        id: leftArea

        objectName: "workbenchLeft"
        visible: workbench.leftOpen && workbench.bodyShown
        y: barArea.height
        width: workbench.leftSize
        height: Math.max(0, parent.height - barArea.height)
        color: workbench.islands ? "transparent" : Theme.colors.bgRaised

        Rectangle {
            objectName: "workbenchLeftIsland"
            visible: workbench.islands
            anchors.fill: parent
            anchors.margins: Theme.space.sm
            anchors.rightMargin: 0
            radius: Theme.radius.xl
            color: Theme.glass.island
            border.width: Theme.size.stroke
            border.color: Theme.colors.strokeSubtle
        }

        Item {
            id: leftSlot

            anchors.fill: parent
            anchors.topMargin: workbench.islands ? Theme.space.sm : 0
            anchors.bottomMargin: workbench.islands ? Theme.space.sm : 0
            anchors.leftMargin: workbench.islands ? Theme.space.sm : 0
            anchors.rightMargin: Theme.size.stroke
        }

        Rectangle {
            visible: !workbench.islands
            anchors.right: parent.right
            width: Theme.size.stroke
            height: parent.height
            color: Theme.colors.strokeSubtle
        }
    }

    Rectangle {
        id: sidebarArea

        objectName: "workbenchSidebar"
        visible: workbench.bodyShown && workbench.sidebarWidth > 0
        anchors.right: parent.right
        y: barArea.height
        width: workbench.sidebarWidth
        height: Math.max(0, parent.height - barArea.height)
        color: workbench.islands ? "transparent" : Theme.colors.bgRaised

        Rectangle {
            visible: !workbench.islands
            width: Theme.size.stroke
            height: parent.height
            color: Theme.colors.strokeSubtle
        }

        Rectangle {
            objectName: "workbenchSidebarIsland"
            visible: workbench.islands
            anchors.fill: parent
            anchors.margins: Theme.space.sm
            anchors.leftMargin: 0
            radius: Theme.radius.xl
            color: Theme.glass.island
            border.width: Theme.size.stroke
            border.color: Theme.colors.strokeSubtle
        }

        Item {
            id: sidebarSlot

            anchors.fill: parent
            anchors.topMargin: workbench.islands ? Theme.space.sm : 0
            anchors.bottomMargin: workbench.islands ? Theme.space.sm : 0
            anchors.rightMargin: workbench.islands ? Theme.space.sm : 0
            anchors.leftMargin: Theme.size.stroke
        }
    }

    Rectangle {
        id: bottomArea

        objectName: "workbenchBottom"
        visible: workbench.bottomOpen && workbench.bodyShown
        x: workbench.canvasRect.x
        y: workbench.canvasRect.y + workbench.canvasRect.height + workbench.toolsRoom
        width: workbench.canvasRect.width
        height: Theme.size.workbenchBottom
        color: workbench.islands ? "transparent" : Theme.colors.bgRaised

        Rectangle {
            visible: !workbench.islands
            width: parent.width
            height: Theme.size.stroke
            color: Theme.colors.strokeSubtle
        }

        Rectangle {
            objectName: "workbenchBottomIsland"
            visible: workbench.islands
            anchors.fill: parent
            anchors.margins: Theme.space.sm
            radius: Theme.radius.xl
            color: Theme.glass.island
            border.width: Theme.size.stroke
            border.color: Theme.colors.strokeSubtle
        }

        Item {
            id: bottomSlot

            anchors.fill: parent
            anchors.margins: workbench.islands ? Theme.space.sm : 0
            anchors.topMargin: workbench.islands ? Theme.space.sm : Theme.size.stroke
        }
    }

    FloatingToolbar {
        id: tools

        objectName: "workbenchTools"
        visible: workbench.toolsShown && workbench.bodyShown && content.length > 0 && opacity > 0
        pinned: true
        x: workbench.canvasRect.x + (workbench.canvasRect.width - width) / 2
        y: workbench.toolsBelow ? workbench.canvasRect.y + workbench.canvasRect.height + Theme.space.md
                                : workbench.canvasRect.y + workbench.canvasRect.height - height - Theme.space.lg
        Component.onCompleted: reveal()
    }
}
