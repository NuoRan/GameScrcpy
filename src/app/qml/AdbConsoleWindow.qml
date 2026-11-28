pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Window {
    id: root

    required property AdbConsole adb

    readonly property var levelChoices: [qsTr("All"), qsTr("Debug"), qsTr("Info"), qsTr("Warnings"),
                                        qsTr("Errors")]
    property string page: "commands"
    property bool following: true
    property var history: []
    property int historyAt: 0
    property string pending: ""

    function cssColor(value: color): string {
        const part = number => Math.round(number * 255).toString(16).padStart(2, "0")
        return "#" + part(value.r) + part(value.g) + part(value.b)
    }

    function escaped(text: string): string {
        return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    }

    function outputColor(kind: string): string {
        switch (kind) {
        case "command":
            return root.cssColor(Theme.colors.textSecondary)
        case "error":
            return root.cssColor(Theme.colors.dangerText)
        case "exit":
            return root.cssColor(Theme.colors.textTertiary)
        default:
            return root.cssColor(Theme.colors.textPrimary)
        }
    }

    function appendOutput(kind: string, text: string) {
        let body = text
        if (body.endsWith("\n"))
            body = body.substring(0, body.length - 1)
        if (body === "")
            return
        outputText.append("<span style=\"color:" + root.outputColor(kind) + "; white-space:pre-wrap;\">"
                          + root.escaped(body) + "</span>")
    }

    function runCommand(command: string) {
        const text = command.trim()
        if (text === "" || !root.adb.online)
            return
        if (root.adb.dangerKind(text) === "none") {
            root.launch(text)
            return
        }
        root.pending = text
        dangerDialog.open()
    }

    function launch(command: string) {
        root.history = root.history.concat([command]).slice(-100)
        root.historyAt = root.history.length
        input.text = ""
        root.adb.run(command)
    }

    function levelColor(level: string): color {
        switch (level) {
        case "V":
            return Theme.colors.textTertiary
        case "D":
            return Theme.colors.infoText
        case "I":
            return Theme.colors.successText
        case "W":
            return Theme.colors.warningText
        default:
            return Theme.colors.dangerText
        }
    }

    objectName: "adbConsoleWindow"
    width: Theme.size.consoleWindowWidth
    height: Theme.size.consoleWindowHeight
    minimumWidth: Theme.size.consoleWindowMinWidth
    minimumHeight: Theme.size.consoleWindowMinHeight
    visible: false
    title: qsTr("ADB console · %1").arg(root.adb.phoneName)
    color: Theme.glass.base

    Shortcut {
        sequence: "Escape"
        enabled: root.adb.running
        onActivated: root.adb.stop()
    }

    AmbientBackdrop {
        objectName: "adbConsoleAmbience"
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

        objectName: "adbConsoleBar"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: titleBarItem.bottom
        height: Theme.size.workbenchBar
        bodyShown: false
        barOnFrame: true

        barContent: [
            Row {
                id: heading

                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Tile {
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    iconName: "terminal"
                    tone: "slate"
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: qsTr("ADB console")
                    color: Theme.colors.textPrimary
                    font: Theme.type.head.font
                    Accessible.role: Accessible.Heading
                    Accessible.name: text
                }

                Text {
                    objectName: "adbConsolePhone"
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: root.adb.online ? root.adb.phoneName : qsTr("%1 · disconnected").arg(root.adb.phoneName)
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }
            },
            Tabs {
                id: tabs

                objectName: "adbConsoleTabs"
                anchors.verticalCenter: parent.verticalCenter
                x: Math.max(heading.width + Theme.space.lg,
                            Math.min((parent.width - width) / 2, actions.x - width - Theme.space.lg))
                model: [qsTr("Commands"), qsTr("Log")]
                currentIndex: root.page === "commands" ? 0 : 1
                Accessible.name: qsTr("Commands or the phone's log")
                onActivated: index => root.page = index === 0 ? "commands" : "log"
            },
            Row {
                id: actions

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.xs

                Text {
                    objectName: "adbConsoleCount"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.page === "log"
                    textFormat: Text.PlainText
                    text: qsTr("%1 lines").arg(root.adb.logCount)
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                Select {
                    id: levelSelect

                    objectName: "adbConsoleLevel"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.page === "log"
                    width: Theme.size.numberFieldWide
                    dense: true
                    model: root.levelChoices
                    currentIndex: 0
                    Accessible.name: qsTr("Level")
                    onActivated: index => root.adb.setLogLevel(index)
                }

                SearchField {
                    id: filterField

                    objectName: "adbConsoleFilter"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.page === "log"
                    width: Theme.size.fieldWidth
                    dense: true
                    placeholderText: qsTr("Filter the tag and the message")
                    Accessible.name: placeholderText
                    onTextChanged: root.adb.setLogFilter(filterField.text)
                }

                ToolbarButton {
                    objectName: "adbConsolePause"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.page === "log"
                    iconName: root.adb.logging && !root.adb.logPaused ? "pause" : "play"
                    text: root.adb.logging ? (root.adb.logPaused ? qsTr("Resume the log") : qsTr("Pause the log"))
                                           : root.adb.logProblem !== "" ? qsTr("Start the log again") : qsTr("Start the log")
                    selected: root.adb.logging && root.adb.logPaused
                    enabled: root.adb.logging || root.adb.online
                    onClicked: {
                        if (!root.adb.logging)
                            root.adb.startLog()
                        else
                            root.adb.setLogPaused(!root.adb.logPaused)
                    }
                }

                ToolbarButton {
                    objectName: "adbConsoleSave"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.page === "log"
                    iconName: "save"
                    text: qsTr("Save the log…")
                    enabled: root.adb.logCount > 0
                    onClicked: DialogFolders.open(saveDialog, "adbConsole")
                }

                ToolbarButton {
                    objectName: "adbConsoleClearLog"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.page === "log"
                    iconName: "trash"
                    text: qsTr("Clear the log")
                    enabled: root.adb.logCount > 0
                    onClicked: root.adb.clearLog()
                }

                ToolbarButton {
                    objectName: "adbConsoleClear"
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.page === "commands"
                    iconName: "trash"
                    text: qsTr("Clear the output")
                    enabled: outputText.length > 0
                    onClicked: outputText.clear()
                }
            }
        ]
    }

    ContentPanel {
        id: island

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: frame.bottom
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.size.islandGap
        anchors.rightMargin: Theme.size.islandGap
        anchors.bottomMargin: Theme.size.islandGap

        Item {
            id: commandsPage

            objectName: "adbConsoleCommandsPage"
            anchors.fill: parent
            anchors.margins: Theme.size.islandPaddingH
            visible: root.page === "commands"

            Rectangle {
                id: outputFrame

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: inputRow.top
                anchors.bottomMargin: Theme.space.md
                radius: Theme.radius.lg
                color: Theme.glass.well
                border.width: Theme.size.stroke
                border.color: Theme.glass.wellStroke
                clip: true

                Flickable {
                    id: outputScroll

                    objectName: "adbConsoleOutput"
                    anchors.fill: parent
                    anchors.margins: Theme.space.md
                    contentWidth: width
                    contentHeight: outputText.contentHeight
                    boundsBehavior: Flickable.StopAtBounds
                    clip: true

                    T.ScrollBar.vertical: ScrollBar {}

                    onContentHeightChanged: {
                        if (root.following)
                            contentY = Math.max(0, contentHeight - height)
                    }
                    onContentYChanged: {
                        if (root.following !== atYEnd)
                            root.following = atYEnd
                    }

                    TextEdit {
                        id: outputText

                        objectName: "adbConsoleOutputText"
                        width: outputScroll.width
                        activeFocusOnTab: true
                        readOnly: true
                        selectByMouse: true
                        selectByKeyboard: true
                        persistentSelection: true
                        textFormat: TextEdit.RichText
                        wrapMode: TextEdit.WrapAnywhere
                        color: Theme.colors.textPrimary
                        selectionColor: Theme.colors.accentLine
                        selectedTextColor: Theme.colors.textPrimary
                        font: Theme.type.mono.font
                        Accessible.role: Accessible.EditableText
                        Accessible.name: qsTr("Output")
                        Accessible.readOnly: true
                    }
                }

                Text {
                    objectName: "adbConsoleEmpty"
                    anchors.centerIn: parent
                    visible: outputText.length === 0
                    textFormat: Text.PlainText
                    text: qsTr("Commands run on the phone and print here")
                    color: Theme.colors.textTertiary
                    font: Theme.type.text13.font
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                Button {
                    objectName: "adbConsoleBackToBottom"
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: Theme.space.md
                    visible: !root.following
                    small: true
                    iconName: "cd"
                    text: qsTr("Back to the end")
                    onClicked: {
                        root.following = true
                        outputScroll.contentY = Math.max(0, outputScroll.contentHeight - outputScroll.height)
                    }
                }

                FocusRing {
                    visible: outputText.activeFocus
                    baseRadius: Theme.radius.lg
                }
            }

            Item {
                id: inputRow

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: Theme.size.field

                TextFieldBase {
                    id: input

                    objectName: "adbConsoleInput"
                    anchors.left: parent.left
                    anchors.right: runButton.visible ? runButton.left : stopButton.left
                    anchors.rightMargin: Theme.space.sm
                    anchors.verticalCenter: parent.verticalCenter
                    mono: true
                    prefix: "$"
                    enabled: root.adb.online
                    placeholderText: root.adb.online ? qsTr("Command") : qsTr("The phone is disconnected")
                    Accessible.name: qsTr("Command")
                    onAccepted: root.runCommand(input.text)
                    Keys.onUpPressed: event => {
                        if (root.history.length === 0)
                            return
                        root.historyAt = Math.max(0, root.historyAt - 1)
                        input.text = root.history[root.historyAt]
                        event.accepted = true
                    }
                    Keys.onDownPressed: event => {
                        if (root.history.length === 0)
                            return
                        root.historyAt = Math.min(root.history.length, root.historyAt + 1)
                        input.text = root.historyAt < root.history.length ? root.history[root.historyAt] : ""
                        event.accepted = true
                    }
                }

                Button {
                    id: runButton

                    objectName: "adbConsoleRun"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !root.adb.running
                    tone: "primary"
                    iconName: "play"
                    text: qsTr("Run")
                    enabled: root.adb.online && input.text.trim() !== ""
                    onClicked: root.runCommand(input.text)
                }

                Button {
                    id: stopButton

                    objectName: "adbConsoleStopButton"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.adb.running
                    tone: "danger"
                    iconName: "stop"
                    text: qsTr("Stop")
                    onClicked: root.adb.stop()
                }
            }
        }

        Item {
            id: logPage

            objectName: "adbConsoleLogPage"
            anchors.fill: parent
            anchors.margins: Theme.size.islandPaddingH
            visible: root.page === "log"

            ListView {
                id: logList

                objectName: "adbConsoleLogList"
                anchors.fill: parent
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: root.adb.logLines
                Accessible.role: Accessible.List
                Accessible.name: qsTr("The phone's log")

                T.ScrollBar.vertical: ScrollBar {}

                onCountChanged: {
                    if (atYEnd)
                        positionViewAtEnd()
                }

                delegate: Item {
                    id: logRow

                    required property string time
                    required property string level
                    required property string tag
                    required property string message

                    objectName: "adbConsoleLogRow"
                    width: ListView.view.width
                    height: Math.max(Theme.size.consoleLine, messageText.implicitHeight + 2 * Theme.space.xxs)
                    Accessible.role: Accessible.ListItem
                    Accessible.name: [logRow.time, logRow.level, logRow.tag, logRow.message].join(" ")

                    Text {
                        id: timeText

                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: logRow.time
                        color: Theme.colors.textTertiary
                        font: Theme.type.monoSmall.font
                    }

                    Text {
                        id: levelText

                        x: timeText.width + Theme.space.sm
                        width: Theme.size.badge
                        anchors.verticalCenter: parent.verticalCenter
                        horizontalAlignment: Text.AlignHCenter
                        textFormat: Text.PlainText
                        text: logRow.level
                        color: root.levelColor(logRow.level)
                        font: Theme.type.monoSmall.font
                    }

                    Text {
                        id: tagText

                        x: levelText.x + levelText.width + Theme.space.sm
                        width: Theme.size.consoleTag
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: logRow.tag
                        color: Theme.colors.textSecondary
                        font: Theme.type.monoSmall.font
                        elide: Text.ElideRight
                    }

                    Text {
                        id: messageText

                        x: tagText.x + tagText.width + Theme.space.sm
                        width: parent.width - x
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: logRow.message
                        color: Theme.colors.textPrimary
                        font: Theme.type.mono.font
                        wrapMode: Text.WrapAnywhere
                    }
                }
            }

            Text {
                objectName: "adbConsoleLogEmpty"
                anchors.centerIn: parent
                width: Math.min(parent.width - 2 * Theme.space.xxl, implicitWidth)
                visible: root.adb.logCount === 0 && root.adb.logging
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: qsTr("Waiting for the phone's log")
                color: Theme.colors.textTertiary
                font: Theme.type.text13.font
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            InlineAlert {
                objectName: "adbConsoleLogProblem"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                visible: root.adb.logProblem !== ""
                compact: true
                tone: "bad"
                title: root.adb.logProblem
            }
        }
    }

    Dialog {
        id: dangerDialog

        objectName: "adbConsoleDangerDialog"
        iconName: "terminal"
        title: qsTr("Run this command?")
        subtitle: root.adb.phoneName
        acceptText: qsTr("Run")
        rejectText: qsTr("Cancel")
        danger: true
        onAccepted: {
            const text = root.pending
            root.pending = ""
            root.launch(text)
        }
        onRejected: root.pending = ""

        Column {
            width: parent.width
            spacing: Theme.space.md

            Text {
                objectName: "adbConsoleDangerCommand"
                width: parent.width
                textFormat: Text.PlainText
                wrapMode: Text.WrapAnywhere
                text: root.pending
                color: Theme.colors.textPrimary
                font: Theme.type.mono.font
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            Text {
                objectName: "adbConsoleDangerSummary"
                width: parent.width
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: root.adb.dangerSummary(root.pending)
                color: Theme.colors.textSecondary
                font: Theme.type.text13.font
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
        }
    }

    Toast {
        id: notice
    }

    FileDialog {
        id: saveDialog

        title: qsTr("Save the log")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "txt"
        nameFilters: [qsTr("Text files (*.txt)")]
        onAccepted: {
            DialogFolders.remember(saveDialog, "adbConsole")
            if (!root.adb.saveLog(saveDialog.selectedFile))
                notice.show(qsTr("The log could not be saved"), "bad")
        }
    }

    Connections {
        target: root.adb

        function onOutputAdded(kind: string, text: string) {
            root.appendOutput(kind, text)
        }
    }

    Component.onCompleted: {
        chrome.attach()
        if (AppSettings.placeWindow(root, "adbConsole"))
            root.showMaximized()
        else
            root.show()
    }
}
