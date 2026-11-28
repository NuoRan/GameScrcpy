pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

FocusScope {
    id: control

    property var model: []
    property string textRole: ""
    property string valueRole: ""
    property int currentIndex: 0
    property string shownText
    property bool dense: false
    property bool showFocus: false
    focusPolicy: Qt.StrongFocus
    property real leftPadding: Theme.size.fieldPadding
    property real rightPadding: Theme.size.fieldPadding + Theme.size.icon + Theme.space.sm
    property int highlighted: 0
    property int keyHighlighted: 0
    property bool focusedByPointer: false
    readonly property bool expanded: choices.visible

    readonly property int count: rows.count
    readonly property bool hovered: hover.hovered
    readonly property bool visualFocus: control.activeFocus && !control.focusedByPointer
    readonly property string currentText: {
        const all = rows.texts
        return currentIndex >= 0 && currentIndex < all.length ? all[currentIndex] : ""
    }
    readonly property string displayText: shownText !== "" ? shownText : currentText
    property alias popup: choices
    property alias font: label.font

    signal activated(int index)

    function textAt(index: int): string {
        return rows.textAt(index)
    }

    function valueAt(index: int): var {
        return rows.valueAt(index)
    }

    function indexOfValue(value: var): int {
        return rows.indexOfValue(value)
    }

    function widestText(): real {
        const all = rows.texts
        let widest = 0
        for (let index = 0; index < all.length; ++index) {
            measure.text = all[index]
            widest = Math.max(widest, measure.advanceWidth)
        }
        return widest
    }

    function step(direction: int) {
        if (count === 0)
            return
        if (choices.visible) {
            control.highlightByKey(Math.max(0, Math.min(control.highlighted + direction, count - 1)))
            return
        }
        const next = control.currentIndex + direction
        if (next < 0 || next >= count)
            return
        control.activated(next)
    }

    function jump(index: int) {
        if (count === 0)
            return
        if (choices.visible) {
            control.highlightByKey(index)
            return
        }
        if (index !== control.currentIndex)
            control.activated(index)
    }

    function highlightByKey(index: int) {
        control.keyHighlighted = index
        control.highlighted = index
    }

    function choose(index: int) {
        choices.close()
        control.activated(index)
    }

    function togglePopup() {
        if (choices.visible)
            choices.close()
        else
            choices.open()
    }

    implicitWidth: Math.max(Theme.size.fieldWidth, label.implicitWidth + leftPadding + rightPadding)
    implicitHeight: control.dense ? Theme.size.fieldSmall : Theme.size.field
    width: implicitWidth
    height: implicitHeight
    opacity: enabled ? 1 : Theme.disabledOpacity
    onActiveFocusChanged: {
        if (activeFocus)
            return
        control.focusedByPointer = false
        choices.close()
    }

    Accessible.role: Accessible.ComboBox
    Accessible.name: displayText
    Accessible.expandable: true
    Accessible.expanded: choices.visible
    Accessible.onPressAction: control.togglePopup()

    Keys.onDownPressed: control.step(1)
    Keys.onUpPressed: control.step(-1)
    Keys.onPressed: event => {
        if (event.key !== Qt.Key_Home && event.key !== Qt.Key_End)
            return
        event.accepted = true
        control.jump(event.key === Qt.Key_Home ? 0 : control.count - 1)
    }
    Keys.onSpacePressed: control.togglePopup()
    Keys.onReturnPressed: choices.visible ? control.choose(control.highlighted) : control.togglePopup()
    Keys.onEnterPressed: choices.visible ? control.choose(control.highlighted) : control.togglePopup()
    Keys.onEscapePressed: event => {
        event.accepted = choices.visible
        choices.close()
    }

    SelectModel {
        id: rows

        source: control.model
        textRole: control.textRole
        valueRole: control.valueRole
    }

    TextMetrics {
        id: measure

        font: Theme.type.text13.font
    }

    HoverHandler {
        id: hover
    }

    TapHandler {
        onTapped: {
            control.focusedByPointer = true
            control.forceActiveFocus(Qt.MouseFocusReason)
            control.togglePopup()
        }
    }

    FieldFrame {
        anchors.fill: parent
        focused: control.visualFocus || choices.visible || control.showFocus
        hovered: control.hovered
    }

    Text {
        id: label

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: control.leftPadding
        anchors.rightMargin: control.rightPadding
        anchors.verticalCenter: parent.verticalCenter
        textFormat: Text.PlainText
        text: control.displayText
        font: control.dense ? Theme.type.small.font : Theme.type.text13.font
        color: Theme.colors.textPrimary
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    Icon {
        anchors.right: parent.right
        anchors.rightMargin: Theme.size.fieldPadding
        anchors.verticalCenter: parent.verticalCenter
        name: "cd"
        color: Theme.colors.textTertiary
    }

    T.Popup {
        id: choices

        readonly property PopupFollower follower: PopupFollower {
            target: choices
            dismissible: true
            pressOutside: PopupFollower.Closes
        }

        y: control.height + Theme.space.xs
        width: control.width
        implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
        padding: Theme.size.menuPadding
        margins: Theme.space.sm
        modal: !choices.follower.passesInput
        dim: false
        closePolicy: T.Popup.CloseOnEscape
        onAboutToShow: {
            control.highlightByKey(Math.max(0, Math.min(control.currentIndex, control.count - 1)))
            choices.width = Math.max(control.width, control.widestText() + choices.leftPadding + choices.rightPadding
                                     + 2 * Theme.size.menuItemPadding + Theme.size.menuCheck + Theme.size.menuGap)
        }

        contentItem: ListView {
            objectName: "menuScroll"
            implicitHeight: Math.min(contentHeight, 5 * Theme.size.menuItem)
            clip: true
            model: rows.texts
            currentIndex: control.highlighted
            highlightMoveDuration: 0
            boundsBehavior: Flickable.StopAtBounds

            delegate: T.ItemDelegate {
                id: row

                required property string modelData
                required property int index
                readonly property bool current: index === control.currentIndex

                width: ListView.view.width
                implicitHeight: Theme.size.menuItem
                horizontalPadding: Theme.size.menuItemPadding
                spacing: Theme.size.menuGap
                text: modelData
                highlighted: control.highlighted === index
                hoverEnabled: true
                focusPolicy: Qt.NoFocus
                font: Theme.type.text13.font

                onClicked: control.choose(index)
                onHoveredChanged: {
                    if (hovered)
                        control.highlighted = index
                    else if (control.highlighted === index)
                        control.highlighted = control.keyHighlighted
                }

                contentItem: Row {
                    spacing: row.spacing

                    Item {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Theme.size.menuCheck
                        height: Theme.size.icon

                        Icon {
                            id: check

                            anchors.centerIn: parent
                            visible: row.current
                            name: "check"
                            color: Theme.colors.accentText
                        }
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: row.availableWidth - Theme.size.menuCheck - row.spacing
                        textFormat: Text.PlainText
                        text: row.modelData
                        font: row.font
                        color: Theme.colors.textPrimary
                        elide: Text.ElideRight
                    }
                }

                background: Rectangle {
                    radius: Theme.radius.md
                    color: row.highlighted ? Theme.colors.stateSelected : "transparent"
                }
            }

            T.ScrollBar.vertical: ScrollBar {}
        }

        background: PopupSurface {}

        enter: Transition {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.motion.fadeIn
            }
        }

        exit: Transition {
            NumberAnimation {
                property: "opacity"
                to: 0
                duration: Theme.motion.fast
            }
        }
    }
}
