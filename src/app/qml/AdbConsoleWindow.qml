pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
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

    objectName: "adbConsoleWindow"
    width: 900
    height: 600
    minimumWidth: 640
    minimumHeight: 400
    visible: false
    title: qsTr("ADB console · %1").arg(root.adb.phoneName)
    color: Theme.glass.base

    AmbientBackdrop {
        z: -1
        anchors.fill: parent
    }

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
        const kind = root.adb.dangerKind(text)
        if (kind === "none") {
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

    Shortcut {
        sequence: "Escape"
        enabled: root.adb.running
        onActivated: root.adb.stop()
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

    Item {
        id: toolbar

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: titleBarItem.bottom
        height: Theme.size.toolbar

        Tabs {
            id: tabs

            objectName: "adbConsoleTabs"
            anchors.left: parent.left
            anchors.leftMargin: Theme.space.lg
            anchors.verticalCenter: parent.verticalCenter
            model: [qsTr("Commands"), qsTr("Log")]
            currentIndex: root.page === "commands" ? 0 : 1
            onActivated: index => root.page = index === 0 ? "commands" : "log"
        }

        Row {
            id: logActions

            anchors.right: parent.right
            anchors.rightMargin: Theme.space.sm
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.xs

            Text {
                objectName: "adbConsoleCount"
                anchors.verticalCenter: parent.verticalCenter
                visible: root.page === "log"
                textFormat: Text.PlainText
                text: qsTr("%1 lines").arg(root.adb.logCount)
                color: Theme.colors.textTertiary
                font.pixelSize: Theme.type.caption.size
            }

            Select {
                id: levelSelect

                objectName: "adbConsoleLevel"
                visible: root.page === "log"
                width: Theme.size.numberFieldWide
                model: root.levelChoices
                currentIndex: 0
                Accessible.name: qsTr("Level")
                onActivated: index => root.adb.setLogLevel(index)
            }

            SearchField {
                id: filterField

                objectName: "adbConsoleFilter"
                visible: root.page === "log"
                width: Theme.size.fieldWidth
                placeholderText: qsTr("Filter the tag and the message")
                Accessible.name: placeholderText
                onTextChanged: root.adb.setLogFilter(filterField.text)
            }

            ToolbarButton {
                objectName: "adbConsolePause"
                visible: root.page === "log"
                iconName: root.adb.logging ? (root.adb.logPaused ? "play" : "pause") : "play"
                text: root.adb.logging ? (root.adb.logPaused ? qsTr("Resume the log") : qsTr("Pause the log"))
                                       : qsTr("Start the log")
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
                visible: root.page === "log"
                iconName: "share"
                text: qsTr("Save the log…")
                onClicked: DialogFolders.open(saveDialog, "adbConsole")
            }

            ToolbarButton {
                objectName: "adbConsoleClearLog"
                visible: root.page === "log"
                iconName: "trash-2"
                text: qsTr("Clear the log")
                onClicked: root.adb.clearLog()
            }

            ToolbarButton {
                objectName: "adbConsoleClear"
                visible: root.page === "commands"
                iconName: "trash-2"
                text: qsTr("Clear the output")
                onClicked: outputText.clear()
            }
        }

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: Theme.size.stroke
            color: Theme.colors.strokeSubtle
        }
    }

    Item {
        id: commandsPage

        objectName: "adbConsoleCommandsPage"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: toolbar.bottom
        anchors.bottom: parent.bottom
        visible: root.page === "commands"

        ContentPanel {
            id: commandsIsland

            anchors.fill: parent
            anchors.margins: Theme.glass.islandGap

            Rectangle {
                id: outputFrame

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: inputRow.top
                anchors.margins: Theme.space.lg
                radius: Theme.radius.lg
                color: Theme.colors.bgSunken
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
                        const atEnd = atYEnd
                        if (root.following !== atEnd)
                            root.following = atEnd
                    }

                    TextEdit {
                        id: outputText

                        objectName: "adbConsoleOutputText"
                        width: outputScroll.width
                        readOnly: true
                        selectByMouse: true
                        persistentSelection: true
                        textFormat: TextEdit.RichText
                        wrapMode: TextEdit.WrapAnywhere
                        color: Theme.colors.textPrimary
                        selectionColor: Theme.colors.accentLine
                        selectedTextColor: Theme.colors.textPrimary
                        font.family: Theme.type.monoFamily
                        font.pixelSize: Theme.type.mono.size
                    }
                }

                Text {
                    objectName: "adbConsoleEmpty"
                    anchors.centerIn: parent
                    visible: outputText.length === 0
                    textFormat: Text.PlainText
                    text: qsTr("Commands run on the phone and print here")
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.label.size
                }

                Button {
                    objectName: "adbConsoleBackToBottom"
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.margins: Theme.space.md
                    visible: !root.following
                    small: true
                    text: qsTr("Back to the bottom")
                    onClicked: {
                        root.following = true
                        outputScroll.contentY = Math.max(0, outputScroll.contentHeight - outputScroll.height)
                    }
                }
            }

            Item {
                id: inputRow

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: Theme.space.lg
                height: Theme.size.control

                Text {
                    id: prompt

                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: "$"
                    color: Theme.colors.textTertiary
                    font.family: Theme.type.monoFamily
                    font.pixelSize: Theme.type.mono.size
                }

                TextField {
                    id: input

                    objectName: "adbConsoleInput"
                    anchors.left: prompt.right
                    anchors.leftMargin: Theme.space.sm
                    anchors.right: runButton.left
                    anchors.rightMargin: Theme.space.sm
                    anchors.verticalCenter: parent.verticalCenter
                    mono: true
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
                    text: qsTr("Run")
                    enabled: root.adb.online && input.text.trim() !== ""
                    onClicked: root.runCommand(input.text)
                }

                Button {
                    objectName: "adbConsoleStopButton"
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.adb.running
                    tone: "danger"
                    iconName: "square"
                    text: qsTr("Stop")
                    onClicked: root.adb.stop()
                }
            }
        }
    }

    Item {
        id: logPage

        objectName: "adbConsoleLogPage"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: toolbar.bottom
        anchors.bottom: parent.bottom
        visible: root.page === "log"
        onVisibleChanged: {
            if (visible && root.adb.online && !root.adb.logging)
                root.adb.startLog()
        }

        ContentPanel {
            anchors.fill: parent
            anchors.margins: Theme.glass.islandGap

            ListView {
                id: logList

                objectName: "adbConsoleLogList"
                anchors.fill: parent
                anchors.margins: Theme.space.lg
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: root.adb.logLines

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
                    height: Math.max(Theme.size.listItem, messageText.implicitHeight + 2 * Theme.space.xxs)

                    Text {
                        id: timeText

                        x: Theme.space.xs
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: logRow.time
                        color: Theme.colors.textTertiary
                        font.family: Theme.type.monoFamily
                        font.pixelSize: Theme.type.caption.size
                    }

                    Rectangle {
                        id: badge

                        x: timeText.x + timeText.width + Theme.space.sm
                        anchors.verticalCenter: parent.verticalCenter
                        width: Theme.size.badge
                        height: Theme.size.badge
                        radius: Theme.radius.xs
                        color: Theme.colors.bgElevated
                        border.width: Theme.size.stroke
                        border.color: Theme.colors.strokeSubtle

                        Text {
                            anchors.centerIn: parent
                            textFormat: Text.PlainText
                            text: logRow.level
                            color: {
                                switch (logRow.level) {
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
                            font.pixelSize: Theme.type.micro.size
                            font.weight: Theme.type.micro.weight
                        }
                    }

                    Text {
                        id: tagText

                        x: badge.x + badge.width + Theme.space.sm
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, Theme.size.previewLong)
                        textFormat: Text.PlainText
                        text: logRow.tag
                        color: Theme.colors.textSecondary
                        font.family: Theme.type.monoFamily
                        font.pixelSize: Theme.type.caption.size
                        elide: Text.ElideRight
                    }

                    Text {
                        id: messageText

                        x: tagText.x + Theme.size.previewLong + Theme.space.sm
                        width: parent.width - x - Theme.space.xs
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: logRow.message
                        color: Theme.colors.textPrimary
                        font.family: Theme.type.monoFamily
                        font.pixelSize: Theme.type.mono.size
                        wrapMode: Text.WrapAnywhere
                        elide: Text.ElideRight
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
                font.pixelSize: Theme.type.label.size
            }

            Text {
                objectName: "adbConsoleLogProblem"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: Theme.space.lg
                visible: root.adb.logProblem !== ""
                textFormat: Text.PlainText
                text: root.adb.logProblem
                color: Theme.colors.dangerText
                font.pixelSize: Theme.type.caption.size
            }
        }
    }

    Dialog {
        id: dangerDialog

        objectName: "adbConsoleDangerDialog"
        title: qsTr("Run this command?")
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
                font.family: Theme.type.monoFamily
                font.pixelSize: Theme.type.mono.size
            }

            Text {
                objectName: "adbConsoleDangerSummary"
                width: parent.width
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: root.adb.dangerSummary(root.pending)
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.label.size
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
