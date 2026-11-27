pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.TextField {
    id: control

    property string prefix
    property string suffix
    property string errorText
    property string iconName
    property var keys: []
    property bool mono: false
    property bool dense: false
    property bool bare: false
    property bool showsMessage: true
    property bool showFocus: false

    readonly property bool hasError: errorText !== ""
    readonly property real messageHeight: hasError && showsMessage ? message.implicitHeight + Theme.space.xs : 0
    readonly property int edge: bare ? 0 : Theme.size.fieldPadding
    readonly property real leadWidth: (iconName !== "" ? Theme.size.icon + Theme.space.sm : 0)
                                      + (prefix !== "" ? lead.implicitWidth + Theme.space.sm : 0)
    readonly property real trailWidth: (suffix !== "" ? unit.implicitWidth + Theme.space.sm : 0)
                                       + (keys.length > 0 ? keyRow.implicitWidth + Theme.space.sm : 0)

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding)
    implicitHeight: (dense ? Theme.size.fieldSmall : Theme.size.field) + messageHeight
    leftPadding: edge + leadWidth
    rightPadding: edge + trailWidth
    topPadding: 0
    bottomPadding: messageHeight
    bottomInset: messageHeight
    verticalAlignment: TextInput.AlignVCenter
    hoverEnabled: true
    opacity: enabled ? 1 : Theme.disabledOpacity

    color: Theme.colors.textPrimary
    placeholderTextColor: Theme.colors.textTertiary
    selectionColor: Theme.colors.accentLine
    selectedTextColor: Theme.colors.textPrimary
    font: control.mono ? Theme.type.mono.font : control.dense ? Theme.type.small.font : Theme.type.text13.font

    Accessible.description: errorText

    background: FieldFrame {
        implicitWidth: Theme.size.fieldWidth
        focused: control.activeFocus || control.showFocus
        error: control.hasError
        hovered: control.hovered
        bare: control.bare
    }

    Icon {
        x: control.edge
        y: (control.height - control.messageHeight - height) / 2
        visible: control.iconName !== ""
        name: control.iconName
        color: Theme.colors.textTertiary
    }

    Text {
        x: control.leftPadding
        y: control.topPadding
        width: control.width - control.leftPadding - control.rightPadding
        height: control.height - control.topPadding - control.bottomPadding
        visible: control.length === 0 && control.preeditText === ""
        textFormat: Text.PlainText
        text: control.placeholderText
        font: control.font
        color: control.placeholderTextColor
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    Text {
        id: lead

        objectName: "prefix"
        visible: control.prefix !== ""
        x: control.edge + (control.iconName !== "" ? Theme.size.icon + Theme.space.sm : 0)
        y: (control.height - control.messageHeight - height) / 2
        textFormat: Text.PlainText
        text: control.prefix
        font: control.font
        color: Theme.colors.textTertiary
    }

    Text {
        id: unit

        objectName: "unit"
        visible: control.suffix !== ""
        x: control.width - control.edge - width
        y: (control.height - control.messageHeight - height) / 2
        textFormat: Text.PlainText
        text: control.suffix
        font: Theme.type.cap.font
        color: Theme.colors.textTertiary
    }

    Row {
        id: keyRow

        x: control.width - control.edge - width - (control.suffix !== "" ? unit.width + Theme.space.sm : 0)
        y: (control.height - control.messageHeight - height) / 2
        visible: control.keys.length > 0
        spacing: Theme.size.kbdRowGap

        Repeater {
            model: control.keys

            delegate: Keycap {
                required property string modelData

                text: modelData
            }
        }
    }

    Text {
        id: message

        objectName: "fieldError"
        visible: control.hasError && control.showsMessage
        y: control.height - control.messageHeight + Theme.space.xs
        width: control.width
        textFormat: Text.PlainText
        text: control.errorText
        color: Theme.colors.textTertiary
        font: Theme.type.cap.font
        wrapMode: Text.Wrap

        Accessible.role: Accessible.StaticText
        Accessible.name: control.errorText
    }
}
