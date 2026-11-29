pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: bar

    readonly property DeviceBatch batch: DeviceManager.batch
    readonly property bool shown: batch.selecting || batch.jobs.length > 0
    property bool expanded: true

    signal syncWanted(string serial)

    onVisibleChanged: {
        if (!bar.visible)
            bar.batch.clear()
    }

    Shortcut {
        sequence: "Esc"
        enabled: bar.batch.selecting && bar.visible && !ModalStack.anyOpenIn(bar.Window.window)
        onActivated: bar.batch.clear()
    }

    function launchApp(packageName: string, label: string) {
        bar.batch.launchApp(packageName, label)
        appPicker.close()
    }

    function each(command: string) {
        for (const serial of bar.batch.selected)
            Commands.trigger(command, serial)
    }

    implicitWidth: Math.max(bar.batch.selecting ? actions.implicitWidth : 0,
                            bar.batch.jobs.length > 0 ? Theme.size.batchProgress : 0)
    implicitHeight: shown ? column.implicitHeight : 0
    width: implicitWidth

    component Divider: Rectangle {
        Layout.preferredWidth: Theme.size.stroke
        Layout.preferredHeight: Theme.size.batchBar - 2 * Theme.space.md
        color: Theme.glass.divider
    }

    CommandState {
        id: tasksPageCommand

        command: "hub.tasks"
    }

    Column {
        id: column

        anchors.horizontalCenter: parent.horizontalCenter
        spacing: Theme.space.sm

        GlassPanel {
            id: progress

            objectName: "batchProgress"
            anchors.horizontalCenter: parent.horizontalCenter
            width: Theme.size.batchProgress
            height: bar.batch.jobs.length > 0 ? progressColumn.implicitHeight + 2 * Theme.space.sm : 0
            visible: bar.batch.jobs.length > 0
            level: GlassPanel.Thick
            outlined: false
            radius: Theme.radius.xl

            Column {
                id: progressColumn

                x: Theme.space.md
                y: Theme.space.sm
                width: parent.width - 2 * Theme.space.md
                spacing: Theme.space.xs

                Item {
                    width: parent.width
                    height: Theme.size.buttonSmall

                    Button {
                        objectName: "batchFold"
                        anchors.left: parent.left
                        anchors.leftMargin: -Theme.space.sm
                        anchors.verticalCenter: parent.verticalCenter
                        small: true
                        tone: "ghost"
                        iconName: bar.expanded ? "cd" : "cr"
                        text: bar.batch.running > 0 ? qsTr("Progress · %n running", "", bar.batch.running)
                                                    : qsTr("Progress · all finished")
                        onClicked: bar.expanded = !bar.expanded
                    }

                    Button {
                        objectName: "batchClearFinished"
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        small: true
                        tone: "ghost"
                        text: qsTr("Clear finished")
                        enabled: bar.batch.jobs.length > bar.batch.running
                        onClicked: bar.batch.clearFinished()
                    }
                }

                ListView {
                    objectName: "batchJobs"
                    width: parent.width
                    height: bar.expanded ? Math.min(contentHeight, Theme.size.batchJobs) : 0
                    visible: bar.expanded
                    clip: true
                    spacing: Theme.space.xxs
                    boundsBehavior: Flickable.StopAtBounds
                    model: bar.batch.jobs

                    T.ScrollBar.vertical: ScrollBar {}

                    delegate: Item {
                        id: job

                        required property var modelData
                        readonly property real progress: job.modelData.progress

                        objectName: "batchJob"
                        width: ListView.view.width
                        height: Theme.size.listRow

                        Text {
                            id: jobPhone

                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.min(implicitWidth, job.width / 3)
                            textFormat: Text.PlainText
                            text: job.modelData.phone
                            elide: Text.ElideRight
                            color: Theme.colors.textPrimary
                            font: Theme.type.label.font
                        }

                        Text {
                            anchors.left: jobPhone.right
                            anchors.leftMargin: Theme.space.md
                            anchors.right: jobStatus.left
                            anchors.rightMargin: Theme.space.md
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: job.modelData.name
                            elide: Text.ElideMiddle
                            color: Theme.colors.textSecondary
                            font: Theme.type.text13.font
                        }

                        Text {
                            id: jobStatus

                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.min(implicitWidth, job.width / 3)
                            horizontalAlignment: Text.AlignRight
                            textFormat: Text.PlainText
                            text: job.modelData.status
                            elide: Text.ElideRight
                            color: job.modelData.failed ? Theme.colors.dangerText
                                 : job.modelData.state === "done" ? Theme.colors.successText
                                                                  : Theme.colors.textSecondary
                            font: Theme.type.cap.font
                        }

                        ProgressBar {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            visible: job.progress >= 0
                            value: Math.max(0, job.progress)
                        }
                    }
                }
            }
        }

        Item {
            id: actions

            objectName: "batchActions"
            anchors.horizontalCenter: parent.horizontalCenter
            implicitWidth: actionRow.implicitWidth + Theme.space.lg + Theme.space.sm
            width: implicitWidth
            height: bar.batch.selecting ? Theme.size.batchBar : 0
            visible: bar.batch.selecting

            GlassPanel {
                anchors.fill: parent
                level: GlassPanel.Thick
                outlined: false
                radius: height / 2
            }

            RowLayout {
                id: actionRow

                x: Theme.space.lg
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Text {
                    objectName: "batchCount"
                    textFormat: Text.PlainText
                    text: qsTr("%n selected", "", bar.batch.count)
                    color: Theme.colors.textPrimary
                    font: Theme.type.label.figures
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                Divider {
                    Layout.leftMargin: Theme.space.xs + Theme.space.xxs
                    Layout.rightMargin: Theme.space.xs + Theme.space.xxs
                }

                Button {
                    objectName: "batchMirror"
                    small: true
                    tone: "primary"
                    iconName: "play"
                    text: qsTr("Mirror all")
                    onClicked: bar.each("device.mirror")
                }

                Button {
                    id: profileButton

                    objectName: "batchProfile"
                    small: true
                    tone: "ghost"
                    iconName: "layers"
                    text: qsTr("Use a profile…")
                    enabled: bar.batch.canApplyProfile
                    onClicked: profileMenu.openAt(profileButton, 0, -profileMenu.height - Theme.space.xs)

                    Menu {
                        id: profileMenu

                        objectName: "batchProfileMenu"

                        Instantiator {
                            model: ProfileLibrary.entries.filter(entry => entry.error === "")

                            delegate: MenuItem {
                                required property var modelData

                                text: modelData.name
                                onTriggered: bar.batch.applyProfile(modelData.id, modelData.name)
                            }

                            onObjectAdded: (index, object) => profileMenu.insertItem(index, object as Item)
                            onObjectRemoved: (index, object) => profileMenu.removeItem(object as Item)
                        }
                    }
                }

                Button {
                    objectName: "batchSync"
                    small: true
                    tone: "ghost"
                    iconName: "sync"
                    text: qsTr("Sync…")
                    enabled: bar.batch.count > 1
                    onClicked: bar.syncWanted(bar.batch.selected[0] ?? "")
                }

                Button {
                    objectName: "batchDisconnect"
                    small: true
                    tone: "ghost"
                    iconName: "unlink"
                    text: qsTr("Disconnect")
                    onClicked: bar.each("device.disconnect")
                }

                Button {
                    id: moreButton

                    objectName: "batchMore"
                    small: true
                    tone: "ghost"
                    iconName: "dots"
                    toolTip: qsTr("More")
                    onClicked: moreMenu.openAt(moreButton, 0, -moreMenu.height - Theme.space.xs)

                    Menu {
                        id: moreMenu

                        objectName: "batchTaskMenu"

                        MenuLabel {
                            text: qsTr("Start task")
                        }

                        Instantiator {
                            model: bar.batch.canStartTask ? TaskLibrary.tasks : []

                            delegate: MenuItem {
                                id: taskItem

                                required property var modelData

                                objectName: "batchTaskItem"
                                iconName: "play"
                                text: taskItem.modelData.name
                                onTriggered: bar.batch.startTask(taskItem.modelData.id, taskItem.modelData.name)
                            }

                            onObjectAdded: (index, object) => moreMenu.insertItem(index + 1, object as Item)
                            onObjectRemoved: (index, object) => moreMenu.removeItem(object as Item)
                        }

                        MenuItem {
                            visible: TaskLibrary.tasks.length === 0
                            enabled: false
                            text: qsTr("No tasks yet")
                        }

                        MenuItem {
                            iconName: "bot"
                            text: qsTr("Open the Tasks page")
                            onTriggered: tasksPageCommand.trigger()
                        }

                        MenuSeparator {}

                        MenuItem {
                            objectName: "batchLaunchApp"
                            iconName: "apps"
                            text: qsTr("Launch app…")
                            enabled: bar.batch.canLaunchApp
                            onTriggered: appPicker.open()
                        }

                        MenuItem {
                            objectName: "batchInstall"
                            iconName: "import"
                            text: qsTr("Install APK…")
                            enabled: bar.batch.canInstall
                            onTriggered: DialogFolders.open(apkDialog, "apps")
                        }

                        MenuItem {
                            objectName: "batchSendFiles"
                            iconName: "share"
                            text: qsTr("Send files…")
                            enabled: bar.batch.canPushFiles
                            onTriggered: DialogFolders.open(filesDialog, "files")
                        }

                        MenuItem {
                            objectName: "batchScreenshot"
                            iconName: "camera"
                            text: qsTr("Screenshot")
                            enabled: bar.batch.canScreenshot
                            onTriggered: bar.batch.screenshot()
                        }
                    }
                }

                Divider {
                    Layout.leftMargin: Theme.space.xxs
                    Layout.rightMargin: Theme.space.xxs
                }

                Button {
                    objectName: "batchClear"
                    small: true
                    tone: "ghost"
                    text: qsTr("Cancel")
                    onClicked: bar.batch.clear()
                }
            }
        }
    }

    T.Popup {
        id: appPicker

        readonly property PopupFollower follower: PopupFollower {
            target: appPicker
            dismissible: true
            pressOutside: PopupFollower.Closes
        }

        objectName: "batchAppPicker"
        parent: actions
        y: -height - Theme.space.xs
        implicitWidth: implicitContentWidth + leftPadding + rightPadding
        implicitHeight: implicitContentHeight + topPadding + bottomPadding
        margins: Theme.space.sm
        padding: Theme.space.md
        focus: true
        modal: !appPicker.follower.passesInput
        dim: false
        closePolicy: T.Popup.CloseOnEscape

        onVisibleChanged: {
            if (visible)
                ModalStack.hold(appPicker)
            else
                ModalStack.release(appPicker)
        }
        onOpened: {
            AppCatalog.filter = 0
            AppCatalog.query = ""
            appSearch.text = ""
            if (bar.batch.appSource !== "")
                AppCatalog.open(bar.batch.appSource)
            appSearch.forceActiveFocus()
        }
        onClosed: {
            AppCatalog.query = ""
            AppCatalog.close()
        }

        background: PopupSurface {}

        contentItem: Column {
            spacing: Theme.space.sm

            Text {
                width: appSearch.width
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: bar.batch.appSource === ""
                      ? qsTr("None of the selected phones can list their apps. Enter a package name.")
                      : qsTr("Apps on %1").arg(AppCatalog.phoneName)
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            SearchField {
                id: appSearch

                objectName: "batchAppSearch"
                width: Theme.size.batchAppPicker
                placeholderText: qsTr("Search apps or enter a package name")
                onTextChanged: AppCatalog.query = text
                Keys.onReturnPressed: {
                    if (appSearch.text.trim() !== "")
                        bar.launchApp(appSearch.text.trim(), "")
                }
            }

            Text {
                width: appSearch.width
                visible: AppCatalog.loading || AppCatalog.problem !== ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: AppCatalog.problem !== "" ? AppCatalog.problem : qsTr("Reading the apps on the phone…")
                color: Theme.colors.textSecondary
                font: Theme.type.cap.font
            }

            ListView {
                objectName: "batchAppList"
                width: appSearch.width
                height: Math.min(contentHeight, Theme.size.batchJobs)
                visible: count > 0
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: AppCatalog.apps

                T.ScrollBar.vertical: ScrollBar {}

                delegate: ListRow {
                    id: appRow

                    required property string packageName
                    required property string label
                    required property string iconUrl

                    objectName: "batchAppRow"
                    width: ListView.view.width
                    text: appRow.label
                    note: appRow.packageName
                    onClicked: bar.launchApp(appRow.packageName, appRow.label)
                }
            }

            Button {
                objectName: "batchLaunchTyped"
                width: appSearch.width
                visible: appSearch.text.trim() !== ""
                small: true
                tone: "primary"
                iconName: "play"
                text: qsTr("Launch “%1” on each phone").arg(appSearch.text.trim())
                onClicked: bar.launchApp(appSearch.text.trim(), "")
            }
        }
    }

    FileDialog {
        id: apkDialog

        title: qsTr("Choose an APK to install on the selected phones")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Android apps (*.apk)")]
        onAccepted: {
            DialogFolders.remember(apkDialog, "apps")
            bar.batch.installApk(apkDialog.selectedFile)
        }
    }

    FileDialog {
        id: filesDialog

        title: qsTr("Choose files to send to the Download folder of the selected phones")
        fileMode: FileDialog.OpenFiles
        onAccepted: {
            DialogFolders.remember(filesDialog, "files")
            bar.batch.pushFiles(filesDialog.selectedFiles)
        }
    }
}
