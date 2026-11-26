pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Window {
    id: root

    required property ProfileEditSession session
    readonly property KeymapEditor keymap: keymapLoader.item as KeymapEditor
    readonly property rect area: root.keymap !== null ? root.keymap.view
                                                      : Qt.rect(0, titleBarItem.height + Theme.size.workbenchBar,
                                                                root.width, root.height - titleBarItem.height
                                                                - Theme.size.workbenchBar)
    readonly property rect pictureRect: {
        if (!root.session.hasPicture || still.status !== Image.Ready)
            return root.area
        return Qt.rect(root.area.x + (root.area.width - still.paintedWidth) / 2,
                       root.area.y + (root.area.height - still.paintedHeight) / 2,
                       still.paintedWidth, still.paintedHeight)
    }

    objectName: "profileEditWindow"
    width: Theme.size.editWindowWidth
    height: Theme.size.editWindowHeight
    minimumWidth: Theme.size.windowMinWidth
    minimumHeight: Theme.size.windowMinHeight
    visible: false
    title: qsTr("%1 — Edit profile").arg(root.session.profileName)
    color: Theme.glass.base

    onClosing: close => {
        if (!root.session.dirty)
            return
        close.accepted = false
        leaveDialog.open()
    }
    onVisibleChanged: {
        if (!root.visible)
            Qt.callLater(root.destroy)
    }

    AmbientBackdrop {
        z: -1
        anchors.fill: parent
    }

    WindowChrome {
        id: chrome

        window: root
        titleBar: titleBarItem
        minimizeButton: titleBarItem.minimizeButton
        maximizeButton: titleBarItem.maximizeButton
        closeButton: titleBarItem.closeButton
        darkMode: Theme.dark
    }

    TitleBar {
        id: titleBarItem

        window: root
        searchShown: false
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
    }

    Item {
        x: root.area.x
        y: root.area.y
        width: root.area.width
        height: root.area.height

        Rectangle {
            anchors.fill: parent
            color: Theme.colors.videoBackdrop
            visible: root.session.hasPicture
        }

        Image {
            id: still

            anchors.fill: parent
            source: root.session.picture
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            visible: root.session.hasPicture
        }
    }

    Loader {
        id: keymapLoader

        anchors.fill: parent
        sourceComponent: KeymapEditor {
            serial: ""
            editor: root.session.editor
            alone: root.session
            picture: root.pictureRect
            noPicture: !root.session.hasPicture
            barTop: titleBarItem.height
            onNotify: (message, icon) => notice.show(message, "info")
            onLeaveAlone: root.visible = false
        }
    }

    Chip {
        objectName: "aloneShotNote"
        x: root.area.x + Theme.space.md + Theme.space.xxs
        y: root.area.y + Theme.space.md + Theme.space.xxs
        visible: root.session.hasPicture && root.session.pictureNote !== ""
                 && !(root.keymap !== null && root.keymap.logicShown)
        iconName: "image"
        text: root.session.pictureNote
    }

    Dialog {
        id: leaveDialog

        property var summary: ({})

        objectName: "aloneUnsavedDialog"
        title: qsTr("Save the changes to %1?").arg(root.session.profileName)
        acceptText: qsTr("Save")
        alternativeText: qsTr("Don't save")
        rejectText: qsTr("Keep editing")
        onAboutToShow: leaveDialog.summary = root.session.editor !== null ? root.session.editor.unsavedChanges() : ({})
        onAccepted: {
            if (root.session.save())
                root.visible = false
        }
        onAlternativeChosen: {
            root.session.discard()
            root.visible = false
        }

        Text {
            width: parent.width
            visible: text !== ""
            textFormat: Text.PlainText
            text: [(leaveDialog.summary.keys ?? 0) > 0 ? qsTr("%n key(s) changed", "", leaveDialog.summary.keys) : "",
                   (leaveDialog.summary.logicFiles ?? 0) > 0
                   ? qsTr("%n logic file(s) changed", "", leaveDialog.summary.logicFiles) : ""]
                  .filter(part => part !== "").join(" · ")
            color: Theme.colors.textSecondary
            font: Theme.type.body.font
            wrapMode: Text.Wrap
        }
    }

    Connections {
        target: root.session

        function onProblem(text: string) {
            notice.show(text, "bad")
        }
    }

    Toast {
        id: notice
    }

    Component.onCompleted: {
        chrome.attach()
        root.visible = true
    }
}
