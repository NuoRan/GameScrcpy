pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Window {
    id: root

    required property VisionWorkbench bench
    readonly property string helpTopic: "scripts"
    property bool leaving: false

    objectName: "visionWorkbenchWindow"
    width: Theme.size.editWindowWidth
    height: Theme.size.editWindowHeight
    minimumWidth: Theme.size.windowMinWidth
    minimumHeight: Theme.size.windowMinHeight
    visible: false
    title: root.bench.draft ? qsTr("%1 — Vision resources (AI draft)").arg(root.bench.profileName)
                            : qsTr("%1 — Vision resources").arg(root.bench.profileName)
    color: Theme.glass.base

    AmbientBackdrop {
        z: -1
        anchors.fill: parent
        frostSource: true
    }

    Connections {
        target: root.bench

        function onCloseWantedChanged() {
            if (root.bench.closeWanted)
                unsaved.open()
        }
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

    onClosing: close => {
        if (root.leaving || root.bench.saved)
            return
        close.accepted = false
        unsaved.open()
    }

    VisionStage {
        id: stage

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: titleBarItem.bottom
        anchors.bottom: parent.bottom
        bench: root.bench
        onNotice: (text, tone) => toast.show(text, tone)
        onSaveWanted: root.bench.save()

        barContent: [
            Row {
                id: titleRow

                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Tile {
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    iconName: "layers"
                    tone: "slate"
                }

                Text {
                    objectName: "benchName"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, Math.max(0, modeSwitch.x - Theme.space.lg - saveState.width
                                                            - (draftChip.visible ? draftChip.width + titleRow.spacing : 0)
                                                            - Theme.size.tileSmall - 3 * titleRow.spacing))
                    textFormat: Text.PlainText
                    text: root.bench.profileName
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font: Theme.type.head.font
                }

                Text {
                    id: saveState

                    objectName: "saveState"
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: root.bench.saved ? qsTr("Saved") : qsTr("Not saved")
                    color: root.bench.problem !== "" ? Theme.colors.warningText : Theme.colors.textTertiary
                    font: Theme.type.cap.font

                    Tooltip {
                        text: root.bench.problem
                        wanted: root.bench.problem !== "" && saveHover.hovered
                    }

                    HoverHandler {
                        id: saveHover
                    }
                }

                Chip {
                    id: draftChip

                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.bench.draft
                    tone: "warn"
                    iconName: "sparkles"
                    text: qsTr("AI draft")
                }
            },
            SegmentedControl {
                id: modeSwitch

                objectName: "modeSwitch"
                anchors.verticalCenter: parent.verticalCenter
                x: Math.max(titleRow.width + Theme.space.lg,
                            Math.min((parent.width - width) / 2, actions.x - width - Theme.space.lg))
                small: true
                model: [{ text: qsTr("Picture"), icon: "image" }, { text: qsTr("Logic"), icon: "workflow" },
                        { text: qsTr("Vision"), icon: "scan" }]
                currentIndex: 2
                Accessible.name: qsTr("Edit the picture, the logic or the vision resources")
                onActivated: index => {
                    if (index === 2)
                        return
                    modeSwitch.currentIndex = 2
                    if (root.bench.phone === "") {
                        toast.show(qsTr("Choose a phone to edit the picture or the logic"), "bad")
                        return
                    }
                    if (!DeviceManager.editProfile(root.bench.phone, root.bench.profileId)) {
                        toast.show(qsTr("Could not open %1 in the editor").arg(root.bench.profileName), "bad")
                        return
                    }
                    root.close()
                }
            },
            Row {
                id: actions

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Select {
                    id: phoneSelect

                    function chosen(): int {
                        return root.bench.phones.findIndex(phone => phone.serial === root.bench.phone)
                    }

                    objectName: "phoneSelect"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.bench.phones.length > 1
                    width: Theme.size.selectWidth
                    dense: true
                    model: root.bench.phones.map(phone => phone.name)
                    currentIndex: phoneSelect.chosen()
                    Accessible.name: qsTr("Phone")
                    onActivated: index => root.bench.setPhone(root.bench.phones[index].serial)
                }

                ToolbarButton {
                    objectName: "undo"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "undo"
                    text: qsTr("Undo")
                    shortcut: "Ctrl+Z"
                    enabled: root.bench.canUndo
                    onClicked: root.bench.undo()
                }

                ToolbarButton {
                    objectName: "redo"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "redo"
                    text: qsTr("Redo")
                    shortcut: "Ctrl+Y"
                    enabled: root.bench.canRedo
                    onClicked: root.bench.redo()
                }

                Button {
                    objectName: "visionSave"
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    text: qsTr("Save")
                    enabled: !root.bench.saved || root.bench.problem !== ""
                    onClicked: root.bench.save()
                }

                Button {
                    objectName: "visionDone"
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    tone: "primary"
                    text: qsTr("Done")
                    onClicked: {
                        if (root.bench.saved || root.bench.save())
                            root.close()
                    }
                }

                ToolbarButton {
                    id: barMore

                    objectName: "visionMore"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "dots"
                    text: qsTr("More")
                    onClicked: barMenu.open()

                    Menu {
                        id: barMenu

                        x: barMore.width - width
                        y: barMore.height + Theme.space.xs

                        MenuItem {
                            objectName: "zoomIn"
                            iconName: "plus"
                            text: qsTr("Zoom in")
                            shortcut: "Ctrl+="
                            enabled: stage.zoom < stage.zoomSteps[stage.zoomSteps.length - 1]
                            onTriggered: stage.zoomStep(1)
                        }

                        MenuItem {
                            objectName: "zoomOut"
                            iconName: "minus"
                            text: qsTr("Zoom out")
                            shortcut: "Ctrl+-"
                            enabled: stage.zoom > stage.zoomSteps[0]
                            onTriggered: stage.zoomStep(-1)
                        }

                        MenuItem {
                            objectName: "zoomLevel"
                            iconName: "fit"
                            text: qsTr("Fit the picture")
                            shortcut: qsTr("%1%").arg(Math.round(stage.zoom * 100))
                            onTriggered: stage.zoomTo(1)
                        }
                    }
                }
            }
        ]
    }

    Toast {
        id: toast
    }

    Dialog {
        id: unsaved

        objectName: "unsavedDialog"
        title: qsTr("Save the changes before closing?")
        acceptText: qsTr("Save")
        alternativeText: qsTr("Don't save")
        rejectText: qsTr("Cancel")
        onAccepted: {
            if (!root.bench.save())
                return
            root.bench.keepOpen()
            root.leaving = true
            root.close()
        }
        onAlternativeChosen: {
            root.bench.discardChanges()
            root.leaving = true
            root.close()
        }
        onRejected: {
            root.bench.keepOpen()
            DeviceManager.cancelPendingQuit()
        }

        Text {
            width: parent.width
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: root.bench.problem !== "" ? root.bench.problem
                                            : qsTr("The changes to the pictures in res/ are not saved yet.")
            color: Theme.colors.textSecondary
            font: Theme.type.body.font
        }
    }

    AiCorner {
        objectName: "visionAiCorner"
        window: "vision"
        bubbleBottom: Theme.size.aiBubbleInset
        context: ({
            serial: root.bench.phone,
            profile: root.bench.profileId,
            profileName: root.bench.profileName,
            selection: root.bench.selectedKind !== "" ? root.bench.selectedKind + " " + root.bench.selectedName : ""
        })
    }

    Component.onCompleted: chrome.attach()
}
