pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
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

    function say(text: string, icon: string, tone: string) {
        notice.iconName = icon
        notice.show(text, tone)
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
                const area = body.area
                const size = still.sourceSize
                if (!root.session.hasPicture || still.status !== Image.Ready || size.width <= 0 || size.height <= 0)
                    return area
                const fit = Math.min(area.width / size.width, area.height / size.height)
                return Qt.rect(area.x + (area.width - size.width * fit) / 2,
                               area.y + (area.height - size.height * fit) / 2,
                               size.width * fit, size.height * fit)
            }

            Item {
                id: card

                objectName: "alonePictureCard"
                x: body.pictureRect.x
                y: body.pictureRect.y
                width: body.pictureRect.width
                height: body.pictureRect.height
                visible: root.session.hasPicture && still.status === Image.Ready
                layer.enabled: visible
                layer.effect: MultiEffect {
                    maskEnabled: true
                    maskSource: cardMask
                }

                Rectangle {
                    anchors.fill: parent
                    color: Theme.colors.videoBackdrop
                }

                Image {
                    id: still

                    anchors.fill: parent
                    source: root.session.picture
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                }
            }

            Rectangle {
                id: cardMask

                x: card.x
                y: card.y
                width: card.width
                height: card.height
                radius: Theme.radius.pictureCard
                layer.enabled: true
                visible: false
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
                    onNotify: (message, icon) => root.say(message, icon, "info")
                    onLeaveAlone: root.finish()
                }
            }

            Chip {
                objectName: "aloneShotNote"
                x: body.area.x + Theme.space.md + Theme.space.xxs
                y: body.area.y + Theme.space.md + Theme.space.xxs
                visible: root.session.hasPicture && root.session.pictureNote !== ""
                         && !(body.keymap !== null && (body.keymap.logicShown || body.keymap.visionShown))
                iconName: "image"
                text: root.session.pictureNote
            }

            AiCorner {
                objectName: "aloneAiCorner"
                window: body.keymap !== null && body.keymap.visionShown ? "vision"
                        : body.keymap !== null && body.keymap.logicShown ? "logic"
                        : "editor"
                editorUnsaved: body.keymap !== null && body.keymap.unsaved
                context: ({
                    app: root.session.gamePackage,
                    profile: root.session.profileId,
                    profileName: root.session.profileName,
                    selection: body.keymap !== null ? body.keymap.selectionText : "",
                    blueprint: body.keymap !== null && body.keymap.logicShown && body.keymap.logicView !== null
                               && body.keymap.logicView.blueprintDocument !== null
                               ? body.keymap.logicView.blueprintDocument.path : ""
                })
            }

            Connections {
                target: root.session

                function onProblem(text: string) {
                    root.say(text, "triangle-alert", "bad")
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
        readonly property UnsavedChanges changes: UnsavedChanges {
            summary: leaveDialog.summary
        }
        subtitle: leaveDialog.changes.text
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
