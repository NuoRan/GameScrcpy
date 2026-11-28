pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Window {
    id: root

    required property ProfileEditSession session
    property bool finished: false

    function finish() {
        root.finished = true
        root.visible = false
        Qt.callLater(root.destroy)
    }

    objectName: "profileEditWindow"
    width: Theme.size.editWindowWidth
    height: Theme.size.editWindowHeight
    minimumWidth: Theme.size.windowMinWidth
    minimumHeight: Theme.size.windowMinHeight
    visible: false
    title: root.finished ? "" : qsTr("%1 — Edit profile").arg(root.session.profileName)
    color: Theme.glass.base

    onClosing: close => {
        if (root.finished || !root.session.dirty)
            return
        close.accepted = false
        leaveDialog.open()
    }
    onVisibleChanged: {
        if (!root.visible && !root.finished)
            root.finish()
    }

    AmbientBackdrop {
        z: -1
        anchors.fill: parent
        frostSource: true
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

    Loader {
        id: content

        anchors.fill: parent
        active: !root.finished
        sourceComponent: Item {
            id: body

            readonly property KeymapEditor keymap: keymapLoader.item as KeymapEditor
            readonly property rect area: body.keymap !== null ? body.keymap.view
                                                              : Qt.rect(0, titleBarItem.height + Theme.size.workbenchBar,
                                                                        root.width, root.height - titleBarItem.height
                                                                        - Theme.size.workbenchBar)
            readonly property rect pictureRect: {
                if (!root.session.hasPicture || still.status !== Image.Ready)
                    return body.area
                return Qt.rect(body.area.x + (body.area.width - still.paintedWidth) / 2,
                               body.area.y + (body.area.height - still.paintedHeight) / 2,
                               still.paintedWidth, still.paintedHeight)
            }

            Item {
                x: body.area.x
                y: body.area.y
                width: body.area.width
                height: body.area.height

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
                    picture: body.pictureRect
                    noPicture: !root.session.hasPicture
                    barTop: titleBarItem.height
                    onNotify: (message, icon) => notice.show(message, "info")
                    onLeaveAlone: root.finish()
                }
            }

            Chip {
                objectName: "aloneShotNote"
                x: body.area.x + Theme.space.md + Theme.space.xxs
                y: body.area.y + Theme.space.md + Theme.space.xxs
                visible: root.session.hasPicture && root.session.pictureNote !== ""
                         && !(body.keymap !== null && body.keymap.logicShown)
                iconName: "image"
                text: root.session.pictureNote
            }

            Connections {
                target: root.session

                function onProblem(text: string) {
                    notice.show(text, "bad")
                }
            }
        }
    }

    Dialog {
        id: leaveDialog

        property var summary: ({})

        objectName: "aloneUnsavedDialog"
        iconName: "save"
        tone: "slate"
        implicitWidth: Theme.size.unsavedDialog
        title: root.finished ? "" : qsTr("Save the changes to “%1”?").arg(root.session.profileName)
        subtitle: {
            const parts = [(leaveDialog.summary.keys ?? 0) > 0 ? qsTr("%n key(s)", "", leaveDialog.summary.keys) : "",
                           (leaveDialog.summary.logicFiles ?? 0) > 0
                           ? qsTr("%n logic file(s)", "", leaveDialog.summary.logicFiles) : ""].filter(part => part !== "")
            return parts.length > 0 ? qsTr("%1 changed").arg(parts.join(qsTr(", ", "list separator"))) : ""
        }
        acceptText: qsTr("Save")
        alternativeText: qsTr("Don't save")
        rejectText: qsTr("Keep editing")
        onAboutToShow: leaveDialog.summary = root.session.editor !== null ? root.session.editor.unsavedChanges() : ({})
        onAccepted: {
            if (root.session.save())
                root.finish()
        }
        onAlternativeChosen: {
            root.session.discard()
            root.finish()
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
