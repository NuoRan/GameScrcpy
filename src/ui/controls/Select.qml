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

    readonly property int count: inner.count
    readonly property bool hovered: inner.hovered
    readonly property bool visualFocus: inner.visualFocus
    readonly property string currentText: inner.currentText
    readonly property string displayText: shownText !== "" ? shownText : currentText
    property alias popup: inner.popup
    property alias font: inner.font

    signal activated(int index)

    function textAt(index: int): string {
        return inner.textAt(index)
    }

    function valueAt(index: int): var {
        return inner.valueAt(index)
    }

    function indexOfValue(value: var): int {
        return inner.indexOfValue(value)
    }

    function widestText(): real {
        let widest = 0
        for (let index = 0; index < count; ++index) {
            measure.text = textAt(index)
            widest = Math.max(widest, measure.advanceWidth)
        }
        return widest
    }

    implicitWidth: inner.implicitWidth
    implicitHeight: inner.implicitHeight
    width: implicitWidth
    height: implicitHeight
    activeFocusOnTab: focusPolicy === Qt.StrongFocus || focusPolicy === Qt.TabFocus

    Accessible.role: Accessible.ComboBox
    Accessible.onPressAction: {
        if (inner.popup.opened)
            inner.popup.close()
        else
            inner.popup.open()
    }

    TextMetrics {
        id: measure

        font: inner.font
    }

    T.ComboBox {
        id: inner

        anchors.fill: parent
        focus: true
        activeFocusOnTab: false
        implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                                implicitContentWidth + leftPadding + rightPadding)
        implicitHeight: Theme.size.control
        hoverEnabled: true
        opacity: enabled ? 1 : Theme.disabledOpacity
        font.pixelSize: Theme.type.label.size
        model: control.model
        textRole: control.textRole
        valueRole: control.valueRole
        currentIndex: control.currentIndex
        leftPadding: control.leftPadding
        rightPadding: control.rightPadding
        displayText: control.shownText !== "" ? control.shownText : currentText

        Accessible.ignored: true

        onActivated: index => {
            control.activated(index)
            inner.currentIndex = control.currentIndex
        }
        onCountChanged: inner.currentIndex = control.currentIndex

        contentItem: Text {
            textFormat: Text.PlainText
            text: control.displayText
            font: inner.font
            color: Theme.colors.textPrimary
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        indicator: Icon {
            x: inner.width - Theme.space.md - width
            y: (inner.height - height) / 2
            name: "chevron-down"
            size: Theme.size.iconSmall
            color: Theme.colors.textSecondary
            rotation: inner.popup.visible ? 180 : 0

            Behavior on rotation {
                NumberAnimation {
                    duration: Theme.motion.fast
                    easing.type: Easing.BezierSpline
                    easing.bezierCurve: Theme.motion.standard
                }
            }
        }

        background: FieldFrame {
            implicitWidth: Theme.size.fieldWidth
            focused: inner.visualFocus || inner.popup.visible
            hovered: inner.hovered
        }

        delegate: T.ItemDelegate {
            id: row

            required property var model
            required property int index
            readonly property bool current: index === control.currentIndex

            width: ListView.view.width
            implicitHeight: Theme.size.menuItem
            horizontalPadding: Theme.space.sm + Theme.space.xxs
            text: inner.textRole === "" ? model.modelData : model[inner.textRole]
            highlighted: inner.highlightedIndex === index
            hoverEnabled: true
            font: inner.font

            contentItem: Item {
                implicitWidth: label.implicitWidth + Theme.space.md + Theme.size.iconSmall
                implicitHeight: label.implicitHeight

                Text {
                    id: label

                    anchors.left: parent.left
                    anchors.right: check.left
                    anchors.rightMargin: Theme.space.sm
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: row.text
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

        popup: T.Popup {
            id: choices

            y: inner.height + Theme.space.xs
            width: inner.width
            implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
            padding: Theme.space.xs + Theme.space.xxs
            margins: Theme.space.sm
            onAboutToShow: {
                inner.currentIndex = control.currentIndex
                choices.width = Math.max(inner.width, control.widestText() + choices.leftPadding + choices.rightPadding
                                         + 2 * (Theme.space.sm + Theme.space.xxs) + Theme.space.md
                                         + Theme.size.iconSmall + Theme.space.sm)
            }

            contentItem: ListView {
                implicitHeight: Math.min(contentHeight, Theme.size.selectListMax)
                clip: true
                model: inner.delegateModel
                currentIndex: inner.highlightedIndex
                highlightMoveDuration: 0
                boundsBehavior: Flickable.StopAtBounds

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

    Connections {
        target: control

        function onCurrentIndexChanged() {
            inner.currentIndex = control.currentIndex
        }
    }
}
