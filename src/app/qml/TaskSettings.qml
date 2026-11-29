pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Item {
    id: settings

    property var task: null
    property var runs: []
    property var mirrors: []
    property var dayNames: []
    property real bubbleClear: 0
    readonly property bool readOnly: settings.task !== null && settings.task.readOnly === true
    readonly property var modes: ["manual", "daily", "weekly", "once"]
    readonly property string taskId: settings.task !== null ? settings.task.id : ""
    readonly property var phones: {
        if (settings.task === null)
            return []
        const list = settings.mirrors.map(mirror => ({ serial: mirror.serial, name: mirror.name, online: true,
                                                       profile: mirror.profileName ?? "" }))
        for (const serial of settings.task.phones) {
            if (!list.some(phone => phone.serial === serial))
                list.push({ serial: serial, name: serial, online: false, profile: "" })
        }
        return list
    }
    readonly property string currentProfile: {
        const ticked = settings.phones.filter(phone => phone.online && settings.phoneTicked(phone.serial))
        return ticked.length > 0 ? ticked[0].profile : ""
    }

    signal notify(string message, string tone)

    onTaskIdChanged: scroll.contentY = 0

    function phoneTicked(serial: string): bool {
        return settings.task !== null && settings.task.phones.includes(serial)
    }

    function confirmRemoval(task: var) {
        if (task === null || task.readOnly === true)
            return
        DeviceManager.stopTask(task.id, "")
        if (!TaskLibrary.remove(task.id))
            settings.notify(qsTr("The task could not be deleted"), "bad")
    }

    function askCopy(task: var) {
        if (task === null)
            return
        copyToMine.ask("task", task.id, task.name)
    }

    function togglePhone(serial: string, on: bool) {
        const chosen = settings.task.phones.filter(each => each !== serial)
        if (on)
            chosen.push(serial)
        TaskLibrary.setPhones(settings.task.id, chosen)
    }

    function runOn(serial: string): var {
        return settings.runs.find(run => run.serial === serial) ?? null
    }

    function toggleDay(day: int, on: bool) {
        const chosen = (settings.task.days ?? []).filter(each => each !== day)
        if (on)
            chosen.push(day)
        if (!TaskLibrary.setDays(settings.task.id, chosen))
            settings.notify(qsTr("A weekly task runs on at least one day"), "warn")
    }

    component GroupHead: Text {
        width: parent ? parent.width : 0
        leftPadding: Theme.size.profileDetailPad
        rightPadding: Theme.size.profileDetailPad
        topPadding: Theme.space.md + Theme.space.xxs
        bottomPadding: Theme.space.sm - Theme.space.xxs
        textFormat: Text.PlainText
        color: Theme.colors.textSecondary
        font: Theme.type.capStrong.font
    }

    component Note: Text {
        width: parent ? parent.width : 0
        leftPadding: Theme.size.profileDetailPad
        rightPadding: Theme.size.profileDetailPad
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        color: Theme.colors.textTertiary
        font: Theme.type.cap.font
    }

    component LineRow: Item {
        id: lineRow

        property string label
        default property alias content: lineSlot.data

        width: parent ? parent.width : 0
        height: Math.max(Theme.size.listRow, lineSlot.childrenRect.height)

        Text {
            anchors.left: parent.left
            anchors.leftMargin: Theme.size.profileDetailPad
            anchors.right: lineSlot.left
            anchors.rightMargin: Theme.space.md - Theme.space.xxs
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: lineRow.label
            color: Theme.colors.textPrimary
            font: Theme.type.label.font
        }

        Row {
            id: lineSlot

            anchors.right: parent.right
            anchors.rightMargin: Theme.size.profileDetailPad
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm
        }
    }

    Item {
        id: head

        width: parent.width
        height: Theme.size.profileDetailPad + Theme.size.tileHuge + Theme.space.sm
        visible: settings.task !== null

        Tile {
            id: headTile

            x: Theme.size.profileDetailPad
            y: Theme.size.profileDetailPad
            huge: true
            tone: settings.runs.length > 0 ? "teal" : "slate"
            iconName: "bot"
        }

        Column {
            anchors.left: headTile.right
            anchors.leftMargin: Theme.space.md
            anchors.right: parent.right
            anchors.rightMargin: Theme.size.profileDetailPad
            anchors.verticalCenter: headTile.verticalCenter

            TextField {
                id: nameField

                objectName: "taskName"
                width: parent.width
                enabled: !settings.readOnly
                bare: true
                showsMessage: false
                font: Theme.type.title.font
                value: settings.task !== null ? settings.task.name : ""
                Accessible.name: qsTr("Task name")
                Keys.onEscapePressed: event => {
                    if (nameField.typed || nameField.replaced) {
                        nameField.revert()
                        event.accepted = true
                    }
                }
                onEdited: entered => {
                    if (settings.task === null)
                        return
                    const wanted = entered.trim()
                    if (wanted !== "" && wanted !== settings.task.name
                            && TaskLibrary.rename(settings.task.id, wanted))
                        return
                    nameField.revert()
                }
            }

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: settings.runs.length > 0 ? qsTr("Running on %n phone(s)", "", settings.runs.length)
                                               : qsTr("%n phone(s)", "", settings.phones.filter(phone => settings.phoneTicked(phone.serial)).length)
                elide: Text.ElideRight
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }
        }
    }

    Flickable {
        id: scroll

        anchors.fill: parent
        anchors.topMargin: head.height
        anchors.bottomMargin: footer.height
        visible: settings.task !== null
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: body.implicitHeight + Theme.space.lg

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: body

            width: scroll.width
            topPadding: Theme.space.xs

            Note {
                objectName: "readOnlyTaskNote"
                visible: settings.readOnly
                bottomPadding: Theme.space.sm
                text: qsTr("This task comes with the extension %1. Copy it to your tasks to change it.")
                      .arg(settings.task !== null ? (settings.task.extension ?? "") : "")
            }

            Note {
                objectName: "taskExampleNote"
                visible: text !== ""
                bottomPadding: Theme.space.sm
                text: settings.task !== null ? settings.task.exampleNote ?? "" : ""
            }

            Item {
                width: body.width
                height: entryChoice.implicitHeight
                visible: entryChoice.implicitHeight > 0

                TaskEntryChoice {
                    id: entryChoice

                    x: Theme.size.profileDetailPad
                    width: parent.width - 2 * x
                    task: settings.task
                    readOnly: settings.readOnly
                    onNotify: (message, tone) => settings.notify(message, tone)
                }
            }

            GroupHead {
                text: qsTr("Phones to run on")
            }

            Repeater {
                model: settings.phones

                delegate: Item {
                    id: phoneRow

                    required property var modelData
                    readonly property var run: settings.runOn(modelData.serial)

                    objectName: "taskPhone"
                    width: body.width
                    height: Theme.size.taskPhoneRow

                    Checkbox {
                        id: phoneCheck

                        x: Theme.size.profileDetailPad
                        anchors.verticalCenter: parent.verticalCenter
                        enabled: !settings.readOnly
                        Accessible.name: phoneRow.modelData.name
                        checkState: settings.phoneTicked(phoneRow.modelData.serial) ? Qt.Checked : Qt.Unchecked
                        onToggled: on => settings.togglePhone(phoneRow.modelData.serial, on)
                    }

                    Text {
                        anchors.left: phoneCheck.right
                        anchors.leftMargin: Theme.space.md - Theme.space.xxs
                        anchors.right: phoneState.left
                        anchors.rightMargin: Theme.space.md - Theme.space.xxs
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: phoneRow.modelData.name
                        elide: Text.ElideRight
                        color: Theme.colors.textPrimary
                        font: Theme.type.label.font

                        TapHandler {
                            enabled: !settings.readOnly
                            onTapped: settings.togglePhone(phoneRow.modelData.serial,
                                                           !settings.phoneTicked(phoneRow.modelData.serial))
                        }
                    }

                    StatusPill {
                        id: phoneState

                        anchors.right: parent.right
                        anchors.rightMargin: Theme.size.profileDetailPad
                        anchors.verticalCenter: parent.verticalCenter
                        tone: phoneRow.run !== null ? "live" : phoneRow.modelData.online ? "idle" : "off"
                        text: phoneRow.run !== null ? qsTr("Running") : phoneRow.modelData.online ? qsTr("Idle")
                                                                                                  : qsTr("Not mirroring")
                    }
                }
            }

            Note {
                visible: settings.phones.length === 0
                text: qsTr("Mirror a phone, then tick it here.")
            }

            Note {
                objectName: "nothingTicked"
                visible: settings.task !== null && settings.task.phones.length === 0 && settings.mirrors.length === 1
                text: settings.mirrors.length === 1
                      ? qsTr("Nothing is ticked: Run uses %1, the only phone that is mirroring. A schedule runs only on ticked phones.")
                            .arg(settings.mirrors[0].name)
                      : ""
            }

            GroupHead {
                text: qsTr("Profile")
            }

            Item {
                width: body.width
                height: profileChoice.height

                Text {
                    id: profileLabel

                    x: Theme.size.profileDetailPad
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.size.taskLabel
                    textFormat: Text.PlainText
                    text: qsTr("While it runs")
                    elide: Text.ElideRight
                    color: Theme.colors.textSecondary
                    font: Theme.type.cap.font
                }

                Select {
                    id: profileChoice

                    readonly property var usable: ProfileLibrary.entries.filter(entry => entry.error === "")
                    readonly property string chosen: settings.task !== null ? settings.task.profile ?? "" : ""

                    objectName: "taskProfile"
                    anchors.left: profileLabel.right
                    anchors.leftMargin: Theme.space.md - Theme.space.xxs
                    anchors.right: profileInfo.left
                    anchors.rightMargin: Theme.space.sm
                    dense: true
                    enabled: !settings.readOnly && settings.task !== null
                    model: [qsTr("Follow the phone's profile")].concat(profileChoice.usable.map(
                               entry => qsTr("Switch to “%1”").arg(entry.displayName ?? entry.name)))
                    currentIndex: profileChoice.chosen === "" ? 0 : profileChoice.usable.findIndex(entry => entry.id === profileChoice.chosen) + 1
                    Accessible.name: qsTr("Profile")
                    onActivated: index => TaskLibrary.setProfile(settings.task.id, index === 0 ? "" : profileChoice.usable[index - 1].id)
                }

                InfoButton {
                    id: profileInfo

                    anchors.right: parent.right
                    anchors.rightMargin: Theme.size.profileDetailPad
                    anchors.verticalCenter: parent.verticalCenter
                    title: qsTr("Profile")
                    info: qsTr("While the task runs, the phone uses this profile. When it ends, the phone switches back "
                               + "to the profile it had before.")
                }
            }

            Text {
                width: body.width
                visible: settings.currentProfile !== ""
                leftPadding: Theme.size.profileDetailPad + Theme.size.taskLabel + Theme.space.md - Theme.space.xxs
                topPadding: Theme.space.xs
                textFormat: Text.PlainText
                text: qsTr("Now: %1").arg(settings.currentProfile)
                elide: Text.ElideRight
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            GroupHead {
                text: qsTr("How it starts")
            }

            Item {
                width: body.width
                height: Math.max(scheduleMode.height, timeField.height)

                SegmentedControl {
                    id: scheduleMode

                    objectName: "scheduleMode"
                    x: Theme.size.profileDetailPad
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    enabled: !settings.readOnly
                    model: [qsTr("By hand"), qsTr("Every day"), qsTr("Every week"), qsTr("Once")]
                    currentIndex: settings.task !== null ? Math.max(0, settings.modes.indexOf(settings.task.schedule)) : 0
                    Accessible.name: qsTr("How the task starts")
                    onActivated: index => TaskLibrary.setSchedule(settings.task.id, settings.modes[index], settings.task.time)
                }

                TextField {
                    id: timeField

                    objectName: "scheduleTime"
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.size.profileDetailPad
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.size.taskTime
                    visible: settings.task !== null && settings.task.schedule !== "manual"
                    enabled: !settings.readOnly
                    mono: true
                    value: settings.task !== null ? settings.task.time : ""
                    Accessible.name: qsTr("Start time")
                    onTextEdited: errorText = ""
                    onValueChanged: errorText = ""
                    onEdited: entered => {
                        if (settings.task === null)
                            return
                        if (/^([01][0-9]|2[0-3]):[0-5][0-9]$/.test(entered)) {
                            timeField.errorText = ""
                            TaskLibrary.setSchedule(settings.task.id, settings.task.schedule, entered)
                        } else {
                            timeField.revert()
                            timeField.errorText = qsTr("Use 24-hour time, such as 09:30")
                        }
                    }
                }
            }

            Flow {
                objectName: "scheduleDays"
                x: Theme.size.profileDetailPad
                width: body.width - 2 * x
                visible: settings.task !== null && settings.task.schedule === "weekly"
                topPadding: Theme.space.sm
                spacing: Theme.space.xs

                Repeater {
                    model: 7

                    delegate: FilterChip {
                        id: dayChip

                        required property int index
                        readonly property int day: dayChip.index + 1

                        objectName: "scheduleDay" + dayChip.day
                        enabled: !settings.readOnly
                        text: settings.dayNames[dayChip.index] ?? String(dayChip.day)
                        selected: settings.task !== null && (settings.task.days ?? []).includes(dayChip.day)
                        onClicked: settings.toggleDay(dayChip.day, !dayChip.selected)
                    }
                }
            }

            GroupHead {
                text: qsTr("Settings")
                visible: settings.task !== null && settings.task.params.length > 0
            }

            Repeater {
                model: settings.task !== null ? settings.task.params : []

                delegate: LineRow {
                    id: param

                    required property var modelData

                    objectName: "taskParam"
                    enabled: !settings.readOnly
                    label: param.modelData.label

                    NumberField {
                        id: numberBox

                        anchors.verticalCenter: parent.verticalCenter
                        visible: param.modelData.kind === "number"
                        width: Theme.size.rangeNumber
                        unit: param.modelData.unit ?? ""
                        value: param.modelData.kind === "number" ? param.modelData.value : 0
                        numbers: NumberScale {
                            minimum: param.modelData.min ?? -999999
                            maximum: param.modelData.max ?? 999999
                            step: 1
                            decimals: Number.isInteger(numberBox.value) ? 0 : 2
                        }
                        Accessible.name: param.modelData.label
                        onSubmitted: number => TaskLibrary.setValue(settings.task.id, param.modelData.name, number)
                    }

                    TextField {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: param.modelData.kind === "text"
                        width: Theme.size.selectWidth
                        dense: true
                        showsMessage: false
                        value: param.modelData.kind === "text" ? param.modelData.value : ""
                        Accessible.name: param.modelData.label
                        onEdited: entered => TaskLibrary.setValue(settings.task.id, param.modelData.name, entered)
                    }

                    Select {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: param.modelData.kind === "choice"
                        width: Theme.size.taskChoice
                        dense: true
                        model: param.modelData.kind === "choice" ? (param.modelData.choices ?? []) : []
                        currentIndex: param.modelData.kind === "choice" ? (param.modelData.choices ?? []).indexOf(param.modelData.value) : -1
                        Accessible.name: param.modelData.label
                        onActivated: index => TaskLibrary.setValue(settings.task.id, param.modelData.name,
                                                                   (param.modelData.choices ?? [])[index])
                    }

                    Switch {
                        anchors.verticalCenter: parent.verticalCenter
                        visible: param.modelData.kind === "toggle"
                        checked: param.modelData.kind === "toggle" && param.modelData.value === true
                        Accessible.name: param.modelData.label
                        onToggled: on => TaskLibrary.setValue(settings.task.id, param.modelData.name, on)
                    }
                }
            }

            GroupHead {
                text: qsTr("When it fails")
            }

            Row {
                objectName: "onError"
                x: Theme.size.profileDetailPad
                spacing: Theme.space.lg + Theme.space.xxs
                enabled: !settings.readOnly

                RadioButton {
                    objectName: "onErrorStop"
                    text: qsTr("Stop")
                    checked: settings.task === null || settings.task.onError !== "retry"
                    onToggled: TaskLibrary.setOption(settings.task.id, "onError", "stop")
                }

                RadioButton {
                    objectName: "onErrorRetry"
                    text: qsTr("Retry once")
                    checked: settings.task !== null && settings.task.onError === "retry"
                    onToggled: TaskLibrary.setOption(settings.task.id, "onError", "retry")
                }
            }

            Item {
                width: body.width
                height: Theme.space.md - Theme.space.xxs
            }

            LineRow {
                objectName: "wake"
                enabled: !settings.readOnly
                label: qsTr("Turn the phone's screen on before it starts")

                Switch {
                    objectName: "rowSwitch"
                    anchors.verticalCenter: parent.verticalCenter
                    checked: settings.task !== null && settings.task.wake
                    Accessible.name: qsTr("Turn the phone's screen on before it starts")
                    onToggled: on => TaskLibrary.setOption(settings.task.id, "wake", on)
                }
            }

            LineRow {
                objectName: "sleepAfter"
                enabled: !settings.readOnly
                label: qsTr("Turn the phone's screen off when it is done")

                Switch {
                    objectName: "rowSwitch"
                    anchors.verticalCenter: parent.verticalCenter
                    checked: settings.task !== null && settings.task.sleepAfter
                    Accessible.name: qsTr("Turn the phone's screen off when it is done")
                    onToggled: on => TaskLibrary.setOption(settings.task.id, "sleepAfter", on)
                }
            }
        }
    }

    Item {
        id: footer

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: footerRow.implicitHeight + 2 * Theme.space.md
        visible: settings.task !== null

        Rectangle {
            width: parent.width
            height: Theme.size.stroke
            color: Theme.glass.divider
        }

        Row {
            id: footerRow

            anchors.left: parent.left
            anchors.leftMargin: Theme.space.lg
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm

            Button {
                id: editTaskLogic

                objectName: "editTaskLogic"
                small: true
                property bool opening: false
                enabled: !settings.readOnly && !editTaskLogic.opening
                iconName: "code"
                text: editTaskLogic.opening ? qsTr("Opening…") : qsTr("Edit logic")
                onClicked: {
                    if (settings.task === null)
                        return
                    editTaskLogic.opening = true
                    Qt.callLater(editTaskLogic.openNow)
                }

                function openNow() {
                    try {
                        const problem = DeviceManager.openTaskLogic(settings.task.id)
                        if (problem !== "")
                            settings.notify(problem, "warn")
                    } finally {
                        editTaskLogic.opening = false
                    }
                }
            }

            Button {
                objectName: "stopAll"
                small: true
                tone: "ghost"
                iconName: "stop"
                text: qsTr("Stop all")
                enabled: settings.runs.length > 0
                onClicked: DeviceManager.stopTask(settings.task.id, "")
            }
        }

        Button {
            id: moreButton

            objectName: "taskDetailMore"
            anchors.right: parent.right
            anchors.rightMargin: Math.max(Theme.space.lg, settings.bubbleClear)
            anchors.verticalCenter: parent.verticalCenter
            small: true
            tone: "ghost"
            iconName: "dots"
            description: qsTr("More")
            toolTip: description
            onClicked: moreMenu.open()

            Menu {
                id: moreMenu

                objectName: "taskDetailMenu"
                x: moreButton.width - width
                y: -height - Theme.space.xs

                MenuItem {
                    objectName: "openTaskFolder"
                    iconName: "folder"
                    text: qsTr("Open folder")
                    onTriggered: {
                        const problem = TaskLibrary.reveal(settings.task.id)
                        if (problem !== "")
                            settings.notify(problem, "bad")
                    }
                }

                MenuItem {
                    objectName: "copyTask"
                    visible: settings.task !== null && settings.task.readOnly === true
                    iconName: "copy"
                    text: qsTr("Copy to my tasks")
                    onTriggered: settings.askCopy(settings.task)
                }

                MenuItem {
                    objectName: "exportTaskPackage"
                    visible: settings.task !== null && settings.task.readOnly !== true
                    iconName: "puzzle"
                    text: qsTr("Export as extension package…")
                    onTriggered: exportPackage.start("task", settings.task.id, settings.task.name)
                }

                ConvertMenuItems {
                    menu: moreMenu
                    format: "task"
                    before: packageSeparator
                    shown: settings.task !== null && settings.task.readOnly !== true
                    onPicked: converter => convertExport.start(converter, settings.task.id, settings.task.name)
                }

                MenuSeparator {
                    id: packageSeparator

                    visible: settings.task !== null && settings.task.readOnly !== true
                }

                MenuItem {
                    objectName: "deleteTask"
                    visible: settings.task !== null && settings.task.readOnly !== true
                    iconName: "trash"
                    danger: true
                    text: qsTr("Delete")
                    onTriggered: settings.confirmRemoval(settings.task)
                }
            }
        }
    }

    ExportPackageDialog {
        id: exportPackage

        onFinished: (ok, message) => settings.notify(message, ok ? "ok" : "bad")
    }

    ConvertExportDialog {
        id: convertExport

        purpose: "tasks"
        onFinished: (ok, message) => settings.notify(message, ok ? "ok" : "bad")
    }

    CopyToMineDialog {
        id: copyToMine

        onConfirmed: (kind, source, sourceName) => {
            if (TaskLibrary.copyToMine(source) !== "")
                settings.notify(qsTr("Copied %1 to your tasks").arg(sourceName), "ok")
            else
                settings.notify(qsTr("The task could not be copied"), "bad")
        }
    }
}
