import QtQuick
import GameScrcpy.Theme

Item {
    id: workbench

    property alias barContent: barSlot.data
    property alias leftContent: leftSlot.data
    property alias sidebarContent: sidebarSlot.data
    property alias toolsContent: toolsRow.data
    property alias bottomContent: bottomSlot.data
    property alias centerContent: centerSlot.data
    property bool leftOpen: false
    property bool bottomOpen: false
    property bool barShown: true
    property bool barOnFrame: true
    property bool bodyShown: true
    property bool toolsShown: true
    property bool toolsBelow: false
    property bool toolsTop: false
    property bool islands: true
    property bool centerFace: true
    property int sidebarWidth: Theme.size.workbenchRight
    property int canvasInset: 0
    property int leftSize: Theme.size.workbenchLeft
    property int bottomSize: Theme.size.workbenchBottom
    readonly property int gap: Theme.size.workbenchGap
    readonly property int barHeight: barShown ? Theme.size.workbenchBar : 0
    readonly property int leftWidth: leftOpen ? leftSize : 0
    readonly property int toolsRoom: toolsBelow && toolsVisible ? tools.height + Theme.space.md + Theme.space.xxs : 0
    readonly property bool toolsVisible: workbench.toolsShown && workbench.bodyShown && toolsRow.children.length > 0
    readonly property rect islandRect: {
        const left = gap + (leftOpen ? leftSize + gap : 0)
        const right = gap + (sidebarWidth > 0 ? sidebarWidth + gap : 0)
        return Qt.rect(left, barHeight, Math.max(0, width - left - right), Math.max(0, height - barHeight - gap))
    }
    readonly property rect canvasRect: {
        const room = Math.max(0, islandRect.height - toolsRoom
                              - (bottomOpen ? bottomSize + Theme.size.stroke : 0))
        return Qt.rect(islandRect.x + canvasInset, islandRect.y + canvasInset,
                       Math.max(0, islandRect.width - 2 * canvasInset),
                       Math.max(0, room - 2 * canvasInset))
    }

    component Island: GlassPanel {
        level: GlassPanel.Island
        radius: Theme.radius.xl
        clipped: true
    }

    Item {
        id: barArea

        objectName: "workbenchBar"
        visible: workbench.barShown
        width: parent.width
        height: workbench.barHeight

        Item {
            id: barSlot

            anchors.fill: parent
            anchors.leftMargin: Theme.size.workbenchBarLeft
            anchors.rightMargin: Theme.size.workbenchBarRight
        }
    }

    Island {
        id: leftArea

        objectName: "workbenchLeft"
        visible: workbench.leftOpen && workbench.bodyShown
        x: workbench.gap
        y: workbench.barHeight
        width: workbench.leftSize
        height: workbench.islandRect.height

        Item {
            id: leftSlot

            anchors.fill: parent
        }
    }

    Island {
        id: centerArea

        objectName: "workbenchCenter"
        visible: workbench.bodyShown
        bare: !workbench.centerFace
        x: workbench.islandRect.x
        y: workbench.islandRect.y
        width: workbench.islandRect.width
        height: workbench.islandRect.height

        Item {
            id: centerSlot

            width: parent.width
            height: workbench.canvasRect.height
        }

        Item {
            id: bottomArea

            objectName: "workbenchBottom"
            visible: workbench.bottomOpen
            y: parent.height - height
            width: parent.width
            height: workbench.bottomSize

            Rectangle {
                width: parent.width
                height: Theme.size.stroke
                color: Theme.glass.divider
            }

            Item {
                id: bottomSlot

                anchors.fill: parent
                anchors.topMargin: Theme.size.stroke
            }
        }
    }

    Island {
        id: sidebarArea

        objectName: "workbenchSidebar"
        visible: workbench.bodyShown && workbench.sidebarWidth > 0
        x: workbench.width - workbench.gap - width
        y: workbench.barHeight
        width: workbench.sidebarWidth
        height: workbench.islandRect.height

        Item {
            id: sidebarSlot

            anchors.fill: parent
        }
    }

    Item {
        id: tools

        objectName: "workbenchTools"
        visible: workbench.toolsVisible
        x: workbench.canvasRect.x + (workbench.canvasRect.width - width) / 2
        y: workbench.toolsTop ? workbench.canvasRect.y + Theme.space.md
           : workbench.toolsBelow ? workbench.canvasRect.y + workbench.canvasRect.height + Theme.space.md - Theme.space.xxs
           : workbench.canvasRect.y + workbench.canvasRect.height - height - Theme.space.md - Theme.space.xxs
        width: toolsRow.implicitWidth + 2 * Theme.size.capsulePadding
        height: Theme.size.canvasTools

        GlassPanel {
            anchors.fill: parent
            level: GlassPanel.Thick
            outlined: false
            radius: height / 2
        }

        Row {
            id: toolsRow

            anchors.centerIn: parent
            spacing: Theme.space.xxs
        }
    }
}
