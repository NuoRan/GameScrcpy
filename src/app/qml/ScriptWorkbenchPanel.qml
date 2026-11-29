pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: panel

    required property ScriptWorkbench bench
    property bool blueprintMode: false
    property var blueprintProblems: []
    property bool open: false
    property int page: 0
    property bool timelineAvailable: false
    property bool externalReferences: false
    property var functionReferences: null
    readonly property var referenceRows: panel.functionReferences !== null
                                          ? (panel.functionReferences.rows ?? [])
                                          : (panel.bench.references.places ?? [])
    readonly property string referenceName: panel.functionReferences !== null
                                            ? String(panel.functionReferences.name ?? "")
                                            : String(panel.bench.references.name ?? "")
    readonly property int referenceCount: panel.functionReferences !== null
                                          ? panel.referenceRows.length
                                          : Number(panel.bench.references.count ?? 0)
    readonly property int referenceMore: panel.functionReferences !== null
                                         ? Math.max(0, Number(panel.functionReferences.count ?? 0)
                                                       - panel.referenceRows.length)
                                         : Number(panel.bench.references.more ?? 0)
    readonly property real barHeight: Theme.size.panelBar
    readonly property real bodyTop: bar.height + Theme.size.stroke

    readonly property var problemRows: {
        const rows = []
        if (panel.blueprintMode) {
            const blueprint = panel.blueprintProblems ?? []
            for (let index = 0; index < blueprint.length; ++index)
                rows.push(blueprint[index])
        }
        const code = panel.bench.problems ?? []
        for (let index = 0; index < code.length; ++index) {
            if (panel.blueprintMode && (code[index].source ?? "") === "blueprint")
                continue
            rows.push(code[index])
        }
        return rows
    }
    readonly property int problemCount: (panel.problemRows ?? []).length

    signal jumped(string path, int line, int column)
    signal blueprintProblemChosen(string page, string node)
    signal blueprintReferenceChosen(string file, string page, string node)
    signal referencesTabOpened()

    function show(page: int) {
        panel.page = page
        panel.open = true
    }

    function showConsole() {
        panel.show(0)
    }

    function showProblems() {
        panel.show(1)
    }

    function colorOf(level: string): color {
        if (level === "error")
            return Theme.colors.dangerText
        if (level === "warning")
            return Theme.colors.warningText
        return Theme.colors.textPrimary
    }

    Connections {
        target: panel.bench

        function onReferencesChanged() {
            panel.functionReferences = null
            panel.show(2)
        }
    }

    Item {
        id: bar

        objectName: "panelBar"
        width: parent.width
        height: panel.barHeight

        TapHandler {
            onDoubleTapped: panel.open = !panel.open
        }

        Tabs {
            id: tabs

            objectName: "panelTabs"
            x: Theme.space.md
            anchors.verticalCenter: parent.verticalCenter
            underline: true
            divided: false
            model: {
                const pages = [qsTr("Log"), { text: qsTr("Problems"), count: panel.problemCount },
                               panel.referenceCount > 0
                               ? { text: qsTr("References"), count: panel.referenceCount } : qsTr("References")]
                if (panel.timelineAvailable)
                    pages.push(qsTr("Timeline"))
                return pages
            }
            currentIndex: panel.open ? panel.page : -1
            onActivated: index => {
                if (panel.open && index === panel.page) {
                    panel.open = false
                    return
                }
                panel.show(index)
                if (index === 2)
                    panel.referencesTabOpened()
            }
        }

        ListView {
            id: lastLine

            objectName: "lastLogLine"
            anchors.left: tabs.right
            anchors.leftMargin: Theme.space.lg
            anchors.right: tools.left
            anchors.rightMargin: Theme.space.sm
            anchors.verticalCenter: parent.verticalCenter
            height: Theme.type.monoSmall.lineHeight
            visible: !panel.open || panel.page !== 0
            interactive: false
            clip: true
            model: panel.bench.consoleLines
            onCountChanged: Qt.callLater(lastLine.positionViewAtEnd)

            delegate: Item {
                id: lastEntry

                required property string text
                required property string level

                width: ListView.view.width
                height: ListView.view.height

                Text {
                    anchors.fill: parent
                    horizontalAlignment: Text.AlignRight
                    verticalAlignment: Text.AlignVCenter
                    textFormat: Text.PlainText
                    text: lastEntry.text
                    elide: Text.ElideLeft
                    color: lastEntry.level === "error" ? Theme.colors.dangerText
                         : lastEntry.level === "warning" ? Theme.colors.warningText : Theme.colors.textTertiary
                    font: Theme.type.monoSmall.font
                }
            }
        }

        Row {
            id: tools

            anchors.right: parent.right
            anchors.rightMargin: Theme.space.sm
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.xxs

            Text {
                objectName: "checking"
                anchors.verticalCenter: parent.verticalCenter
                visible: panel.open && panel.page === 1 && panel.bench.checking
                rightPadding: Theme.space.xs
                textFormat: Text.PlainText
                text: qsTr("Checking…")
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }

            ToolbarButton {
                objectName: "stopCheck"
                anchors.verticalCenter: parent.verticalCenter
                visible: panel.open && panel.page === 1 && panel.bench.checking
                compact: true
                iconName: "stop"
                text: qsTr("Stop the check")
                onClicked: panel.bench.cancelCheck()
            }

            ToolbarButton {
                objectName: "clearConsole"
                anchors.verticalCenter: parent.verticalCenter
                visible: panel.open && panel.page === 0
                compact: true
                iconName: "trash"
                text: qsTr("Clear the log")
                onClicked: panel.bench.clearConsole()
            }

            ToolbarButton {
                objectName: "panelToggle"
                anchors.verticalCenter: parent.verticalCenter
                compact: true
                iconName: panel.open ? "cd" : "cu"
                text: panel.open ? qsTr("Hide the panel") : qsTr("Show the panel")
                onClicked: panel.open = !panel.open
            }
        }
    }

    Rectangle {
        y: bar.height
        width: parent.width
        height: Theme.size.stroke
        visible: panel.open
        color: Theme.glass.divider
    }

    ListView {
        id: consoleView

        property bool following: true

        objectName: "console"
        anchors.fill: parent
        anchors.topMargin: panel.bodyTop
        visible: panel.open && panel.page === 0
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: panel.bench.consoleLines

        Accessible.role: Accessible.List
        Accessible.name: qsTr("Log")

        T.ScrollBar.vertical: ScrollBar {}

        onContentYChanged: consoleView.following = consoleView.atYEnd
        onCountChanged: {
            if (consoleView.following)
                Qt.callLater(consoleView.positionViewAtEnd)
        }

        delegate: Item {
            id: entry

            required property string time
            required property string text
            required property string level
            required property string file
            required property int line
            required property string place

            objectName: "consoleLine"
            width: ListView.view.width
            height: Math.max(Theme.size.treeRow, message.implicitHeight + 2 * Theme.space.xs)

            Accessible.role: Accessible.ListItem
            Accessible.name: entry.text
            Accessible.description: [entry.time, entry.place].filter(part => part !== "").join(" \u00B7 ")

            Rectangle {
                anchors.fill: parent
                visible: entry.level !== "info"
                color: entry.level === "error" ? Theme.colors.dangerSubtle : Theme.colors.warningSubtle
            }

            Text {
                id: stamp

                x: Theme.space.lg
                y: Theme.space.xs
                height: Theme.size.treeRow - 2 * Theme.space.xs
                verticalAlignment: Text.AlignVCenter
                textFormat: Text.PlainText
                text: entry.time
                color: Theme.colors.textTertiary
                font: Theme.type.monoSmall.font
            }

            Text {
                id: message

                anchors.left: stamp.right
                anchors.leftMargin: Theme.space.md
                anchors.right: source.left
                anchors.rightMargin: Theme.space.md
                y: Theme.space.xs
                topPadding: (Theme.size.treeRow - 2 * Theme.space.xs - Theme.type.mono.lineHeight) / 2
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: entry.text
                color: panel.colorOf(entry.level)
                font: Theme.type.mono.font
            }

            Text {
                id: source

                objectName: "consolePlace"
                anchors.right: parent.right
                anchors.rightMargin: Theme.space.lg
                y: Theme.space.xs
                height: Theme.size.treeRow - 2 * Theme.space.xs
                verticalAlignment: Text.AlignVCenter
                textFormat: Text.PlainText
                text: entry.place
                color: placeHover.hovered ? Theme.colors.accentText : Theme.colors.textTertiary
                font: Theme.type.monoSmall.font

                HoverHandler {
                    id: placeHover

                    enabled: entry.file !== ""
                    cursorShape: Qt.PointingHandCursor
                }

                TapHandler {
                    enabled: entry.file !== ""
                    onTapped: panel.jumped(entry.file, entry.line, 1)
                }
            }
        }
    }

    Text {
        objectName: "consoleEmpty"
        anchors.centerIn: consoleView
        width: Math.min(consoleView.width - 2 * Theme.space.xxl, implicitWidth)
        visible: consoleView.visible && consoleView.count === 0
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        text: panel.bench.phone === "" ? qsTr("Mirror a phone to see the logic's log here")
                                       : qsTr("No log lines yet")
        color: Theme.colors.textTertiary
        font: Theme.type.small.font
    }

    ListView {
        id: problemsView

        objectName: "problems"
        anchors.fill: parent
        anchors.topMargin: panel.bodyTop
        anchors.leftMargin: Theme.space.sm
        anchors.rightMargin: Theme.space.sm
        visible: panel.open && panel.page === 1
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: panel.problemRows

        T.ScrollBar.vertical: ScrollBar {}

        header: Item {
            width: problemsView.width
            height: notice.visible ? notice.implicitHeight : 0

            Text {
                id: notice

                width: parent.width
                visible: panel.bench.checkNotice !== "" && panel.problemCount > 0
                leftPadding: Theme.space.sm
                rightPadding: Theme.space.sm
                topPadding: Theme.space.xs
                bottomPadding: Theme.space.xs
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: panel.bench.checkNotice
                color: Theme.colors.warningText
                font: Theme.type.cap.font
            }
        }

        delegate: ListRow {
            id: problem

            required property var modelData
            readonly property bool codeRow: problem.modelData.message !== undefined
            readonly property bool blueprintRow: !problem.codeRow
                                                 || String(problem.modelData.source ?? "") === "blueprint"
            readonly property string label: {
                if (problem.codeRow)
                    return String(problem.modelData.message ?? "")
                const text = String(problem.modelData.text ?? "")
                return text !== "" ? text : String(problem.modelData.title ?? "")
            }
            readonly property string where: {
                if (problem.blueprintRow) {
                    const parts = [problem.modelData.title, problem.modelData.pageTitle]
                    const shown = parts.map(part => String(part ?? "")).filter(part => part !== "")
                                                                        .join(" \u00B7 ")
                    return shown !== "" ? shown : String(problem.modelData.place ?? "")
                }
                if (!problem.codeRow)
                    return ""
                return [problem.modelData.place, problem.modelData.code].map(part => String(part ?? ""))
                                                                        .filter(part => part !== "")
                                                                        .join(" \u00B7 ")
            }
            readonly property string internalDetail: {
                const parts = problem.codeRow
                              ? [problem.modelData.code, problem.modelData.graph, problem.modelData.node,
                                 problem.modelData.pin, problem.modelData.place]
                              : [problem.modelData.detail, problem.modelData.place]
                return parts.map(part => String(part ?? "")).filter(part => part !== "").join(" \u00B7 ")
            }
            readonly property bool reachable: {
                if (!problem.codeRow) {
                    return String(problem.modelData.node ?? "") !== ""
                           || String(problem.modelData.page ?? "") !== ""
                }
                return problem.modelData.inside === true && problem.modelData.file !== ""
            }

            objectName: "problemRow"
            width: ListView.view.width
            height: Theme.size.treeRow
            hoverEnabled: problem.reachable
            iconName: problem.modelData.severity === "error" ? "xc" : "alert"
            iconColor: problem.modelData.severity === "error" ? Theme.colors.dangerText : Theme.colors.warningText
            text: problem.label
            detail: problem.where
            font: Theme.type.small.font
            Accessible.name: [problem.label, problem.where].filter(part => part !== "").join(" \u00B7 ")
            Accessible.description: problem.internalDetail
            onClicked: {
                if (!problem.reachable)
                    return
                if (!problem.codeRow) {
                    panel.blueprintProblemChosen(String(problem.modelData.page ?? ""),
                                                 String(problem.modelData.node ?? ""))
                } else {
                    panel.jumped(problem.modelData.file, problem.modelData.line, problem.modelData.column)
                }
            }

            overlay: TapHandler {
                acceptedButtons: Qt.RightButton
                enabled: problem.internalDetail !== ""
                onTapped: eventPoint => {
                    const local = detailMenu.parent.mapFromItem(null, eventPoint.scenePosition.x,
                                                                eventPoint.scenePosition.y)
                    detailMenu.details = problem.internalDetail
                    detailMenu.x = local.x
                    detailMenu.y = local.y
                    detailMenu.open()
                }
            }
        }
    }

    Menu {
        id: detailMenu

        objectName: "problemDetailsMenu"
        property string details: ""

        MenuItem {
            objectName: "problemCopyDetails"
            iconName: "copy"
            text: qsTr("Copy details")
            onTriggered: panel.bench.copyText(detailMenu.details)
        }
    }

    Text {
        objectName: "problemsEmpty"
        anchors.centerIn: problemsView
        width: Math.min(problemsView.width - 2 * Theme.space.xxl, implicitWidth)
        visible: problemsView.visible && panel.problemCount === 0
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        text: panel.bench.checkNotice !== "" ? panel.bench.checkNotice
              : panel.bench.checking ? qsTr("Checking…")
              : panel.blueprintMode ? qsTr("No problems")
              : !panel.bench.hasLogic ? qsTr("Add logic to check it")
              : qsTr("No problems")
        color: panel.bench.checkNotice !== "" ? Theme.colors.warningText : Theme.colors.textTertiary
        font: Theme.type.small.font

        Accessible.role: Accessible.StaticText
        Accessible.name: text
    }

    ListView {
        id: referencesView

        objectName: "references"
        anchors.fill: parent
        anchors.topMargin: panel.bodyTop
        anchors.leftMargin: Theme.space.sm
        anchors.rightMargin: Theme.space.sm
        visible: panel.open && panel.page === 2 && !panel.externalReferences
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: panel.referenceRows

        T.ScrollBar.vertical: ScrollBar {}

        header: Row {
            objectName: "referencesTitle"
            visible: panel.referenceCount > 0
            height: panel.referenceCount > 0 ? implicitHeight : 0
            leftPadding: Theme.space.sm - Theme.space.xxs
            topPadding: Theme.space.xs
            bottomPadding: Theme.space.sm - Theme.space.xxs
            spacing: Theme.space.sm

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: "search"
                color: Theme.colors.textTertiary
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: qsTr("References to “%1”").arg(panel.referenceName)
                color: Theme.colors.textPrimary
                font: Theme.type.label.font
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: qsTr("%n place(s)", "", panel.referenceCount)
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }
        }

        footer: Item {
            width: referencesView.width
            height: panel.referenceMore > 0 ? moreText.implicitHeight : 0

            Text {
                id: moreText

                objectName: "referencesMore"
                width: parent.width
                visible: panel.referenceMore > 0
                leftPadding: Theme.space.sm
                topPadding: Theme.space.xs
                bottomPadding: Theme.space.xs
                textFormat: Text.PlainText
                text: qsTr("and %n more", "", panel.referenceMore)
                color: Theme.colors.textTertiary
                font: Theme.type.cap.font
            }
        }

        delegate: ListRow {
            id: reference

            required property var modelData
            readonly property bool blueprintRow: panel.functionReferences !== null

            objectName: "referenceRow"
            width: ListView.view.width
            height: Theme.size.panelRow
            iconName: reference.blueprintRow ? "workflow"
                                              : String(reference.modelData.file ?? "").endsWith(".gsbp") ? "workflow"
                                                                                                          : "code"
            text: reference.blueprintRow
                  ? [String(reference.modelData.pageTitle ?? ""), String(reference.modelData.name ?? "")]
                    .filter(part => part !== "").join(" \u00B7 ")
                  : String(reference.modelData.place ?? "") + (String(reference.modelData.text ?? "") !== ""
                                                                ? " \u00B7 " + String(reference.modelData.text) : "")
            detail: reference.blueprintRow ? String(reference.modelData.file ?? "") : ""
            font: Theme.type.small.font
            Accessible.name: [String(reference.text ?? ""), String(reference.detail ?? "")]
                             .filter(part => part !== "").join(" \u00B7 ")
            onClicked: {
                if (reference.blueprintRow) {
                    panel.blueprintReferenceChosen(String(reference.modelData.file ?? ""),
                                                   String(reference.modelData.page ?? ""),
                                                   String(reference.modelData.node ?? ""))
                } else {
                    panel.jumped(reference.modelData.file, reference.modelData.line, reference.modelData.column)
                }
            }
        }
    }

    Text {
        objectName: "referencesEmpty"
        anchors.centerIn: referencesView
        width: Math.min(referencesView.width - 2 * Theme.space.xxl, implicitWidth)
        visible: referencesView.visible && panel.referenceCount === 0
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        text: panel.referenceName !== ""
              ? (panel.functionReferences !== null ? qsTr("No references to %1").arg(panel.referenceName)
                                                   : qsTr("No references to %1 in this profile").arg(panel.referenceName))
              : qsTr("Select a variable or block and choose Find references to list where it is used")
        color: Theme.colors.textTertiary
        font: Theme.type.small.font
    }
}
