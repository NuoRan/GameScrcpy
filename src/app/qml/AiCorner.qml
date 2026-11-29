pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: corner

    property string window: "main"
    property var context: ({})
    property bool allowed: true
    property bool editorUnsaved: false
    property bool open: false
    property real bubbleRight: Theme.size.aiBubbleInset
    property real bubbleBottom: Theme.size.aiBubbleInset
    property real rightGap: Theme.size.aiBubbleInset
    property real bottomGap: Theme.size.aiBubbleInset
    property var moved: ({})
    readonly property var spot: corner.moved[corner.window] ?? null
    readonly property bool bubbleShown: corner.allowed && AppSettings.values["assistant.bubble"] !== false
    readonly property var shownContext: Object.assign({}, corner.context,
                                                      { window: corner.window, editorUnsaved: corner.editorUnsaved })

    function show() {
        if (AiChats.windowOpen || AppSettings.values["assistant.separateWindow"] === true) {
            corner.noteNow()
            AiChats.openWindow()
            return
        }
        corner.open = corner.allowed
    }

    function toggle() {
        if (AiChats.windowOpen || AppSettings.values["assistant.separateWindow"] === true) {
            corner.noteNow()
            AiChats.openWindow()
            return
        }
        corner.open = corner.allowed && !corner.open
    }

    function noteHere() {
        if (corner.Window.active)
            AiChats.noteContext(corner.shownContext)
    }

    function noteNow() {
        AiChats.noteContext(corner.shownContext)
    }

    function moveBubble(right: real, bottom: real) {
        const spots = Object.assign({}, corner.moved)
        spots[corner.window] = {
            right: Math.max(0, Math.min(corner.width - bubble.width, right)),
            bottom: Math.max(0, Math.min(corner.height - bubble.height, bottom))
        }
        corner.moved = spots
    }

    objectName: "aiCorner"
    anchors.fill: parent
    z: 9000

    Window.onActiveChanged: corner.noteHere()
    onShownContextChanged: corner.noteHere()

    Connections {
        target: AiChats

        function onToggleRequested() {
            if (corner.Window.active)
                corner.toggle()
        }

        function onWindowOpenChanged() {
            if (AiChats.windowOpen)
                corner.open = false
        }
    }

    Connections {
        target: AiAssistant

        function onSettingsWanted() {
            corner.open = false
        }
    }

    Item {
        id: bubble

        readonly property bool wanted: corner.bubbleShown && !corner.open && !AppSettings.toursRunning
        readonly property bool lit: bubbleHover.hovered && !bubbleDrag.active

        objectName: "aiBubble"
        visible: opacity > 0
        opacity: bubble.wanted ? 1 : 0
        scale: !bubble.wanted ? Theme.motion.bubbleScale : bubble.lit && !Theme.motion.reduced ? Theme.size.aiBubbleHover : 1
        x: corner.width - width - Math.max(0, Math.min(corner.width - width,
                                                       corner.spot !== null ? corner.spot.right : corner.bubbleRight))
        y: corner.height - height - Math.max(0, Math.min(corner.height - height,
                                                         corner.spot !== null ? corner.spot.bottom : corner.bubbleBottom))
        width: Theme.size.aiBubble
        height: Theme.size.aiBubble

        Behavior on opacity {
            NumberAnimation {
                duration: bubble.wanted ? Theme.motion.snappy : Theme.motion.fast
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }

        Behavior on scale {
            NumberAnimation {
                duration: bubble.wanted && !bubble.lit ? Theme.motion.snappy : Theme.motion.base
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.spring
            }
        }

        Accessible.role: Accessible.Button
        Accessible.name: qsTr("AI assistant")
        Accessible.onPressAction: corner.toggle()

        Shadows {
            anchors.fill: parent
            radius: width / 2
            specs: Theme.glass.floatShadow.concat(bubble.lit ? Theme.glass.aiBubbleHoverGlow : Theme.glass.aiBubbleGlow)
        }

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: Theme.glass.thick
            border.width: Theme.size.stroke
            border.color: Theme.colors.strokeDefault
        }

        Icon {
            anchors.centerIn: parent
            name: "sparkles"
            size: Theme.size.iconLarge
            color: Theme.colors.accentText
        }

        HoverHandler {
            id: bubbleHover

            cursorShape: Qt.PointingHandCursor
        }

        TapHandler {
            id: bubbleTap

            onTapped: corner.toggle()
        }

        DragHandler {
            id: bubbleDrag

            property real startRight: 0
            property real startBottom: 0

            target: null
            cursorShape: Qt.ClosedHandCursor
            onActiveChanged: {
                if (!bubbleDrag.active)
                    return
                bubbleDrag.startRight = corner.width - bubble.x - bubble.width
                bubbleDrag.startBottom = corner.height - bubble.y - bubble.height
            }
            onTranslationChanged: {
                if (bubbleDrag.active)
                    corner.moveBubble(bubbleDrag.startRight - bubbleDrag.translation.x,
                                      bubbleDrag.startBottom - bubbleDrag.translation.y)
            }
        }

        Tooltip {
            x: -width - Theme.space.sm
            y: (bubble.height - height) / 2
            text: qsTr("AI assistant")
            shortcut: assistantCommand.shortcut
            wanted: bubbleHover.hovered && !bubbleTap.pressed && !bubbleDrag.active
        }
    }

    T.Popup {
        id: card

        readonly property bool wanted: corner.open && corner.allowed
        readonly property real closedScale: Math.max(Theme.motion.bubbleScale,
                                                     Theme.size.aiBubble / Math.max(Theme.size.aiBubble, card.width))
        readonly property PopupFollower follower: PopupFollower {
            target: card
            dismissible: true
            pressOutside: tour.running ? PopupFollower.Stays : PopupFollower.Closes
        }

        objectName: "aiCard"
        modal: !tour.running && !card.follower.passesInput
        dim: false
        width: Math.max(0, Math.min(Theme.size.aiCard, corner.width - 2 * Theme.space.md))
        height: Math.max(0, Math.min(Theme.size.aiCardHeight, corner.height - 2 * Theme.space.md))
        x: Math.max(0, corner.width - card.width - Math.min(corner.rightGap, corner.width - card.width))
        y: Math.max(0, corner.height - card.height - Math.min(corner.bottomGap, corner.height - card.height))
        padding: 0
        focus: true
        closePolicy: tour.running ? T.Popup.NoAutoClose : T.Popup.CloseOnEscape
        onWantedChanged: {
            if (card.wanted)
                card.open()
            else
                card.close()
        }
        onAboutToHide: corner.open = false

        enter: Transition {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.motion.snappy
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
            NumberAnimation {
                target: face
                property: "scale"
                from: card.closedScale
                to: 1
                duration: Theme.motion.bouncy
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.spring
            }
        }

        exit: Transition {
            NumberAnimation {
                property: "opacity"
                to: 0
                duration: Theme.motion.snappy
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.exit
            }
            NumberAnimation {
                target: face
                property: "scale"
                to: card.closedScale
                duration: Theme.motion.snappy
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.exit
            }
        }

        contentItem: Item {
            id: body

            Item {
                id: face

                objectName: "aiCardFace"
                anchors.fill: parent
                transformOrigin: Item.BottomRight

                GlassPanel {
                    anchors.fill: parent
                    level: GlassPanel.Thick
                    radius: Theme.radius.xl
                }

                Item {
                    id: header

                    objectName: "aiCardHeader"
                    width: parent.width
                    height: Theme.size.aiHeader

                    DragHandler {
                        id: drag

                        property real startRight: 0
                        property real startBottom: 0

                        target: null
                        onActiveChanged: {
                            if (drag.active) {
                                drag.startRight = corner.rightGap
                                drag.startBottom = corner.bottomGap
                            }
                        }
                        onTranslationChanged: {
                            if (!drag.active)
                                return
                            corner.rightGap = Math.max(0, Math.min(corner.width - card.width,
                                                                   drag.startRight - drag.translation.x))
                            corner.bottomGap = Math.max(0, Math.min(corner.height - card.height,
                                                                    drag.startBottom - drag.translation.y))
                        }
                    }

                    Icon {
                        id: headerIcon

                        x: Theme.space.md + Theme.space.xxs
                        anchors.verticalCenter: parent.verticalCenter
                        name: "sparkles"
                        color: Theme.colors.accentText
                    }

                    Text {
                        anchors.left: headerIcon.right
                        anchors.leftMargin: Theme.space.sm
                        anchors.right: actions.left
                        anchors.rightMargin: Theme.space.sm
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("AI assistant")
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font: Theme.type.strong13.font
                    }

                    Row {
                        id: actions

                        anchors.right: parent.right
                        anchors.rightMargin: Theme.space.sm - Theme.space.xxs
                        anchors.verticalCenter: parent.verticalCenter

                        ToolbarButton {
                            objectName: "aiNewConversation"
                            iconName: "plus"
                            text: qsTr("New conversation")
                            onClicked: AiChats.newConversation()
                        }

                        ToolbarButton {
                            id: recentButton

                            objectName: "aiRecent"
                            iconName: "history"
                            text: qsTr("Recent conversations")
                            onClicked: recentMenu.openAt(recentButton, recentButton.width - recentMenu.width,
                                                        recentButton.height)
                        }

                        ToolbarButton {
                            objectName: "aiPopout"
                            iconName: "ext"
                            text: qsTr("Open in a separate window")
                            onClicked: {
                                corner.open = false
                                corner.noteNow()
                                AiChats.openWindow()
                            }
                        }

                        ToolbarButton {
                            objectName: "aiCollapse"
                            iconName: "cd"
                            text: qsTr("Collapse")
                            shortcut: assistantCommand.shortcut
                            onClicked: corner.open = false
                        }
                    }

                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: Theme.size.stroke
                        color: Theme.glass.divider
                    }
                }

                AiPanel {
                    id: chat

                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: header.bottom
                    anchors.bottom: parent.bottom
                    context: corner.shownContext
                    shown: card.wanted
                    editorUnsaved: corner.editorUnsaved
                }
            }

            Menu {
                id: recentMenu

                objectName: "aiRecentMenu"

                Instantiator {
                    model: AiChats.recent.slice(0, AiChats.menuShown)

                    delegate: MenuItem {
                        required property var modelData

                        objectName: "aiRecentItem"
                        choice: true
                        chosen: modelData.id === AiChats.current
                        text: modelData.title !== "" ? modelData.title : qsTr("Untitled conversation")
                        description: Qt.formatDateTime(modelData.updated, "yyyy-MM-dd hh:mm")
                        onTriggered: AiChats.open(modelData.id)
                    }

                    onObjectAdded: (index, object) => recentMenu.insertItem(index, object as Item)
                    onObjectRemoved: (index, object) => recentMenu.removeItem(object as Item)
                }

                MenuItem {
                    objectName: "aiRecentEmpty"
                    visible: AiChats.recent.length === 0
                    enabled: false
                    text: qsTr("No saved conversations yet")
                }

                MenuItem {
                    objectName: "aiRecentAll"
                    visible: AiChats.recent.length > 0
                    iconName: "history"
                    text: AiChats.recent.length > AiChats.menuShown
                          ? qsTr("Show all %n conversations…", "", AiChats.recent.length) : qsTr("Show all…")
                    onTriggered: {
                        corner.open = false
                        corner.noteNow()
                        AiChats.openWindow()
                    }
                }

                MenuSeparator {
                    visible: AiChats.recent.length > 0
                }

                MenuItem {
                    objectName: "aiClearAll"
                    visible: AiChats.recent.length > 0
                    danger: true
                    iconName: "trash"
                    text: qsTr("Delete all conversations")
                    onTriggered: {
                        const cleared = AiChats.clearAllWithUndo()
                        if ((cleared.undo ?? "") === "") {
                            if (AiChats.problem !== "")
                                notice.show(AiChats.problem, "bad")
                            return
                        }
                        undoNotice.undoId = cleared.undo
                        undoNotice.text = qsTr("Deleted %n conversation(s)", "", cleared.count)
                        undoNotice.open()
                    }
                }
            }

            TourOverlay {
                id: tour

                x: -card.x - card.leftPadding
                y: -card.y - card.topPadding
                width: corner.width
                height: corner.height
                objectName: "assistantTour"
                tourKey: "assistant"
                settings: AppSettings
                startWhen: card.wanted && !AppSettings.toursQuiet
                steps: [
                    {
                        target: face,
                        title: qsTr("The AI assistant"),
                        text: qsTr("It knows which window you are in and which profile you are looking at. Ask it to set "
                                   + "up keys, write blueprints and scripts, explain blocks or find out why a phone does not "
                                   + "connect. Whatever it changes goes into a draft first and only counts once you agree.")
                    },
                    {
                        target: function() { return tour.findItem(face, "aiNewConversation") },
                        title: qsTr("New conversation"),
                        text: qsTr("Start a new conversation for a new topic; the earlier ones are kept.")
                    },
                    {
                        target: recentButton,
                        title: qsTr("Recent conversations"),
                        text: qsTr("Every conversation is kept on this computer. The newest %n are listed here; Show all "
                                   + "opens the rest in a separate window. Pick one up again or delete them.", "",
                                   AiChats.menuShown)
                    },
                    {
                        target: function() { return tour.findItem(face, "aiPopout") },
                        title: qsTr("A separate window"),
                        text: qsTr("Chat in a window of its own, with the recent conversations on the left; it remembers "
                                   + "its size and place.")
                    },
                    {
                        target: function() { return tour.findItem(face, "aiCollapse") },
                        title: qsTr("Collapse"),
                        text: qsTr("The card folds away and the bubble stays in the corner. The shortcut brings it back in "
                                   + "any window."),
                        keys: assistantCommand.shortcut
                    },
                    {
                        target: chat,
                        title: qsTr("Ask"),
                        text: qsTr("Type a question below and press Enter. While it answers you can follow its thinking and "
                                   + "the tools it uses. If no service is set up yet, set one up under AI in Settings "
                                   + "first.")
                    }
                ]
            }
        }
    }

    Toast {
        id: undoNotice

        property string undoId

        objectName: "aiClearedNotice"
        iconName: "trash"
        actionText: qsTr("Undo")
        onActionTriggered: {
            const problem = AiChats.undoClearAll(undoNotice.undoId)
            if (problem !== "")
                notice.show(problem, "bad")
        }
    }

    CommandState {
        id: assistantCommand

        command: "app.assistant"
    }

    Toast {
        id: notice

        objectName: "aiCornerNotice"
    }
}
