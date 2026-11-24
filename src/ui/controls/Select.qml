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
    property int focusPolicy: Qt.StrongFocus
    property real leftPadding: Theme.space.md
    property real rightPadding: Theme.space.md + Theme.size.iconSmall + Theme.space.sm
    property int highlighted: 0
    property bool focusedByPointer: false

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
            control.highlighted = Math.max(0, Math.min(control.highlighted + direction, count - 1))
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
            control.highlighted = index
            return
        }
        if (index !== control.currentIndex)
            control.activated(index)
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
    implicitHeight: Theme.size.control
    width: implicitWidth
    height: implicitHeight
    opacity: enabled ? 1 : Theme.disabledOpacity
    activeFocusOnTab: focusPolicy === Qt.StrongFocus || focusPolicy === Qt.TabFocus
    onActiveFocusChanged: {
        if (!activeFocus)
            control.focusedByPointer = false
    }

    Accessible.role: Accessible.ComboBox
    Accessible.name: displayText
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

        font: label.font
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
        focused: control.visualFocus || choices.visible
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
        font.pixelSize: Theme.type.label.size
        color: Theme.colors.textPrimary
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    Icon {
        anchors.right: parent.right
        anchors.rightMargin: Theme.space.md
        anchors.verticalCenter: parent.verticalCenter
        name: "chevron-down"
        size: Theme.size.iconSmall
        color: Theme.colors.textSecondary
        rotation: choices.visible ? 180 : 0

        Behavior on rotation {
            NumberAnimation {
                duration: Theme.motion.fast
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }
    }

    T.Popup {
        id: choices

        y: control.height + Theme.space.xs
        width: control.width
        implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
        padding: Theme.space.xs + Theme.space.xxs
        margins: Theme.space.sm
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent
        onAboutToShow: {
            control.highlighted = Math.max(0, Math.min(control.currentIndex, control.count - 1))
            choices.width = Math.max(control.width, control.widestText() + choices.leftPadding + choices.rightPadding
                                     + 2 * (Theme.space.sm + Theme.space.xxs) + Theme.space.md
                                     + Theme.size.iconSmall + Theme.space.sm)
        }

        contentItem: ListView {
            implicitHeight: Math.min(contentHeight, Theme.size.selectListMax)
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
                horizontalPadding: Theme.space.sm + Theme.space.xxs
                text: modelData
                highlighted: control.highlighted === index
                hoverEnabled: true
                font: control.font

                onClicked: control.choose(index)
                onHoveredChanged: {
                    if (hovered)
                        control.highlighted = index
                }

                contentItem: Item {
                    implicitWidth: choiceText.implicitWidth + Theme.space.md + Theme.size.iconSmall
                    implicitHeight: choiceText.implicitHeight

                    Text {
                        id: choiceText

                        anchors.left: parent.left
                        anchors.right: check.left
                        anchors.rightMargin: Theme.space.sm
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: row.modelData
                        font: row.font
                        color: Theme.colors.textPrimary
                        elide: Text.ElideRight
                    }

                    Icon {
                        id: check

                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        visible: row.current
                        name: "check"
                        size: Theme.size.iconSmall
                        color: Theme.colors.accentText
                    }
                }

                background: Rectangle {
                    radius: Theme.radius.sm
                    color: row.highlighted ? Theme.colors.statePress : "transparent"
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
                duration: Theme.motion.fast
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }

        exit: Transition {
            NumberAnimation {
                property: "opacity"
                to: 0
                duration: Theme.motion.fast
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.exit
            }
        }
    }
}