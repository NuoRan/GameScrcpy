pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

T.Popup {
    id: popup

    readonly property PopupFollower follower: PopupFollower {
        target: popup
        dismissible: true
        pressOutside: PopupFollower.Closes
    }

    focus: true
    modal: !popup.follower.passesInput
    dim: false
    closePolicy: T.Popup.CloseOnEscape

    property var entry: null
    property real windowWidth: 0
    property real wantedLeft: 0
    property real windowHeight: 0
    property real wantedTop: 0

    readonly property real room: popup.windowWidth > 0
                                 ? Math.max(0, popup.windowWidth - 2 * Theme.space.sm) : Theme.size.extensionPanel
    readonly property real placedLeft: popup.windowWidth > 0
                                       ? Math.max(Theme.space.sm, Math.min(popup.wantedLeft,
                                                              popup.windowWidth - popup.width - Theme.space.sm))
                                       : popup.wantedLeft
    readonly property real roomHeight: popup.windowHeight > 0
                                       ? Math.max(0, popup.windowHeight - popup.wantedTop - Theme.space.sm)
                                       : Theme.size.extensionPanelMax

    function drawn(): bool {
        const tree = popup.entry !== null ? ExtensionPanels.tree(popup.entry.key) : null
        return tree !== undefined && tree !== null
    }

    function openFor(wanted: var) {
        popup.entry = wanted
        if (popup.drawn())
            popup.open()
    }

    objectName: "extensionToolbarPopup"
    width: Math.min(Theme.size.extensionPanel, popup.room)
    implicitHeight: implicitContentHeight + topPadding + bottomPadding
    height: Math.min(popup.implicitHeight, Theme.size.extensionPanelMax, popup.roomHeight)
    padding: Theme.space.xs
    margins: Theme.space.sm

    background: PopupSurface {}

    contentItem: UiPanelBlock {
        objectName: "extensionToolbarPanel"
        entry: popup.entry
        shown: popup.visible
    }

    Connections {
        target: ExtensionPanels

        function onTreeChanged(key: string) {
            if (popup.visible && popup.entry !== null && key === popup.entry.key && !popup.drawn())
                popup.close()
        }

        function onCloseRequested(key: string) {
            if (popup.entry !== null && key === popup.entry.key)
                popup.close()
        }
    }
}
