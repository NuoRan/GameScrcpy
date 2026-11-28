import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.AbstractButton {
    id: control

    property string iconName
    property string iconPath
    property string shortcut
    property string note
    property bool selected: checked
    property bool compact: false
    property bool alert: false
    property bool capsule: false
    property bool stacked: false
    property bool showText: false
    property string badge
    property string tier: "always"
    property bool available: true
    property bool placed: true

    readonly property bool labelled: (control.showText || control.stacked) && control.text !== ""
    readonly property int square: control.capsule ? Theme.size.capsuleButton : Theme.size.toolButton
    readonly property color ink: control.selected || control.hovered ? Theme.colors.textPrimary
                                                                     : Theme.colors.textSecondary
    readonly property color iconInk: {
        if (control.alert)
            return Theme.colors.dangerText
        if (control.capsule)
            return control.selected ? Theme.colors.accentText : Theme.colors.textSecondary
        return control.ink
    }

    implicitWidth: Math.max(control.stacked ? Theme.size.toolLabelWidth : control.square,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: control.stacked ? Theme.size.toolLabelHeight : control.square
    leftPadding: control.labelled ? Theme.size.toolButtonPadding : 0
    rightPadding: leftPadding
    topPadding: 0
    bottomPadding: 0
    spacing: control.stacked ? Theme.space.xxs + Theme.size.stroke : Theme.space.xs + Theme.space.xxs
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    opacity: enabled ? 1 : Theme.disabledOpacity
    font: control.stacked ? Theme.type.elevenMedium.font : Theme.type.smallMedium.font
    scale: down ? Theme.motion.pressScale : 1

    Behavior on scale {
        NumberAnimation {
            duration: Theme.motion.fast
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Theme.motion.spring
        }
    }

    Accessible.name: text
    Accessible.description: control.note !== "" ? control.note : control.shortcut
    Accessible.checkable: checkable || selected
    Accessible.checked: selected

    HoverHandler {
        id: noteHover
    }

    Tooltip {
        objectName: "toolTip"
        y: control.height + Theme.space.sm
        text: control.text
        shortcut: control.shortcut
        detail: control.note
        wanted: control.text !== "" && !control.down
                && (control.note !== "" ? (noteHover.hovered || control.activeFocus)
                                        : control.hovered && !control.labelled)
    }

    contentItem: Item {
        implicitWidth: control.stacked ? Math.max(glyph.width, label.implicitWidth)
                                       : glyph.width + (control.labelled ? control.spacing + label.implicitWidth : 0)
        implicitHeight: control.stacked ? glyph.height + control.spacing + label.implicitHeight : glyph.height

        Icon {
            id: glyph

            x: control.stacked ? (parent.width - width) / 2
                               : control.labelled ? (parent.width - parent.implicitWidth) / 2 : (parent.width - width) / 2
            y: control.stacked ? (parent.height - parent.implicitHeight) / 2 : (parent.height - height) / 2
            name: control.iconName
            customPath: control.iconPath
            size: control.stacked ? Theme.size.iconToolLabel
                  : control.capsule ? Theme.size.iconCapsule
                  : control.compact ? Theme.size.iconSmall : Theme.size.icon
            color: control.iconInk
        }

        Text {
            id: label

            visible: control.labelled
            x: control.stacked ? (parent.width - width) / 2 : glyph.x + glyph.width + control.spacing
            y: control.stacked ? glyph.y + glyph.height + control.spacing : (parent.height - height) / 2
            textFormat: Text.PlainText
            text: control.text
            font: control.font
            color: control.capsule ? Theme.colors.textPrimary : control.ink
        }
    }

    background: Item {
        Rectangle {
            objectName: "face"
            anchors.fill: parent
            radius: control.capsule ? height / 2 : Theme.radius.md
            color: control.selected ? Theme.colors.stateSelected
                 : control.down ? Theme.colors.statePress
                 : control.hovered ? Theme.colors.stateHover : "transparent"
        }

        Badge {
            visible: control.badge !== ""
            x: parent.width - width
            y: Theme.size.stroke
            text: control.badge
        }

        FocusRing {
            visible: control.visualFocus
            baseRadius: control.capsule ? control.height / 2 : Theme.radius.md
        }
    }
}
