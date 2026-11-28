import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Card {
    id: card

    property string title
    property string note
    property string info
    property string iconName
    property string iconPath
    property string tone
    property bool custom: false
    property bool built: true
    default property alias rows: list.data
    property alias actions: actionRow.data
    readonly property int inset: Theme.size.settingRowPaddingH
    readonly property bool hasIcon: card.iconName !== "" || card.iconPath !== ""
    readonly property var settingRows: {
        const found = []
        for (let i = 0; i < list.children.length; ++i) {
            const row = list.children[i] as SettingRow
            if (row !== null)
                found.push(row)
        }
        return found
    }
    readonly property bool matched: card.built && settingRows.some(row => row.matched)
    readonly property bool restorable: card.built && !SettingsCatalog.searching
                                      && settingRows.some(row => row.matched && row.changed)
    readonly property bool shown: card.custom ? card.built && !SettingsCatalog.searching : card.matched

    function restoreAll() {
        const changed = settingRows.filter(row => row.matched && row.changed)
        const own = changed.filter(row => !row.extension).map(row => row.path)
        if (own.length > 0)
            SettingsCatalog.restoreDefaults(own, card.title)
        for (const row of changed) {
            if (row.extension)
                row.restore()
        }
    }

    width: parent ? parent.width : implicitWidth
    visible: card.shown
    padding: 0
    horizontalPadding: 0

    Column {
        width: parent.width

        Item {
            visible: card.title !== "" && !SettingsCatalog.searching
            width: parent.width
            height: Theme.space.md + Theme.space.xxs + Theme.size.tileSmall + Theme.space.sm + Theme.space.xxs

            Tile {
                id: tile

                x: card.inset
                y: Theme.space.md + Theme.space.xxs
                visible: card.hasIcon
                small: true
                iconName: card.iconName
                iconPath: card.iconPath
                tone: card.tone
            }

            Text {
                id: heading

                objectName: "heading"
                anchors.left: card.hasIcon ? tile.right : parent.left
                anchors.leftMargin: card.hasIcon ? Theme.space.sm + Theme.space.xxs : card.inset
                anchors.verticalCenter: tile.verticalCenter
                textFormat: Text.PlainText
                text: card.title
                color: Theme.colors.textPrimary
                font: Theme.type.groupTitle.font
                Accessible.role: Accessible.Heading
                Accessible.name: card.title
            }

            InfoButton {
                id: headingInfo

                anchors.left: heading.right
                anchors.leftMargin: Theme.space.xs
                anchors.verticalCenter: tile.verticalCenter
                visible: card.info !== ""
                title: card.title
                info: card.info
            }

            Text {
                objectName: "note"
                anchors.left: headingInfo.visible ? headingInfo.right : heading.right
                anchors.leftMargin: Theme.space.sm + Theme.space.xxs
                anchors.right: tools.left
                anchors.rightMargin: Theme.space.sm + Theme.space.xxs
                anchors.verticalCenter: tile.verticalCenter
                visible: card.note !== ""
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: card.note
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            Row {
                id: tools

                anchors.right: parent.right
                anchors.rightMargin: card.inset
                anchors.verticalCenter: tile.verticalCenter
                spacing: Theme.space.sm

                Row {
                    id: actionRow

                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.space.sm
                }

                Button {
                    id: restore

                    objectName: "restoreGroup"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: card.restorable
                    tone: "ghost"
                    tiny: true
                    iconName: "reset"
                    text: SettingsCatalog.device === "" ? qsTr("Restore defaults") : qsTr("Back to global defaults")
                    Accessible.name: card.title === "" ? text
                                     : SettingsCatalog.device === "" ? qsTr("Restore the defaults of %1").arg(card.title)
                                     : qsTr("Put %1 back to the global defaults").arg(card.title)
                    onClicked: card.restoreAll()
                }
            }
        }

        Column {
            id: list

            width: parent.width
        }
    }
}
