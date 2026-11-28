import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons

FocusScope {
    id: field

    property bool compact: false
    property alias text: editor.text
    readonly property alias input: editor
    readonly property bool searching: editor.activeFocus
    readonly property string placeholderText: qsTr("Search commands, settings, profiles and phones")

    signal opened()
    signal expandRequested()
    signal keyPressed(var event)

    function activate() {
        if (field.compact)
            field.expandRequested()
        else
            field.begin()
    }

    function begin() {
        editor.forceActiveFocus(Qt.ShortcutFocusReason)
        field.opened()
    }

    objectName: "globalSearchField"
    implicitHeight: Theme.size.searchHeight
    implicitWidth: compact ? Theme.size.searchHeight : Theme.size.searchMax
    activeFocusOnTab: false

    Accessible.role: field.compact ? Accessible.Button : Accessible.EditableText
    Accessible.name: field.placeholderText
    Accessible.searchEdit: !field.compact
    Accessible.onPressAction: field.activate()

    Rectangle {
        anchors.fill: parent
        radius: Theme.radius.md
        color: field.compact ? (hover.hovered ? Theme.colors.stateHover : "transparent") : Theme.glass.well
        border.width: field.compact ? 0 : Theme.size.stroke
        border.color: Theme.glass.wellStroke
    }

    HoverHandler {
        id: hover

        cursorShape: field.compact ? Qt.PointingHandCursor : Qt.IBeamCursor
    }

    TapHandler {
        onTapped: field.activate()
    }

    Icon {
        id: lens

        x: field.compact ? (field.width - width) / 2 : Theme.size.searchLeft
        anchors.verticalCenter: parent.verticalCenter
        name: "search"
        color: Theme.colors.textTertiary
    }

    TextInput {
        id: editor

        objectName: "globalSearchInput"
        visible: !field.compact
        anchors.left: lens.right
        anchors.leftMargin: Theme.space.sm
        anchors.right: keys.showKeys ? keys.left : parent.right
        anchors.rightMargin: keys.showKeys ? Theme.space.sm : Theme.size.searchRight
        anchors.verticalCenter: parent.verticalCenter
        clip: true
        color: Theme.colors.textTertiary
        selectionColor: Theme.colors.accentLine
        selectedTextColor: Theme.colors.textPrimary
        font: Theme.type.small.font
        selectByMouse: true
        onActiveFocusChanged: {
            if (activeFocus)
                field.opened()
        }
        Keys.onPressed: event => field.keyPressed(event)

        Text {
            anchors.fill: parent
            visible: editor.length === 0 && editor.preeditText === ""
            textFormat: Text.PlainText
            text: field.placeholderText
            font: editor.font
            color: Theme.colors.textTertiary
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }

    Row {
        id: keys

        anchors.right: parent.right
        anchors.rightMargin: Theme.size.searchRight
        anchors.verticalCenter: parent.verticalCenter
        readonly property bool showKeys: !field.compact && editor.length === 0
        visible: showKeys
        spacing: Theme.size.kbdRowGap

        Keycap {
            text: "Ctrl"
        }

        Keycap {
            text: "K"
        }
    }
}
