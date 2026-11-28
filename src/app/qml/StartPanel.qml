pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

T.Popup {
    id: panel

    readonly property PopupFollower follower: PopupFollower {
        target: panel
        dismissible: true
        holdsInput: true
    }

    property string serial
    property string game
    property bool offered: false
    property bool portrait: false
    property string failure
    readonly property var community: game === "" ? []
                                     : ProfileLibrary.entries.filter(entry => entry.readOnly && entry.error === ""
                                                                     && entry.app === panel.game)
    readonly property var target: {
        const mirrors = DeviceManager.mirrors
        if (serial !== "")
            return mirrors.find(mirror => mirror.serial === panel.serial) ?? null
        const free = mirrors.filter(mirror => (mirror.editingId ?? "") === "" && (mirror.previewId ?? "") === "")
        return free.find(mirror => panel.game !== "" && mirror.app === panel.game) ?? free[0] ?? null
    }
    readonly property real gap: Theme.space.sm
    readonly property real cellWidth: (layout.width - gap) / 2

    signal templateRequested()
    signal draftRequested()
    signal communityRequested(string id)
    signal importRequested()
    signal created(string id, bool editing)
    signal focusReleased()

    function startBlank(ai: bool) {
        panel.failure = ""
        const id = ProfileLibrary.createFromTemplate("blank",
                                                     panel.freeName(qsTr("New profile", "name of a new blank profile")),
                                                     panel.game, panel.portrait)
        if (id === "") {
            panel.failure = qsTr("The profile could not be created.")
            return
        }
        const device = panel.target
        const editing = device !== null && DeviceManager.editProfile(device.serial, id)
        if (editing && ai)
            DeviceManager.showAssistant(device.serial)
        panel.created(id, editing)
    }

    function startDraft() {
        panel.draftRequested()
    }

    function freeName(base: string): string {
        const taken = ProfileLibrary.entries.map(entry => entry.name)
        if (!taken.includes(base))
            return base
        for (let number = 2; ; ++number) {
            const candidate = base + " " + number
            if (!taken.includes(candidate))
                return candidate
        }
    }

    implicitWidth: Theme.size.startPanel
    implicitHeight: head.y + head.height + layout.implicitHeight + Theme.size.dialogBodyTop + Theme.space.lg

    padding: 0
    focus: true
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside

    onAboutToHide: {
        const focused = panel.contentItem.Window.window?.activeFocusItem ?? null
        let walk = focused
        while (walk !== null) {
            if (walk === panel.contentItem) {
                panel.focusReleased()
                break
            }
            walk = walk.parent
        }
    }

    background: PopupSurface {
        radius: Theme.radius.xxl
    }

    contentItem: Item {
        Accessible.role: Accessible.Grouping
        Accessible.name: title.text

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onPressed: panel.contentItem.forceActiveFocus(Qt.MouseFocusReason)
            onWheel: wheel => {
                wheel.accepted = true
            }
        }

        Item {
            id: head

            x: Theme.size.dialogPadding
            y: Theme.size.dialogHeadTop
            width: panel.width - 2 * Theme.size.dialogPadding
            height: gameTile.height + Theme.size.dialogHeadBottom

            Tile {
                id: gameTile

                large: true
                iconName: "layers"
                tone: "orange"
            }

            Text {
                id: title

                objectName: "startTitle"
                anchors.left: gameTile.right
                anchors.leftMargin: Theme.space.md
                anchors.right: parent.right
                anchors.verticalCenter: gameTile.verticalCenter
                textFormat: Text.PlainText
                text: {
                    if (panel.offered && panel.game !== "")
                        return qsTr("%1 has no profile yet").arg(panel.game)
                    if (panel.game !== "")
                        return qsTr("New profile for %1").arg(panel.game)
                    return qsTr("New key mapping profile")
                }
                color: Theme.colors.textPrimary
                font: Theme.type.dialogTitle.font
                wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                maximumLineCount: 2
                elide: Text.ElideRight
            }
        }

        Column {
            id: layout

            x: Theme.size.dialogPadding
            anchors.top: head.bottom
            anchors.topMargin: Theme.size.dialogBodyTop
            width: panel.width - 2 * Theme.size.dialogPadding
            spacing: Theme.space.sm

            Grid {
                objectName: "startChoices"
                columns: 2
                spacing: panel.gap

                Choice {
                    objectName: "startTemplate"
                    glyph: "layout"
                    text: qsTr("From a template")
                    onClicked: panel.templateRequested()
                }

                Choice {
                    objectName: "startDraft"
                    glyph: "sparkles"
                    text: qsTr("AI draft")
                    onClicked: panel.startDraft()
                }

                Choice {
                    objectName: "startBlank"
                    glyph: "plus"
                    text: qsTr("Blank")
                    onClicked: panel.startBlank(false)
                }

                Choice {
                    id: communityChoice

                    objectName: "startCommunity"
                    glyph: "import"
                    text: qsTr("Import")
                    onClicked: {
                        if (panel.community.length > 0)
                            communityMenu.open()
                        else
                            panel.importRequested()
                    }

                    Menu {
                        id: communityMenu

                        objectName: "startCommunityMenu"
                        y: communityChoice.height + Theme.space.xs

                        MenuLabel {
                            text: qsTr("From installed extensions")
                        }

                        Instantiator {
                            model: panel.community

                            delegate: MenuItem {
                                required property var modelData

                                text: modelData.name
                                shortcut: modelData.extensionName
                                onTriggered: panel.communityRequested(modelData.id)
                            }

                            onObjectAdded: (index, object) => communityMenu.insertItem(index + 1, object as Item)
                            onObjectRemoved: (index, object) => communityMenu.removeItem(object as Item)
                        }

                        MenuSeparator {}

                        MenuItem {
                            objectName: "startImport"
                            iconName: "import"
                            text: qsTr("Import profile file…")
                            onTriggered: panel.importRequested()
                        }
                    }
                }
            }

            Text {
                objectName: "startFailure"
                width: parent.width
                visible: panel.failure !== ""
                textFormat: Text.PlainText
                text: panel.failure
                color: Theme.colors.dangerText
                font: Theme.type.cap.font
                wrapMode: Text.Wrap
            }
        }
    }

    component Choice: T.AbstractButton {
        id: choice

        property string glyph

        width: panel.cellWidth
        implicitHeight: Theme.size.startChoice
        padding: Theme.space.md
        hoverEnabled: true
        focusPolicy: Qt.TabFocus
        Accessible.name: text

        background: Item {
            Card {
                anchors.fill: parent
                padding: 0
            }

            StateLayer {
                anchors.fill: parent
                radius: Theme.radius.lg
                hovered: choice.hovered
                pressed: choice.down
            }

            FocusRing {
                visible: choice.visualFocus
                baseRadius: Theme.radius.lg
            }
        }

        contentItem: Row {
            spacing: Theme.space.sm + Theme.space.xxs

            Tile {
                anchors.verticalCenter: parent.verticalCenter
                small: true
                iconName: choice.glyph
                tone: "slate"
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: choice.text
                color: Theme.colors.textPrimary
                font: Theme.type.label.font
                elide: Text.ElideRight
            }
        }
    }
}
