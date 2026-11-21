pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons

Item {
    id: panel

    property var references: ({})

    readonly property var rows: references.rows ?? []
    readonly property int found: references.count ?? 0
    readonly property string name: references.name ?? ""
    readonly property bool profile: (references.scope ?? "blueprint") === "profile"
    readonly property bool textMode: (references.mode ?? "") === "text"
    readonly property string query: references.query ?? ""

    signal scopeChosen(bool whole)
    signal rowChosen(string file, string page, string node)
    signal textSearched(string query)
    signal closed()

    function focusSearch() {
        if (panel.textMode)
            search.forceActiveFocus(Qt.ShortcutFocusReason)
    }

    onQueryChanged: {
        if (search.text !== panel.query)
            search.text = panel.query
    }

    objectName: "blueprintReferences"

    Rectangle {
        id: head

        width: parent.width
        height: Theme.size.tab + (panel.textMode ? Theme.space.xs + Theme.size.search : 0)
        color: Theme.colors.bgRaised

        Row {
            id: headRow

            x: Theme.space.lg
            y: Math.round((Theme.size.tab - height) / 2)
            height: Theme.size.tab
            spacing: Theme.space.md

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: "link"
                size: Theme.size.iconSmall
                color: Theme.colors.accentText
            }

            Text {
                objectName: "referencesTitle"

                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                elide: Text.ElideRight
                width: Math.max(0, Math.min(implicitWidth, panel.width / 2 - Theme.space.xxl))
                text: {
                    if (panel.textMode) {
                        if (panel.query === "")
                            return qsTr("Find in all blueprints")
                        return panel.found > 0 ? qsTr("%n block(s) match %1", "", panel.found).arg(panel.query)
                                               : qsTr("No block matches %1").arg(panel.query)
                    }
                    return panel.found > 0 ? qsTr("%n reference(s) to %1", "", panel.found).arg(panel.name)
                                           : qsTr("No references to %1").arg(panel.name)
                }
                color: Theme.colors.textPrimary
                font.pixelSize: Theme.type.label.size
                font.weight: Font.DemiBold

                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
        }

        SegmentedControl {
            id: scope

            objectName: "referencesScope"
            visible: !panel.textMode
            anchors.right: closeButton.left
            anchors.rightMargin: Theme.space.sm
            y: Math.round((Theme.size.tab - height) / 2)
            model: [qsTr("This blueprint"), qsTr("All blueprints of this profile")]
            currentIndex: panel.profile ? 1 : 0
            onActivated: index => panel.scopeChosen(index === 1)
        }

        ToolbarButton {
            id: closeButton

            objectName: "closeReferences"
            anchors.right: parent.right
            anchors.rightMargin: Theme.space.sm
            y: Math.round((Theme.size.tab - height) / 2)
            iconName: "x"
            text: qsTr("Close")
            onClicked: panel.closed()
        }

        SearchField {
            id: search

            objectName: "referencesSearch"
            visible: panel.textMode
            x: Theme.space.lg
            y: Theme.size.tab + Theme.space.xxs
            width: parent.width - 2 * x
            placeholderText: qsTr("Find a title, a note or a name in every blueprint")
            Accessible.name: qsTr("Find in all blueprints")
            onTextChanged: {
                if (search.text !== panel.query)
                    panel.textSearched(search.text)
            }
        }

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: Theme.size.stroke
            color: Theme.colors.strokeSubtle
        }
    }

    ListView {
        id: list

        objectName: "blueprintReferenceRows"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: head.bottom
        anchors.bottom: parent.bottom
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: panel.rows

        delegate: Rectangle {
            id: line

            required property var modelData
            readonly property string where: {
                if (!panel.profile)
                    return String(line.modelData.pageTitle ?? "")
                return String(line.modelData.fileName ?? "") + " \u00B7 " + String(line.modelData.pageTitle ?? "")
            }

            objectName: "blueprintReferenceRow"
            width: ListView.view.width
            height: Theme.size.listItem
            color: lineHover.hovered ? Theme.colors.stateHover : "transparent"

            Accessible.role: Accessible.ListItem
            Accessible.name: {
                const parts = [line.where, String(line.modelData.title ?? ""), String(line.modelData.detail ?? "")]
                return parts.filter(part => part !== "").join(" \u00B7 ")
            }

            HoverHandler {
                id: lineHover

                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                onTapped: panel.rowChosen(String(line.modelData.file ?? ""), String(line.modelData.page ?? ""),
                                          String(line.modelData.node ?? ""))
            }

            Text {
                id: place

                x: Theme.space.lg
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, line.width / 3)
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
                text: line.where
                color: line.modelData.here === true ? Theme.colors.textTertiary : Theme.colors.textSecondary
                font.family: Theme.type.monoFamily
                font.pixelSize: Theme.type.caption.size
            }

            Text {
                anchors.left: place.right
                anchors.leftMargin: Theme.space.md
                anchors.right: kind.left
                anchors.rightMargin: Theme.space.md
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                elide: Text.ElideRight
                text: line.modelData.title ?? ""
                color: Theme.colors.textPrimary
                font.pixelSize: Theme.type.label.size
            }

            Text {
                id: kind

                anchors.right: parent.right
                anchors.rightMargin: Theme.space.lg
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: line.modelData.detail ?? ""
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.caption.size
            }
        }
    }

    Text {
        objectName: "blueprintReferencesEmpty"
        anchors.centerIn: list
        width: Math.max(0, Math.min(list.width - 2 * Theme.space.xxl, implicitWidth))
        visible: list.count === 0
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        text: panel.textMode
              ? (panel.query === "" ? qsTr("Type to find a block in every blueprint of this profile")
                                    : qsTr("Nothing in this profile matches %1").arg(panel.query))
              : panel.profile ? qsTr("Nothing in this profile uses %1").arg(panel.name)
                              : qsTr("Nothing in this blueprint uses %1").arg(panel.name)
        color: Theme.colors.textTertiary
        font.pixelSize: Theme.type.label.size

        Accessible.role: Accessible.StaticText
        Accessible.name: text
    }
}
