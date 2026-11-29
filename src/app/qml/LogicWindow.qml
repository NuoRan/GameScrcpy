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
    readonly property bool componentMode: root.bench.component !== ""
    readonly property bool taskMode: root.bench.task !== ""
    readonly property var progress: root.bench.opening ?? ({})
    readonly property bool reading: logicLoader.status !== Loader.Ready
                                    || ((root.progress.step ?? "") === "reading" && root.progress.done !== true)

    objectName: "logicWindow"
    width: Theme.size.editWindowWidth
    height: Theme.size.editWindowHeight
    minimumWidth: Theme.size.windowMinWidth
    minimumHeight: Theme.size.windowMinHeight
    visible: false
    title: (root.bench.dirtyCount > 0 ? "*" : "")
           + (root.componentMode ? qsTr("%1 — Component").arg(root.bench.name)
              : root.taskMode ? qsTr("%1 — Task").arg(root.bench.name)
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

    AmbientBackdrop {
        objectName: "logicAmbience"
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
                spacing: Theme.space.sm

                Tile {
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    iconName: root.componentMode ? "workflow" : root.taskMode ? "list" : "layers"
                    tone: root.componentMode ? "teal" : "slate"
                }

                Text {
                    objectName: "profileName"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, Math.max(0, (root.taskMode ? modes.x : actions.x) - Theme.space.lg
                                                            - saveState.width - Theme.size.tileSmall
                                                            - 3 * titleRow.spacing))
                    textFormat: Text.PlainText
                    text: root.componentMode ? qsTr("Component: %1").arg(root.bench.name) : root.bench.name
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font: Theme.type.head.font
                }

                Text {
                    id: saveState

                    objectName: "saveState"
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: root.reading ? qsTr("Reading…")
                          : root.bench.locked ? qsTr("Read only")
                          : root.bench.dirtyCount > 0 ? qsTr("Not saved") : qsTr("Saved")
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }
            },
            SegmentedControl {
                id: modes

                objectName: "logicModes"
                anchors.verticalCenter: parent.verticalCenter
                x: Math.max(titleRow.width + Theme.space.lg,
                            Math.min((parent.width - width) / 2, actions.x - width - Theme.space.lg))
                visible: root.taskMode
                small: true
                model: [{ text: qsTr("Logic"), icon: "workflow" },
                        { text: qsTr("Vision"), icon: "scan", enabled: false,
                          reason: qsTr("A task uses the pictures and regions of the profile it runs with; edit them from that profile") }]
                currentIndex: 0
                Accessible.name: qsTr("Edit the logic or the vision resources")
            },
            Row {
                id: actions

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Select {
                    id: phoneSelect

                    readonly property int chosen: root.bench.phones.findIndex(phone => phone.serial === root.bench.phone)

                    objectName: "phoneSelect"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.taskMode
                    width: Theme.size.selectWidth - Theme.space.xl
                    dense: true
                    enabled: count > 0
                    model: root.bench.phones
                    textRole: "name"
                    currentIndex: chosen
                    shownText: count > 0 ? currentText : qsTr("No phone is mirroring")
                    Accessible.name: qsTr("Phone to run the logic on")
                    onActivated: index => root.bench.phone = root.bench.phones[index].serial
                }

                ToolbarButton {
                    objectName: "runAgain"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.taskMode
                    showText: true
                    iconName: "play"
                    text: qsTr("Run")
                    note: root.bench.runNote
                    enabled: root.bench.canRun
                    onClicked: root.bench.run()
                }

                ToolbarButton {
                    objectName: "undo"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "undo"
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
                    iconName: "redo"
                    text: qsTr("Redo")
                    shortcut: "Ctrl+Y"
                    enabled: root.logic !== null && root.logic.canRedo
                    onClicked: {
                        if (root.logic !== null)
                            root.logic.redo()
                    }
                }

                ToolbarButton {
                    objectName: "debug"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !root.taskMode
                    showText: true
                    iconName: "activity"
                    text: qsTr("Debug")
                    selected: root.bench.debugging
                    enabled: root.bench.debugReady
                    note: root.bench.runNote
                    onClicked: root.bench.debug(!root.bench.debugging)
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

                ToolbarButton {
                    id: moreButton

                    objectName: "more"
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "dots"
                    text: qsTr("More")
                    onClicked: moreMenu.open()

                    Menu {
                        id: moreMenu

                        x: moreButton.width - width
                        y: moreButton.height + Theme.space.xs

                        MenuItem {
                            objectName: "openFolder"
                            iconName: "folder"
                            text: qsTr("Open folder")
                            onTriggered: {
                                const problem = root.bench.openFolder()
                                if (problem !== "")
                                    root.bench.notify(problem, "bad")
                            }
                        }

                        MenuItem {
                            objectName: "openExternal"
                            iconName: "external-link"
                            text: qsTr("Open in external editor")
                            onTriggered: {
                                const problem = root.bench.openExternal()
                                if (problem !== "")
                                    root.bench.notify(problem, "bad")
                            }
                        }
                    }
                }
            }
        ]
    }

    Workbench {
        objectName: "logicPlaceholder"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: frame.bottom
        anchors.bottom: parent.bottom
        visible: logicLoader.status !== Loader.Ready
        barShown: false
        islands: true
        leftOpen: true

        leftContent: [
            Column {
                x: Theme.space.md + Theme.space.xxs
                width: parent.width - 2 * x
                topPadding: Theme.space.md
                spacing: Theme.space.sm

                Text {
                    textFormat: Text.PlainText
                    text: qsTr("Files")
                    color: Theme.colors.textTertiary
                    font: Theme.type.micro.font
                }

                Repeater {
                    model: 4

                    delegate: Skeleton {
                        width: parent.width
                        height: Theme.size.skeletonLine
                    }
                }
            }
        ]

        sidebarContent: [
            Column {
                x: Theme.space.md + Theme.space.xxs
                width: parent.width - 2 * x
                topPadding: Theme.space.md
                spacing: Theme.space.sm

                Text {
                    textFormat: Text.PlainText
                    text: qsTr("Run")
                    color: Theme.colors.textTertiary
                    font: Theme.type.micro.font
                }

                Skeleton {
                    width: parent.width
                    height: Theme.size.skeletonPicture
                }

                Skeleton {
                    width: parent.width / 2
                    height: Theme.size.skeletonLine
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

        sourceComponent: LogicView {
            objectName: "logicView"
            bench: root.bench
        }

        onLoaded: root.bench.logicShown()
    }

    Item {
        id: openingCard

        readonly property var steps: [
            { key: "reading", text: qsTr("Reading the files") },
            { key: "compiling", text: qsTr("Compiling the blueprints") }
        ]
        readonly property int at: Math.max(0, (root.progress.index ?? 1) - 1)

        objectName: "logicLoading"
        anchors.centerIn: logicLoader
        width: Theme.size.openingCard + 2 * Theme.space.lg
        height: openingColumn.implicitHeight + 2 * Theme.space.lg
        visible: root.reading
        Accessible.role: Accessible.ProgressBar
        Accessible.name: openingTitle.text

        GlassPanel {
            objectName: "logicLoadingFace"
            anchors.fill: parent
            level: GlassPanel.Thick
        }

        Column {
            id: openingColumn

            x: Theme.space.lg
            y: Theme.space.lg
            width: parent.width - 2 * Theme.space.lg
            spacing: Theme.space.md

            Item {
                width: parent.width
                height: openingTitle.implicitHeight

                Text {
                    id: openingTitle

                    width: parent.width - openingCount.width - Theme.space.sm
                    textFormat: Text.PlainText
                    text: (root.progress.name ?? "") !== "" ? qsTr("Opening “%1”").arg(root.progress.name)
                                                            : qsTr("Reading the logic…")
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font: Theme.type.label.font
                }

                Text {
                    id: openingCount

                    anchors.right: parent.right
                    visible: (root.progress.step ?? "") !== ""
                    textFormat: Text.PlainText
                    text: qsTr("%1 / %2").arg(Math.min(openingCard.steps.length, openingCard.at + 1)).arg(openingCard.steps.length)
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.figures
                }
            }

            ProgressBar {
                width: parent.width
                value: (root.progress.step ?? "") !== ""
                       ? (openingCard.at + (root.progress.done === true ? 1 : 0.5)) / openingCard.steps.length : 0
            }

            Column {
                width: parent.width
                spacing: Theme.space.sm - Theme.space.xxs

                Repeater {
                    model: (root.progress.step ?? "") !== "" ? openingCard.steps : []

                    delegate: Row {
                        id: openingStep

                        required property var modelData
                        required property int index
                        readonly property bool done: openingStep.index < openingCard.at || root.progress.done === true
                        readonly property bool now: openingStep.index === openingCard.at && root.progress.done !== true

                        spacing: Theme.space.sm

                        Item {
                            anchors.verticalCenter: parent.verticalCenter
                            width: Theme.size.icon
                            height: Theme.size.icon

                            Icon {
                                anchors.centerIn: parent
                                visible: !openingStep.now
                                name: openingStep.done ? "okc" : "dot"
                                color: openingStep.done ? Theme.colors.successText : Theme.colors.textDisabled
                            }

                            Spinner {
                                anchors.centerIn: parent
                                visible: openingStep.now
                            }
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: openingStep.modelData.text
                            color: openingStep.done ? Theme.colors.successText
                                   : openingStep.now ? Theme.colors.textPrimary : Theme.colors.textDisabled
                            font: Theme.type.small.font
                            Accessible.role: Accessible.StaticText
                            Accessible.name: text
                            Accessible.description: openingStep.done ? qsTr("Done") : openingStep.now ? qsTr("In progress") : ""
                        }
                    }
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
            font: Theme.type.body.font
        }
    }

    AiCorner {
        objectName: "logicAiCorner"
        window: "script"
        context: ({
            selection: [root.taskMode ? "the task " + root.bench.name
                        : root.componentMode ? "the component " + root.bench.name : root.bench.name,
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
