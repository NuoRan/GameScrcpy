pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Window {
    id: root

    required property ScriptWorkbench bench
    readonly property string helpTopic: "scripts"
    property bool leaving: false
    readonly property LogicView logic: logicLoader.item as LogicView
    readonly property ScriptWorkbenchEditor currentEditor: root.logic !== null ? root.logic.currentEditor : null

    width: 1280
    height: 800
    minimumWidth: 960
    minimumHeight: 600
    visible: false
    title: (root.bench.dirtyCount > 0 ? "*" : "")
           + (root.bench.component !== "" ? qsTr("%1 — Component").arg(root.bench.name)
                                          : qsTr("%1 — Logic").arg(root.bench.name))
    color: Theme.glass.base

    onClosing: close => {
        if (root.leaving || root.bench.dirtyCount === 0)
            return
        close.accepted = false
        unsaved.open()
    }

    Shortcut {
        sequences: [StandardKey.Save]
        onActivated: root.bench.saveAll()
    }

    Shortcut {
        sequences: [StandardKey.Undo]
        enabled: root.logic !== null && root.logic.canUndo && !(root.activeFocusItem instanceof TextInput
                                                                || root.activeFocusItem instanceof TextEdit)
        onActivated: {
            if (root.logic !== null)
                root.logic.undo()
        }
    }

    Shortcut {
        sequences: [StandardKey.Redo, "Ctrl+Shift+Z"]
        enabled: root.logic !== null && root.logic.canRedo && !(root.activeFocusItem instanceof TextInput
                                                                || root.activeFocusItem instanceof TextEdit)
        onActivated: {
            if (root.logic !== null)
                root.logic.redo()
        }
    }

    RecordingPicker {
        id: recordingPicker

        objectName: "recordingPicker"
        onRecordingChosen: file => root.bench.runOnRecording(file)
    }

    AmbientBackdrop {
        id: ambience

        readonly property Backdrop origin: Backdrops.forWindow(root)

        objectName: "logicAmbience"
        z: -1
        anchors.fill: parent
        kind: origin !== null ? origin.kind : "studio"
        source: origin !== null ? origin.url : ""
        screenRect: origin !== null ? origin.monitor : Qt.rect(0, 0, 0, 0)
        brightest: origin !== null ? origin.brightness : -1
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
    }

    Workbench {
        id: frame

        objectName: "logicWindowBar"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: titleBarItem.bottom
        height: Theme.size.workbenchBar
        bodyShown: false
        barOnFrame: true

        barContent: [
            Row {
                id: titleRow

                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.md

                Text {
                    objectName: "profileName"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, Math.max(0, actions.x - Theme.space.lg - saveState.width
                                                            - titleRow.spacing))
                    textFormat: Text.PlainText
                    text: root.bench.name
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.body.size
                    font.weight: Font.DemiBold
                }

                Text {
                    id: saveState

                    objectName: "saveState"
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: root.bench.locked ? qsTr("Read only")
                                            : root.bench.dirtyCount > 0 ? qsTr("Not saved") : qsTr("Saved")
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                }
            },
            Row {
                id: actions

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.xs

                ToolbarButton {
                    objectName: "runAgain"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "play"
                    text: qsTr("Run")
                    Accessible.description: root.bench.runNote
                    enabled: root.bench.canRun
                    onClicked: root.bench.run()
                }

                ToolbarButton {
                    objectName: "runOnRecording"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "flask-conical"
                    text: qsTr("Run on a recording…")
                    enabled: root.bench.hasLogic && root.bench.task === "" && !root.bench.replaying
                    onClicked: recordingPicker.ask(root.bench.recordingsFolder())
                }

                ToolbarButton {
                    objectName: "recordRun"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "record"
                    visible: root.bench.task === "" && root.bench.component === ""
                    enabled: root.bench.canRecord || root.bench.recording
                    selected: root.bench.recording
                    text: root.bench.recording ? qsTr("Stop recording · %1").arg(root.bench.recordElapsed) : qsTr("Record a run")
                    Accessible.description: root.bench.recordWhy
                    onClicked: root.bench.toggleRecording()
                }

                ToolbarButton {
                    objectName: "runLastRecording"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "play"
                    visible: root.bench.lastRecording !== "" && !root.bench.recording
                    text: qsTr("Run on what was just recorded")
                    Accessible.description: root.bench.lastRecordingNote
                    enabled: !root.bench.replaying
                    onClicked: root.bench.runOnLatestRecording()
                }

                ToolbarButton {
                    objectName: "debug"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "activity"
                    visible: root.bench.task === ""
                    text: root.bench.debugging ? qsTr("Stop debugging") : qsTr("Debug")
                    selected: root.bench.debugging
                    onClicked: root.bench.debug(!root.bench.debugging)
                }

                ToolbarButton {
                    objectName: "undo"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "undo-2"
                    text: qsTr("Undo")
                    shortcut: "Ctrl+Z"
                    enabled: root.logic !== null && root.logic.canUndo
                    onClicked: {
                        if (root.logic !== null)
                            root.logic.undo()
                    }
                }

                ToolbarButton {
                    objectName: "redo"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "redo-2"
                    text: qsTr("Redo")
                    shortcut: "Ctrl+Y"
                    enabled: root.logic !== null && root.logic.canRedo
                    onClicked: {
                        if (root.logic !== null)
                            root.logic.redo()
                    }
                }

                Select {
                    id: phoneSelect

                    readonly property int chosen: root.bench.phones.findIndex(phone => phone.serial === root.bench.phone)

                    objectName: "phoneSelect"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.bench.component === ""
                    width: Theme.size.fieldWidth
                    enabled: count > 0
                    model: root.bench.phones
                    textRole: "name"
                    currentIndex: chosen
                    shownText: count > 0 ? currentText : qsTr("No phone is mirroring")
                    Accessible.name: qsTr("Phone to run the logic on")
                    onActivated: index => root.bench.phone = root.bench.phones[index].serial
                }

                ToolbarButton {
                    id: moreButton

                    objectName: "more"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "ellipsis"
                    text: qsTr("More")
                    onClicked: moreMenu.open()

                    Menu {
                        id: moreMenu

                        x: moreButton.width - width
                        y: moreButton.height + Theme.space.xs

                        MenuItem {
                            objectName: "openFolder"
                            iconName: "folder-open"
                            text: qsTr("Open folder")
                            onTriggered: root.bench.openFolder()
                        }

                        MenuItem {
                            objectName: "openExternal"
                            iconName: "share"
                            text: qsTr("Open in external editor")
                            onTriggered: root.bench.openExternal()
                        }
                    }
                }

                Item {
                    width: Theme.space.xs
                    height: 1
                }

                Button {
                    objectName: "save"
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    text: qsTr("Save")
                    toolTip: qsTr("Save all files (Ctrl+S)")
                    enabled: root.bench.dirtyCount > 0
                    onClicked: root.bench.saveAll()
                }

                Button {
                    objectName: "done"
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    tone: "primary"
                    text: qsTr("Done")
                    onClicked: {
                        if (root.bench.dirtyCount === 0 || root.bench.saveAll()) {
                            root.leaving = true
                            root.close()
                        }
                    }
                }
            }
        ]
    }

    Loader {
        id: logicLoader

        objectName: "logicLoader"
        asynchronous: true
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: frame.bottom
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.glass.islandGap
        anchors.rightMargin: Theme.glass.islandGap
        anchors.bottomMargin: Theme.glass.islandGap

        sourceComponent: LogicView {
            objectName: "logicView"
            bench: root.bench
        }

        onLoaded: root.bench.logicShown()
    }

    Column {
        id: opening

        readonly property var progress: root.bench.opening ?? ({})
        readonly property var steps: [
            { key: "reading", text: qsTr("Reading the files") },
            { key: "compiling", text: qsTr("Compiling the blueprints") },
            { key: "connecting", text: (opening.progress.phone ?? "") !== "" ? qsTr("Connecting to %1").arg(opening.progress.phone)
                                                                         : qsTr("Connecting to the phone") }
        ]

        objectName: "logicLoading"
        anchors.centerIn: logicLoader
        visible: logicLoader.status !== Loader.Ready || ((opening.progress.step ?? "") !== "" && opening.progress.done !== true)
        spacing: Theme.space.sm

        Text {
            textFormat: Text.PlainText
            text: (opening.progress.name ?? "") !== "" ? qsTr("Opening %1").arg(opening.progress.name) : qsTr("Reading the logic…")
            color: Theme.colors.textPrimary
            font.pixelSize: Theme.type.subtitle.size
            font.weight: Theme.type.subtitle.weight
        }

        Repeater {
            model: (opening.progress.step ?? "") !== "" ? opening.steps : []

            delegate: Row {
                id: openingStep

                required property var modelData
                required property int index
                readonly property int at: (opening.progress.index ?? 1) - 1
                readonly property bool done: openingStep.index < openingStep.at || opening.progress.done === true
                readonly property bool now: openingStep.index === openingStep.at && opening.progress.done !== true

                spacing: Theme.space.sm

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: openingStep.done ? "circle-check" : openingStep.now ? "loader-circle" : "circle-x"
                    size: Theme.size.iconSmall
                    color: openingStep.done ? Theme.colors.successText
                           : openingStep.now ? Theme.colors.accentText : Theme.colors.textDisabled
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: openingStep.modelData.text
                    color: openingStep.done || openingStep.now ? Theme.colors.textSecondary : Theme.colors.textTertiary
                    font.pixelSize: Theme.type.body.size
                }
            }
        }
    }

    Dialog {
        id: unsaved

        objectName: "unsavedDialog"
        title: qsTr("Save the changes before closing?")
        acceptText: qsTr("Save")
        alternativeText: qsTr("Don't save")
        rejectText: qsTr("Cancel")
        onAccepted: {
            if (root.bench.saveAll()) {
                root.leaving = true
                root.close()
            }
        }
        onAlternativeChosen: {
            root.bench.discardAll()
            root.leaving = true
            root.close()
        }
        onRejected: DeviceManager.cancelPendingQuit()

        Text {
            width: parent.width
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: qsTr("%n file(s) have changes that are not saved.", "", root.bench.dirtyCount)
            color: Theme.colors.textSecondary
            font.pixelSize: Theme.type.body.size
        }
    }

    AiCorner {
        objectName: "logicAiCorner"
        window: "script"
        context: ({
            selection: [root.bench.task !== "" ? "the task " + root.bench.name
                        : root.bench.component !== "" ? "the component " + root.bench.name : root.bench.name,
                        root.logic !== null ? root.logic.selectionText : ""].filter(part => part !== "").join("; "),
            blueprint: root.logic !== null && root.logic.blueprint && root.logic.blueprintDocument !== null
                       ? root.logic.blueprintDocument.path : ""
        })
    }

    Component.onCompleted: {
        chrome.attach()
        root.visible = true
    }
}
