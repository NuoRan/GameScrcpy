pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: prompts

    signal attentionWanted(string question)

    function question(): string {
        if (McpServer.approval !== "")
            return qsTr("Let %1 use GameScrcpy?").arg(McpServer.approval)
        return prompts.questionOf(McpServer.confirmation)
    }

    function questionOf(asked: var): string {
        const client = asked.client ?? ""
        switch (asked.kind ?? "") {
        case "apply":
            return qsTr("Let %1 change %2?").arg(client).arg(asked.name ?? "")
        case "record":
            return qsTr("Let %1 record %2?").arg(client).arg(asked.phone ?? "")
        case "tool":
            return qsTr("Let %1 use the tool %2 of the extension %3?").arg(client).arg(asked.title ?? "")
                .arg(asked.extension ?? "")
        }
        return qsTr("Let %1 run a script on %2?").arg(client).arg(asked.phone ?? "")
    }

    function sync() {
        if (approval.visible || runConfirm.visible)
            return
        if (McpServer.approval !== "") {
            approval.client = McpServer.approval
            approval.answered = false
            approval.open()
            return
        }
        if (McpServer.confirmation.id !== undefined) {
            runConfirm.shown = McpServer.confirmation
            runConfirm.answered = false
            quiet.checkState = Qt.Unchecked
            runConfirm.open()
        }
    }

    function showDraft(client: string, target: string, viewOnly: bool) {
        draft.client = client
        draft.target = target
        draft.viewOnly = viewOnly
        draft.failure = ""
        draft.shown = McpServer.draftPreview(target, client)
        if ((draft.shown.target ?? "") === "")
            return
        draft.open()
    }

    function countdownText(milliseconds: real): string {
        const seconds = Math.ceil(Math.max(0, milliseconds) / 1000)
        return Math.floor(seconds / 60) + ":" + (seconds % 60 < 10 ? "0" : "") + seconds % 60
    }

    function fileIcon(path: string): string {
        if (path.endsWith(".gsbp"))
            return "workflow"
        if (path.endsWith(".ts") || path.endsWith(".js"))
            return "code"
        if (path.endsWith(".json"))
            return "layers"
        return "file"
    }

    Connections {
        target: McpServer

        function onApprovalChanged() {
            if (approval.visible && !approval.answered && McpServer.approval !== approval.client)
                approval.close()
            Qt.callLater(prompts.sync)
        }

        function onConfirmationChanged() {
            if (runConfirm.visible && !runConfirm.answered && McpServer.confirmation.id !== runConfirm.shown.id)
                runConfirm.close()
            Qt.callLater(prompts.sync)
        }

        function onAttentionWanted() {
            prompts.attentionWanted(prompts.question())
        }

        function onDraftWritten(client: string, target: string) {
            draftNotice.client = client
            draftNotice.target = target
            draftNotice.show(qsTr("%1 wrote a draft").arg(client), "info")
        }
    }

    Component.onCompleted: sync()

    component FileLine: Item {
        id: line

        property var file: ({})
        property bool open: false
        readonly property string diffText: line.file.diff ?? ""

        signal toggled()

        width: parent ? parent.width : 0
        height: row.height + (line.open && line.diffText !== "" ? diffBox.height + Theme.space.xs : 0)

        activeFocusOnTab: line.diffText !== ""
        Accessible.role: line.diffText !== "" ? Accessible.Button : Accessible.ListItem
        Accessible.name: line.file.path ?? ""
        Accessible.onPressAction: if (line.diffText !== "") line.toggled()
        Keys.onSpacePressed: if (line.diffText !== "") line.toggled()
        Keys.onReturnPressed: if (line.diffText !== "") line.toggled()
        Keys.onEnterPressed: if (line.diffText !== "") line.toggled()

        Item {
            id: row

            width: parent.width
            height: Theme.size.mcpFileRow

            FocusRing {
                visible: line.activeFocus
                baseRadius: Theme.radius.md
            }

            Icon {
                id: lineIcon

                anchors.verticalCenter: parent.verticalCenter
                name: line.file.conflict === true ? "alert" : prompts.fileIcon(String(line.file.path ?? ""))
                color: line.file.conflict === true ? Theme.colors.warningText : Theme.colors.textTertiary
            }

            Text {
                anchors.left: lineIcon.right
                anchors.leftMargin: Theme.space.sm
                anchors.right: counts.left
                anchors.rightMargin: Theme.space.sm
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: line.file.path ?? ""
                elide: Text.ElideMiddle
                color: Theme.colors.textPrimary
                font: Theme.type.mono.font
            }

            Row {
                id: counts

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.xs

                StatusPill {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: line.file.conflict === true
                    tone: "warn"
                    text: qsTr("Changed since the draft")
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: line.file.state === "removed" || line.file.created === true
                    textFormat: Text.PlainText
                    text: line.file.state === "removed" ? qsTr("removed")
                                                        : qsTr("new, %n line(s)", "", line.file.added ?? 0)
                    color: Theme.colors.textSecondary
                    font: Theme.type.mono.font
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: line.file.state !== "removed" && line.file.created !== true
                    textFormat: Text.PlainText
                    text: "+" + (line.file.added ?? 0)
                    color: Theme.colors.successText
                    font: Theme.type.mono.font
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: line.file.state !== "removed" && line.file.created !== true
                    textFormat: Text.PlainText
                    text: "\u2212" + (line.file.removed ?? 0)
                    color: Theme.colors.dangerText
                    font: Theme.type.mono.font
                }
            }

            HoverHandler {
                enabled: line.diffText !== ""
                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                enabled: line.diffText !== ""
                onTapped: line.toggled()
            }
        }

        Rectangle {
            id: diffBox

            objectName: "mcpFileDiff"
            y: row.height + Theme.space.xs
            visible: line.open && line.diffText !== ""
            width: parent.width
            height: diffLines.implicitHeight + 2 * Theme.space.sm
            radius: Theme.radius.thumb
            color: Theme.glass.codeBg
            clip: true

            Column {
                id: diffLines

                x: Theme.space.md
                y: Theme.space.sm
                width: parent.width - 2 * Theme.space.md

                Repeater {
                    model: line.open ? line.diffText.split("\n") : []

                    delegate: Text {
                        id: diffRow

                        required property string modelData

                        width: parent ? parent.width : implicitWidth
                        textFormat: Text.PlainText
                        text: diffRow.modelData
                        color: diffRow.modelData.startsWith("+") ? Theme.colors.successText
                             : diffRow.modelData.startsWith("-") ? Theme.colors.dangerText
                             : diffRow.modelData.startsWith("@@") ? Theme.colors.infoText
                             : Theme.colors.textSecondary
                        font: Theme.type.codeBox.font
                        wrapMode: Text.WrapAnywhere
                    }
                }
            }
        }
    }

    Toast {
        id: draftNotice

        property string client
        property string target

        objectName: "mcpDraftNotice"
        iconName: "bot"
        actionText: qsTr("View")
        onActionTriggered: prompts.showDraft(draftNotice.client, draftNotice.target, false)
    }

    Dialog {
        id: draft

        property string client
        property string target
        property bool viewOnly: false
        property var shown: ({})
        property string failure
        readonly property var files: draft.shown.files ?? []

        objectName: "mcpDraft"
        iconName: "bot"
        tone: "violet"
        implicitWidth: Theme.size.mcpDraftDialog
        title: qsTr("%1 wrote a draft").arg(draft.client)
        subtitle: qsTr("%1 · MCP").arg(draft.shown.name ?? "")
        acceptText: draft.viewOnly ? "" : qsTr("Use it")
        rejectText: draft.viewOnly ? qsTr("Close") : qsTr("Discard")
        alternativeText: draft.shown.previewable === true && !draft.viewOnly ? qsTr("View in the editor") : ""
        alternativeIcon: "pencil"
        onAccepted: {
            const result = McpServer.applyDraft(draft.target, draft.client)
            if (result.ok !== true) {
                draft.failure = result.problem ?? ""
                draft.open()
            }
        }
        onRejected: {
            if (!draft.viewOnly)
                McpServer.discardDraft(draft.target, draft.client)
        }
        onAlternativeChosen: DeviceManager.openDraftPreview(draft.target)

        Column {
            width: draft.availableWidth

            Row {
                visible: draft.shown.keymap === true
                width: parent.width
                spacing: Theme.space.md
                bottomPadding: Theme.space.md

                Repeater {
                    model: [{ label: qsTr("Now"), keys: draft.shown.beforeKeys ?? [] },
                            { label: qsTr("Draft"), keys: draft.shown.afterKeys ?? [] }]

                    delegate: Column {
                        id: side

                        required property var modelData

                        width: (draft.availableWidth - Theme.space.md) / 2
                        spacing: Theme.space.sm - Theme.space.xxs

                        Text {
                            textFormat: Text.PlainText
                            text: side.modelData.label
                            color: Theme.colors.textTertiary
                            font: Theme.type.cap.font
                        }

                        DraftKeysPreview {
                            width: parent.width
                            height: Theme.size.mcpDraftThumb
                            keys: side.modelData.keys
                            target: draft.target
                        }
                    }
                }
            }

            Column {
                objectName: "mcpDraftFiles"
                width: parent.width
                spacing: Theme.space.xs

                Repeater {
                    model: draft.files

                    delegate: FileLine {
                        id: draftFile

                        required property var modelData

                        file: draftFile.modelData
                        onToggled: draftFile.open = !draftFile.open
                    }
                }
            }

            Text {
                width: parent.width
                visible: draft.failure !== ""
                topPadding: Theme.space.md
                textFormat: Text.PlainText
                text: draft.failure
                color: Theme.colors.dangerText
                font: Theme.type.cap.font
                wrapMode: Text.Wrap
            }
        }
    }

    Dialog {
        id: approval

        property string client
        property bool answered: false

        function answer(how: string) {
            approval.answered = true
            approval.close()
            if (how === "run")
                McpServer.approveForRun(approval.client)
            else if (how === "once")
                McpServer.approveOnce(approval.client)
            else
                McpServer.refuseClient(approval.client)
        }

        objectName: "mcpApproval"
        iconName: "plug"
        tone: "violet"
        implicitWidth: Theme.size.mcpApprovalDialog
        title: qsTr("Let %1 use GameScrcpy?").arg(approval.client)
        subtitle: qsTr("Connects through MCP")
        subtitleInfo: qsTr("A named pipe on this computer; no network port is opened.")
        acceptText: McpServer.approvalLastsRun ? qsTr("Allow until GameScrcpy closes") : qsTr("Allow")
        rejectText: qsTr("Refuse")
        onAccepted: {
            approval.answered = true
            if (McpServer.approvalLastsRun)
                McpServer.approveForRun(approval.client)
            else
                McpServer.approveOnce(approval.client)
        }
        onRejected: {
            approval.answered = true
            McpServer.refuseClient(approval.client)
        }
        onClosed: {
            if (!approval.answered && McpServer.approval === approval.client)
                McpServer.refuseClient(approval.client)
            Qt.callLater(prompts.sync)
        }

        footer: Item {
            implicitHeight: Theme.size.buttonSmall + Theme.size.dialogFootTop + Theme.size.dialogFootBottom

            Button {
                objectName: "reject"
                x: Theme.size.dialogPadding
                y: Theme.size.dialogFootTop
                small: true
                tone: "ghost"
                text: qsTr("Refuse")
                onClicked: approval.answer("refuse")
            }

            Row {
                anchors.right: parent.right
                anchors.rightMargin: Theme.size.dialogPadding
                y: Theme.size.dialogFootTop
                spacing: Theme.space.sm

                Button {
                    objectName: "alternative"
                    visible: McpServer.approvalLastsRun
                    small: true
                    text: qsTr("Just this once")
                    onClicked: approval.answer("once")
                }

                Button {
                    objectName: "accept"
                    focus: true
                    small: true
                    tone: "primary"
                    text: approval.acceptText
                    onClicked: approval.answer(McpServer.approvalLastsRun ? "run" : "once")
                }
            }
        }

        Column {
            width: approval.availableWidth
            spacing: Theme.space.sm

            Repeater {
                model: [
                    { icon: "code", text: qsTr("Look up the script API and the profile format") },
                    { icon: "history", text: qsTr("Try logic on recordings, step by step, without touching a phone") },
                    { icon: "image", text: qsTr("See a phone's current picture and find pictures in it") },
                    { icon: "terminal", text: qsTr("Read GameScrcpy's log") },
                    { icon: "pencil", text: qsTr("Change profiles, components, tasks and blueprints in a draft; you confirm before a draft is used") },
                    { icon: "phone", text: qsTr("Run scripts on a phone; you confirm every run") },
                    { icon: "record", text: qsTr("Record a phone; you confirm every recording") },
                    { icon: "keyboard", text: qsTr("Suggest controls in the keymap editor; you accept each one") },
                    { icon: "puzzle", text: qsTr("Make extensions; you install them yourself") }
                ]

                delegate: Row {
                    id: ability

                    required property var modelData

                    width: parent ? parent.width : implicitWidth
                    spacing: Theme.space.sm

                    Icon {
                        id: abilityIcon

                        y: (Theme.type.text13.lineHeight - height) / 2
                        name: ability.modelData.icon
                        color: Theme.colors.textSecondary
                    }

                    Text {
                        width: ability.width - abilityIcon.width - ability.spacing
                        textFormat: Text.PlainText
                        text: ability.modelData.text
                        color: Theme.colors.textPrimary
                        font: Theme.type.text13.font
                        lineHeight: Theme.type.text13.lineHeight
                        lineHeightMode: Text.FixedHeight
                        wrapMode: Text.Wrap
                    }
                }
            }
        }
    }

    Dialog {
        id: runConfirm

        property var shown: ({})
        property bool answered: false
        property real shownAt: 0
        property real now: 0
        readonly property real leftMs: (runConfirm.shown.deadlineMs ?? 0) - (runConfirm.now - runConfirm.shownAt)
        readonly property string kind: runConfirm.shown.kind ?? ""
        readonly property bool applying: runConfirm.kind === "apply"
        readonly property bool running: runConfirm.kind === "run"
        readonly property bool recording: runConfirm.kind === "record"
        readonly property bool tooling: runConfirm.kind === "tool"
        readonly property var files: runConfirm.shown.files ?? []
        readonly property int conflicts: runConfirm.shown.conflicts ?? 0
        readonly property real bodyLimit: (runConfirm.parent ? runConfirm.parent.height : 0) - 2 * Theme.space.x4
                                          - runConfirm.implicitHeaderHeight - runConfirm.implicitFooterHeight
                                          - runConfirm.topPadding - runConfirm.bottomPadding

        objectName: "mcpConfirm"
        iconName: runConfirm.applying ? "pencil" : runConfirm.recording ? "record" : runConfirm.tooling ? "puzzle" : "terminal"
        tone: "violet"
        implicitWidth: Theme.size.mcpConfirmDialog
        title: prompts.questionOf(runConfirm.shown)
        subtitle: runConfirm.applying ? qsTr("Through MCP · %n file(s)", "", runConfirm.files.length)
                  : runConfirm.running || runConfirm.tooling
                    ? qsTr("Through MCP · %n second(s) at most", "", runConfirm.shown.seconds ?? 60)
                    : qsTr("Through MCP")
        acceptText: runConfirm.applying ? qsTr("Save the changes")
                    : runConfirm.recording ? qsTr("Start recording")
                    : qsTr("Run")
        rejectText: qsTr("Refuse")
        alternativeText: runConfirm.applying ? qsTr("View the draft") : ""
        alternativeIcon: "diff"
        alternativeCloses: false
        footNote: runConfirm.shown.deadlineMs !== undefined
                  ? qsTr("Refused automatically in %1").arg(prompts.countdownText(runConfirm.leftMs)) : ""
        onShownChanged: {
            runConfirm.shownAt = Date.now()
            runConfirm.now = runConfirm.shownAt
        }
        onAccepted: {
            runConfirm.answered = true
            McpServer.answer(runConfirm.shown.id, true, (runConfirm.running || runConfirm.tooling) && quiet.checked)
        }
        onRejected: {
            runConfirm.answered = true
            McpServer.answer(runConfirm.shown.id, false)
        }
        onAlternativeChosen: prompts.showDraft(runConfirm.shown.client ?? "", runConfirm.shown.target ?? "", true)
        onClosed: {
            if (!runConfirm.answered && McpServer.confirmation.id === runConfirm.shown.id)
                McpServer.answer(runConfirm.shown.id, false)
            Qt.callLater(prompts.sync)
        }

        Timer {
            objectName: "refusalClock"
            interval: 1000
            repeat: true // source-rule-allow R9: the countdown shows when an unanswered question is refused
            running: runConfirm.visible
            onTriggered: runConfirm.now = Date.now()
        }

        Flickable {
            id: scroller

            width: runConfirm.availableWidth
            height: implicitHeight
            implicitHeight: Math.max(0, Math.min(body.implicitHeight, runConfirm.bodyLimit))
            contentWidth: width
            contentHeight: body.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            clip: true

            T.ScrollBar.vertical: ScrollBar {}

            Column {
                id: body

                width: scroller.width
                spacing: Theme.space.sm

                Text {
                    objectName: "mcpConflicts"
                    width: parent.width
                    visible: runConfirm.applying && runConfirm.conflicts > 0
                    textFormat: Text.PlainText
                    text: qsTr("%n file(s) changed in GameScrcpy after the AI made its draft; saving replaces them with the draft.", "",
                               runConfirm.conflicts)
                    color: Theme.colors.warningText
                    font: Theme.type.cap.font
                    wrapMode: Text.Wrap
                }

                Column {
                    objectName: "mcpFiles"
                    width: parent.width
                    visible: runConfirm.applying
                    spacing: Theme.space.sm - Theme.space.xxs

                    Repeater {
                        model: runConfirm.files

                        delegate: FileLine {
                            id: confirmFile

                            required property var modelData

                            objectName: "mcpFileRow"
                            file: confirmFile.modelData
                            onToggled: confirmFile.open = !confirmFile.open
                        }
                    }
                }

                Text {
                    width: parent.width
                    visible: runConfirm.recording
                    textFormat: Text.PlainText
                    text: qsTr("It records like the record button of the mirror window. %1 can stop it and try its logic on the recording.")
                          .arg(runConfirm.shown.client ?? "")
                    color: Theme.colors.textSecondary
                    font: Theme.type.text13.font
                    wrapMode: Text.Wrap
                }

                Text {
                    width: parent.width
                    visible: runConfirm.running && (runConfirm.shown.functionName ?? "") !== ""
                    textFormat: Text.PlainText
                    text: qsTr("Runs the function %1 from the logic of %2 (%3):").arg(runConfirm.shown.functionName ?? "")
                          .arg(runConfirm.shown.profile ?? "").arg(runConfirm.shown.file ?? "")
                    color: Theme.colors.textSecondary
                    font: Theme.type.text13.font
                    wrapMode: Text.Wrap
                }

                Text {
                    objectName: "mcpToolDescription"
                    width: parent.width
                    visible: runConfirm.tooling
                    textFormat: Text.PlainText
                    text: qsTr("The extension says the tool does this: %1").arg(runConfirm.shown.description ?? "")
                    color: Theme.colors.textSecondary
                    font: Theme.type.text13.font
                    wrapMode: Text.Wrap
                }

                Text {
                    width: parent.width
                    visible: runConfirm.tooling
                    textFormat: Text.PlainText
                    text: qsTr("Its logic runs in the extension's sandbox and may act on your phones. %1 gives it:")
                          .arg(runConfirm.shown.client ?? "")
                    color: Theme.colors.textSecondary
                    font: Theme.type.text13.font
                    wrapMode: Text.Wrap
                }

                Rectangle {
                    width: parent.width
                    height: code.implicitHeight + 2 * Theme.space.sm + Theme.space.xxs
                    visible: runConfirm.running || runConfirm.tooling
                    radius: Theme.radius.thumb
                    color: Theme.glass.codeBg

                    TextEdit {
                        id: code

                        objectName: "mcpCode"
                        x: Theme.space.md
                        y: Theme.space.sm + Theme.space.xxs / 2
                        width: parent.width - 2 * Theme.space.md
                        readOnly: true
                        selectByMouse: true
                        textFormat: TextEdit.PlainText
                        text: runConfirm.tooling ? (runConfirm.shown.arguments ?? "") : (runConfirm.shown.code ?? "")
                        color: Theme.colors.textPrimary
                        selectionColor: Theme.colors.accentLine
                        selectedTextColor: Theme.colors.textPrimary
                        font: Theme.type.codeBox.font
                        wrapMode: TextEdit.WrapAnywhere
                    }
                }

                Checkbox {
                    id: quiet

                    objectName: "mcpQuiet"
                    visible: (runConfirm.running || runConfirm.tooling) && runConfirm.shown.quiet === true
                    text: runConfirm.tooling ? qsTr("Don't ask again for this tool until GameScrcpy closes")
                                          : qsTr("Don't ask again for this phone until GameScrcpy closes")
                    onToggled: on => checkState = on ? Qt.Checked : Qt.Unchecked
                }
            }
        }
    }
}
