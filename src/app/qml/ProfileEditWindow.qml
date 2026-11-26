pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Window {
    id: root

    required property ProfileEditSession session
    readonly property KeymapEditor keymap: keymapLoader.item as KeymapEditor
    readonly property int toolsRoom: root.keymap !== null ? root.keymap.toolsRoom : 0
    readonly property rect pictureRect: {
        if (!root.session.hasPicture || still.status !== Image.Ready)
            return Qt.rect(area.x, area.y, area.width, area.height)
        return Qt.rect(area.x + (area.width - still.paintedWidth) / 2, area.y + (area.height - still.paintedHeight) / 2,
                       still.paintedWidth, still.paintedHeight)
    }

    objectName: "profileEditWindow"
    width: 1280
    height: 800
    minimumWidth: 960
    minimumHeight: 600
    visible: false
    title: qsTr("%1 — Edit key mapping").arg(root.session.profileName)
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
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top

        Row {
            anchors.centerIn: parent
            spacing: Theme.space.sm

            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: text !== ""
                textFormat: Text.PlainText
                text: root.session.hasPicture ? root.session.pictureNote : ""
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.caption.size
            }

            Repeater {
                model: root.session.phones

                delegate: Button {
                    required property var modelData

                    objectName: "applyAloneTo"
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    iconName: "smartphone"
                    text: qsTr("Apply to %1").arg(modelData.name)
                    onClicked: {
                        if (root.session.applyTo(modelData.serial))
                            root.close()
                    }
                }
            }
        }
    }

    Item {
        id: area

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: titleBarItem.bottom
        anchors.bottom: parent.bottom
        anchors.topMargin: Theme.size.workbenchBar
        anchors.leftMargin: root.keymap !== null && root.keymap.libraryShown ? Theme.size.componentLibrary : 0
        anchors.rightMargin: root.keymap !== null && root.keymap.trying ? 0 : Theme.size.workbenchSidebar
        anchors.bottomMargin: root.toolsRoom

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
            font.pixelSize: Theme.type.body.size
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
