pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: page

    required property string serial
    property string openedSerial: ""
    property bool transfersOpen: false
    property int lastRow: -1
    readonly property string currentPlace: {
        let best = ""
        for (const place of PhoneFiles.places) {
            const inside = PhoneFiles.folder === place.path || PhoneFiles.folder.startsWith(place.path + "/")
            if (inside && place.path.length > best.length)
                best = place.path
        }
        return best
    }
    readonly property bool canChange: PhoneFiles.online && !PhoneFiles.busy
    readonly property string folderName: PhoneFiles.crumbs.length > 1
                                         ? PhoneFiles.crumbs[PhoneFiles.crumbs.length - 1].name : qsTr("Phone storage")
    readonly property bool browsingRoot: PhoneFiles.crumbs.length <= 1
    readonly property int transferRow: Theme.size.fileRow + Theme.space.md
    readonly property var pictures: ["png", "jpg", "jpeg", "webp", "gif", "heic", "bmp"]
    readonly property var videos: ["mp4", "mkv", "webm", "mov", "3gp"]

    signal back()

    function openPhone() {
        if (page.serial === page.openedSerial)
            return
        page.openedSerial = page.serial
        PhoneFiles.open(page.serial)
    }

    function askDelete() {
        if (PhoneFiles.selectedCount > 0 && page.canChange)
            deleteDialog.open()
    }

    function askRename() {
        if (PhoneFiles.selectedName !== "" && page.canChange)
            renameDialog.start(PhoneFiles.selectedName)
    }

    function askFolder() {
        if (page.canChange)
            folderDialog.start(qsTr("New folder"))
    }

    function chooseDownload() {
        if (PhoneFiles.selectedCount > 0 && PhoneFiles.online)
            DialogFolders.open(downloadPicker, "downloads")
    }

    function useFolderForDrops() {
        if (page.browsingRoot || !PhoneFiles.online)
            return
        if (AppSettings.setValue("files.pushFolder", PhoneFiles.folder))
            notice.show(qsTr("Files dropped on a mirror window now go to %1").arg(PhoneFiles.folder), "ok")
        else
            notice.show(qsTr("The folder %1 cannot be used").arg(PhoneFiles.folder), "warn")
    }

    function openRow(row: int) {
        page.lastRow = -1
        PhoneFiles.enter(row)
    }

    function dragOut(row: int) {
        if (!PhoneFiles.isSelected(row))
            PhoneFiles.select(row, Qt.NoModifier)
        const problem = PhoneFiles.prepareDrag()
        if (problem === "")
            return
        dragNotice.actionText = PhoneFiles.selectedCount > 0 && PhoneFiles.online ? qsTr("Download to computer") : ""
        dragNotice.show(problem, "warn")
    }

    function moveSelection(step: int, modifiers: int) {
        if (list.count === 0)
            return
        const row = Math.max(0, Math.min(list.count - 1, page.lastRow < 0 ? 0 : page.lastRow + step))
        PhoneFiles.select(row, modifiers)
        page.lastRow = row
        list.positionViewAtIndex(row, ListView.Contain)
    }

    function iconOf(name: string, directory: bool): string {
        if (directory)
            return "folder"
        const dot = name.lastIndexOf(".")
        const extension = dot > 0 ? name.substring(dot + 1).toLowerCase() : ""
        if (pictures.indexOf(extension) >= 0)
            return "image"
        if (videos.indexOf(extension) >= 0)
            return "monplay"
        return "file"
    }

    function whenText(modified: var): string {
        if (!modified)
            return ""
        const now = new Date()
        const day = new Date(modified.getFullYear(), modified.getMonth(), modified.getDate())
        const today = new Date(now.getFullYear(), now.getMonth(), now.getDate())
        const days = Math.round((today - day) / 86400000)
        const time = Qt.formatTime(modified, "HH:mm")
        if (days === 0)
            return qsTr("Today %1").arg(time)
        if (days === 1)
            return qsTr("Yesterday %1").arg(time)
        if (modified.getFullYear() === now.getFullYear())
            return Qt.formatDateTime(modified, "MM-dd HH:mm")
        return Qt.formatDate(modified, "yyyy-MM-dd")
    }

    function transferText(status: string, done: real, total: real, message: string): string {
        switch (status) {
        case "queued":
            return qsTr("Waiting")
        case "running":
            return total > 0 ? qsTr("%1 of %2").arg(PhoneFiles.sizeText(done)).arg(PhoneFiles.sizeText(total))
                             : qsTr("Starting…")
        case "done":
            return qsTr("Done")
        case "cancelled":
            return qsTr("Cancelled")
        default:
            return message !== "" ? message : qsTr("Failed")
        }
    }

    onSerialChanged: page.openPhone()
    Component.onCompleted: page.openPhone()
    Component.onDestruction: PhoneFiles.close()

    Connections {
        target: PhoneFiles

        function onNotice(text: string, tone: string) {
            notice.show(text, tone)
        }

        function onFolderChanged() {
            page.lastRow = -1
        }
    }

    Column {
        id: places

        objectName: "filesPlaces"
        width: Theme.size.filePlaces
        spacing: Theme.space.xxs

        Repeater {
            model: PhoneFiles.places

            delegate: ListRow {
                id: place

                required property var modelData

                objectName: "filesPlace"
                width: places.width
                iconName: modelData.icon ?? "folder"
                text: modelData.name
                current: page.currentPlace === modelData.path
                enabled: PhoneFiles.online
                Accessible.role: Accessible.PageTab
                Accessible.selected: current
                onClicked: PhoneFiles.openFolder(modelData.path)
            }
        }
    }

    Item {
        id: main

        anchors.left: places.right
        anchors.leftMargin: Theme.space.lg
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom

        Item {
            id: pathBar

            width: parent.width
            height: Theme.size.buttonSmall

            Row {
                id: crumbRow

                objectName: "filesCrumbs"
                anchors.left: parent.left
                anchors.right: actions.left
                anchors.rightMargin: Theme.space.md
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.xs
                clip: true

                Repeater {
                    model: PhoneFiles.crumbs

                    delegate: T.AbstractButton {
                        id: crumb

                        required property var modelData
                        required property int index
                        readonly property bool last: index === PhoneFiles.crumbs.length - 1
                        readonly property string label: modelData.name !== "" ? modelData.name : qsTr("Internal storage")

                        objectName: last ? "filesCrumbHere" : "filesCrumb"
                        anchors.verticalCenter: parent.verticalCenter
                        enabled: !last
                        hoverEnabled: true
                        focusPolicy: Qt.TabFocus
                        text: label
                        Accessible.name: label
                        onClicked: PhoneFiles.openFolder(modelData.path)

                        contentItem: Text {
                            textFormat: Text.PlainText
                            text: crumb.last ? crumb.label : crumb.label + " ›"
                            color: crumb.last ? Theme.colors.textPrimary
                                              : crumb.hovered ? Theme.colors.textPrimary : Theme.colors.textSecondary
                            font: crumb.last ? Theme.type.label.font : Theme.type.cap.font
                            elide: Text.ElideMiddle
                        }

                        background: FocusRing {
                            visible: crumb.visualFocus
                            baseRadius: Theme.radius.xs
                        }
                    }
                }
            }

            Row {
                id: actions

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Button {
                    objectName: "filesNewFolder"
                    small: true
                    tone: "ghost"
                    iconName: "plus"
                    text: qsTr("New folder")
                    enabled: page.canChange
                    onClicked: page.askFolder()
                }

                Button {
                    objectName: "filesUpload"
                    small: true
                    iconName: "up"
                    text: qsTr("Upload…")
                    enabled: PhoneFiles.online
                    onClicked: DialogFolders.open(uploadPicker, "files")
                }

                Button {
                    objectName: "filesDownload"
                    small: true
                    tone: "primary"
                    iconName: "down"
                    text: qsTr("Download to computer")
                    enabled: PhoneFiles.online && PhoneFiles.selectedCount > 0
                    onClicked: page.chooseDownload()
                }
            }
        }

        InlineAlert {
            id: alert

            objectName: "filesProblem"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: pathBar.bottom
            anchors.topMargin: Theme.space.md - Theme.space.xxs
            visible: PhoneFiles.problem !== ""
            tone: "warn"
            title: PhoneFiles.problem
            technicalDetail: PhoneFiles.problemDetail
            actionText: PhoneFiles.online ? qsTr("Try again") : ""
            onActionTriggered: PhoneFiles.refresh()
        }

        Card {
            id: table

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: PhoneFiles.problem !== "" ? alert.bottom : pathBar.bottom
            anchors.bottom: PhoneFiles.transferCount > 0 ? transfersPanel.top : parent.bottom
            anchors.topMargin: Theme.space.md - Theme.space.xxs
            anchors.bottomMargin: PhoneFiles.transferCount > 0 ? Theme.space.md - Theme.space.xxs : 0

            FileColumns {
                id: columns

                x: Theme.space.xs + Theme.space.xxs
                y: Theme.space.xs + Theme.space.xxs
                width: table.width - 2 * x
                height: Theme.size.fileHeader
                iconName: ""
                name: qsTr("Name")
                size: qsTr("Size")
                when: qsTr("Modified")
                header: true
            }

            ListView {
                id: list

                objectName: "filesList"
                x: columns.x
                width: columns.width
                anchors.top: columns.bottom
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Theme.space.xs + Theme.space.xxs
                clip: true
                focus: true
                activeFocusOnTab: true
                boundsBehavior: Flickable.StopAtBounds
                model: PhoneFiles.entries
                Accessible.role: Accessible.List
                Accessible.name: qsTr("Files on the phone")

                T.ScrollBar.vertical: ScrollBar {}

                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Delete) {
                        page.askDelete()
                    } else if (event.key === Qt.Key_F2) {
                        page.askRename()
                    } else if (event.key === Qt.Key_Backspace) {
                        PhoneFiles.up()
                    } else if (event.key === Qt.Key_F5) {
                        PhoneFiles.refresh()
                    } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                        if (page.lastRow >= 0 && PhoneFiles.isSelected(page.lastRow))
                            page.openRow(page.lastRow)
                    } else if (event.key === Qt.Key_A && (event.modifiers & Qt.ControlModifier)) {
                        PhoneFiles.selectAll()
                    } else if (event.key === Qt.Key_Escape && PhoneFiles.selectedCount > 0) {
                        PhoneFiles.clearSelection()
                    } else if (event.key === Qt.Key_Up || event.key === Qt.Key_Down) {
                        page.moveSelection(event.key === Qt.Key_Up ? -1 : 1, event.modifiers & Qt.ShiftModifier)
                    } else {
                        return
                    }
                    event.accepted = true
                }

                TapHandler {
                    onTapped: {
                        PhoneFiles.clearSelection()
                        list.forceActiveFocus()
                    }
                }

                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: eventPoint => {
                        PhoneFiles.clearSelection()
                        const at = list.mapToItem(folderMenu.parentItem, eventPoint.position.x,
                                                  eventPoint.position.y)
                        folderMenu.openAt(folderMenu.parentItem, at.x, at.y)
                    }
                }

                delegate: FileColumns {
                    id: row

                    required property int index
                    required property string name
                    required property bool directory
                    required property string sizeText
                    required property var modified
                    required property bool selected

                    objectName: "fileRow"
                    width: ListView.view.width
                    height: Theme.size.fileRow
                    iconName: page.iconOf(row.name, row.directory)
                    iconColor: row.directory ? Theme.colors.warningText : Theme.colors.textSecondary
                    name: row.name
                    size: row.directory || row.sizeText === "" ? "—" : row.sizeText
                    when: page.whenText(row.modified)
                    chosen: row.selected
                    hovered: rowMouse.containsMouse
                    Accessible.role: Accessible.ListItem
                    Accessible.name: row.name
                    Accessible.selected: row.selected

                    MouseArea {
                        id: rowMouse

                        property point origin
                        property bool dragging: false

                        anchors.fill: parent
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        hoverEnabled: true
                        preventStealing: true
                        cursorShape: rowMouse.dragging && rowMouse.pressed ? Qt.DragCopyCursor : Qt.ArrowCursor
                        onPressed: mouse => {
                            rowMouse.origin = Qt.point(mouse.x, mouse.y)
                            rowMouse.dragging = false
                            list.forceActiveFocus()
                        }
                        onPositionChanged: mouse => {
                            if (!(rowMouse.pressedButtons & Qt.LeftButton) || rowMouse.dragging)
                                return
                            if (Math.abs(mouse.x - rowMouse.origin.x) + Math.abs(mouse.y - rowMouse.origin.y)
                                    < Application.styleHints.startDragDistance)
                                return
                            rowMouse.dragging = true
                            page.lastRow = row.index
                            page.dragOut(row.index)
                        }
                        onClicked: mouse => {
                            if (rowMouse.dragging)
                                return
                            page.lastRow = row.index
                            if (mouse.button === Qt.RightButton) {
                                if (!row.selected)
                                    PhoneFiles.select(row.index, Qt.NoModifier)
                                const at = rowMouse.mapToItem(fileMenu.parentItem, mouse.x, mouse.y)
                                fileMenu.openAt(fileMenu.parentItem, at.x, at.y)
                                return
                            }
                            PhoneFiles.select(row.index, mouse.modifiers)
                        }
                        onDoubleClicked: mouse => {
                            if (mouse.button === Qt.LeftButton && row.directory)
                                page.openRow(row.index)
                        }
                    }
                }
            }

            Text {
                anchors.centerIn: list
                width: Math.min(implicitWidth, list.width)
                visible: list.count === 0 && PhoneFiles.problem === ""
                horizontalAlignment: Text.AlignHCenter
                textFormat: Text.PlainText
                text: PhoneFiles.loading ? qsTr("Reading the folder…") : qsTr("This folder is empty.")
                color: Theme.colors.textSecondary
                font: Theme.type.body.font
                wrapMode: Text.Wrap
            }

            DropArea {
                id: fileDrop

                objectName: "filesDropArea"
                anchors.fill: parent
                enabled: PhoneFiles.online && !chipMouse.drag.active
                onEntered: drag => {
                    let local = false
                    for (let i = 0; i < drag.urls.length; ++i) {
                        if (drag.urls[i].toString().startsWith("file:"))
                            local = true
                    }
                    if (local)
                        drag.accept(Qt.CopyAction)
                    else
                        drag.accepted = false
                }
                onDropped: drop => {
                    drop.accept(Qt.CopyAction)
                    if (PhoneFiles.upload(drop.urls) > 0)
                        page.transfersOpen = true
                }

                Rectangle {
                    anchors.fill: parent
                    visible: fileDrop.containsDrag
                    radius: Theme.radius.lg
                    color: Theme.glass.thick
                    border.width: Theme.size.focusRing
                    border.color: Theme.colors.accentLine

                    Column {
                        anchors.centerIn: parent
                        spacing: Theme.space.md

                        Icon {
                            anchors.horizontalCenter: parent.horizontalCenter
                            name: "up"
                            size: Theme.size.iconHero
                            color: Theme.colors.accentText
                        }

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            textFormat: Text.PlainText
                            text: qsTr("Upload to %1").arg(page.folderName)
                            color: Theme.colors.textPrimary
                            font: Theme.type.sub.font
                        }
                    }
                }
            }

            Rectangle {
                id: dragChip

                objectName: "dragChip"
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Theme.space.md
                visible: PhoneFiles.dragPhase !== 0
                width: chipRow.implicitWidth + Theme.space.lg
                height: Theme.size.buttonSmall + Theme.space.sm
                radius: height / 2
                color: Theme.glass.thick
                border.width: Theme.size.stroke
                border.color: PhoneFiles.dragPhase === 2 ? Theme.colors.accentLine : Theme.colors.strokeDefault

                Drag.active: chipMouse.drag.active
                Drag.dragType: Drag.Automatic
                Drag.supportedActions: Qt.CopyAction
                Drag.mimeData: ({ "text/uri-list": PhoneFiles.dragUrls })
                Drag.onDragFinished: dropAction => {
                    if (dropAction !== Qt.IgnoreAction)
                        PhoneFiles.finishDrag()
                }

                MouseArea {
                    id: chipMouse

                    anchors.fill: parent
                    enabled: PhoneFiles.dragPhase === 2
                    drag.target: dragProxy
                    cursorShape: Qt.OpenHandCursor
                }

                Row {
                    id: chipRow

                    x: Theme.space.md
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: Theme.space.sm

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: PhoneFiles.dragPhase === 2 ? "move" : "down"
                        size: Theme.size.iconSmall
                        color: Theme.colors.accentText
                    }

                    Text {
                        objectName: "dragChipText"
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: PhoneFiles.dragPhase === 2
                              ? qsTr("Drag %n file(s) from here to a folder", "", PhoneFiles.dragCount)
                              : qsTr("Getting %n file(s) ready to drag… %1%", "", PhoneFiles.dragCount)
                                .arg(Math.round(100 * PhoneFiles.dragDone / Math.max(1, PhoneFiles.dragTotal)))
                        color: Theme.colors.textPrimary
                        font: Theme.type.label.font
                    }

                    Button {
                        objectName: "dragCancel"
                        anchors.verticalCenter: parent.verticalCenter
                        tiny: true
                        tone: "ghost"
                        iconName: "x"
                        description: qsTr("Cancel")
                        toolTip: qsTr("Cancel")
                        onClicked: PhoneFiles.cancelDrag()
                    }
                }
            }

            Item {
                id: dragProxy
            }
        }

        Card {
            id: transfersPanel

            objectName: "filesTransfers"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            visible: PhoneFiles.transferCount > 0
            height: transfersHeader.height + (page.transfersOpen ? transferList.height + Theme.space.xs : 0)
            clip: true

            Item {
                id: transfersHeader

                width: parent.width
                height: Theme.size.buttonSmall + Theme.space.sm

                Button {
                    objectName: "filesTransfersToggle"
                    x: Theme.space.xs
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    tone: "ghost"
                    iconName: page.transfersOpen ? "cd" : "cr"
                    text: PhoneFiles.activeTransfers > 0 ? qsTr("Transfers · %n running", "", PhoneFiles.activeTransfers)
                                                         : qsTr("Transfers")
                    onClicked: page.transfersOpen = !page.transfersOpen
                }

                Button {
                    objectName: "filesClearTransfers"
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.space.xs
                    anchors.verticalCenter: parent.verticalCenter
                    visible: PhoneFiles.transferCount > PhoneFiles.activeTransfers
                    small: true
                    tone: "ghost"
                    text: qsTr("Clear finished")
                    onClicked: PhoneFiles.clearTransfers()
                }
            }

            ListView {
                id: transferList

                objectName: "transferList"
                anchors.top: transfersHeader.bottom
                width: parent.width
                height: Math.min(count, 4) * page.transferRow
                visible: page.transfersOpen
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: PhoneFiles.transfers

                T.ScrollBar.vertical: ScrollBar {}

                delegate: Item {
                    id: transfer

                    required property real jobId
                    required property string direction
                    required property string name
                    required property real done
                    required property real total
                    required property string status
                    required property string message
                    required property real progress
                    required property bool active

                    objectName: "transferRow"
                    width: ListView.view.width
                    height: page.transferRow
                    Accessible.role: Accessible.ListItem
                    Accessible.name: name

                    Icon {
                        id: transferIcon

                        x: Theme.space.md
                        anchors.verticalCenter: transferName.verticalCenter
                        name: transfer.direction === "push" ? "up" : "down"
                        size: Theme.size.iconSmall
                        color: transfer.status === "failed" ? Theme.colors.dangerText : Theme.colors.textSecondary
                    }

                    Text {
                        id: transferName

                        x: transferIcon.x + transferIcon.width + Theme.space.sm
                        y: Theme.space.sm
                        width: Math.max(0, transferState.x - x - Theme.space.md)
                        textFormat: Text.PlainText
                        text: transfer.name
                        elide: Text.ElideMiddle
                        color: Theme.colors.textPrimary
                        font: Theme.type.label.font
                    }

                    Text {
                        id: transferState

                        x: cancelTransfer.x - width - Theme.space.sm
                        anchors.verticalCenter: transferName.verticalCenter
                        width: Math.min(implicitWidth, transfer.width / 2)
                        textFormat: Text.PlainText
                        text: page.transferText(transfer.status, transfer.done, transfer.total, transfer.message)
                        elide: Text.ElideRight
                        color: transfer.status === "failed" ? Theme.colors.dangerText : Theme.colors.textTertiary
                        font: Theme.type.cap.font
                    }

                    Button {
                        id: cancelTransfer

                        objectName: "cancelTransfer"
                        x: transfer.width - width - Theme.space.xs
                        anchors.verticalCenter: transferName.verticalCenter
                        visible: transfer.active
                        tiny: true
                        tone: "ghost"
                        iconName: "x"
                        description: qsTr("Cancel the transfer")
                        toolTip: qsTr("Cancel")
                        onClicked: PhoneFiles.cancelTransfer(transfer.jobId)
                    }

                    ProgressBar {
                        x: transferName.x
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: Theme.space.sm
                        width: transfer.width - x - Theme.space.md
                        visible: transfer.active
                        value: transfer.progress
                    }
                }
            }
        }
    }

    Menu {
        id: fileMenu

        objectName: "fileMenu"

        MenuItem {
            objectName: "fileMenuOpen"
            visible: page.lastRow >= 0 && PhoneFiles.selectedCount === 1 && PhoneFiles.selectionHasFolders
            iconName: "folder"
            text: qsTr("Open")
            onTriggered: page.openRow(page.lastRow)
        }
        MenuItem {
            objectName: "fileMenuDownload"
            iconName: "down"
            text: qsTr("Download to computer")
            enabled: PhoneFiles.online
            onTriggered: page.chooseDownload()
        }
        MenuItem {
            objectName: "fileMenuRename"
            iconName: "pencil"
            text: qsTr("Rename…")
            shortcut: "F2"
            enabled: page.canChange && PhoneFiles.selectedName !== ""
            onTriggered: page.askRename()
        }
        MenuSeparator {
        }
        MenuItem {
            objectName: "fileMenuDelete"
            iconName: "trash"
            text: qsTr("Delete…")
            shortcut: "Del"
            danger: true
            enabled: page.canChange
            onTriggered: page.askDelete()
        }
    }

    Menu {
        id: folderMenu

        objectName: "folderMenu"

        MenuItem {
            objectName: "folderMenuNew"
            iconName: "plus"
            text: qsTr("New folder…")
            enabled: page.canChange
            onTriggered: page.askFolder()
        }
        MenuItem {
            iconName: "up"
            text: qsTr("Upload files…")
            enabled: PhoneFiles.online
            onTriggered: DialogFolders.open(uploadPicker, "files")
        }
        MenuItem {
            objectName: "uploadFolder"
            iconName: "folder"
            text: qsTr("Upload a folder…")
            enabled: PhoneFiles.online
            onTriggered: DialogFolders.open(uploadFolderPicker, "files")
        }
        MenuSeparator {
        }
        MenuItem {
            objectName: "folderMenuUseForDrops"
            iconName: "down"
            text: qsTr("Use This Folder for Dropped Files")
            enabled: PhoneFiles.online && !page.browsingRoot
            onTriggered: page.useFolderForDrops()
        }
        MenuSeparator {
        }
        MenuItem {
            objectName: "filesRefresh"
            iconName: "refresh"
            text: qsTr("Refresh")
            shortcut: "F5"
            enabled: PhoneFiles.online
            onTriggered: PhoneFiles.refresh()
        }
    }

    component FileColumns: Item {
        id: columnsRow

        property string iconName
        property color iconColor: Theme.colors.textSecondary
        property string name
        property string size
        property string when
        property bool header: false
        property bool chosen: false
        property bool hovered: false
        readonly property real nameX: Theme.space.md + Theme.size.fileIconColumn + Theme.space.md - Theme.space.xxs
        readonly property real timeX: width - Theme.space.md - Theme.size.fileTimeColumn
        readonly property real sizeX: timeX - Theme.space.md + Theme.space.xxs - Theme.size.fileSizeColumn

        Rectangle {
            anchors.fill: parent
            visible: !columnsRow.header
            radius: Theme.radius.md
            color: columnsRow.chosen ? Theme.colors.stateSelected
                                     : columnsRow.hovered ? Theme.colors.stateHover : "transparent"
        }

        Icon {
            x: Theme.space.md
            anchors.verticalCenter: parent.verticalCenter
            visible: columnsRow.iconName !== ""
            name: columnsRow.iconName
            color: columnsRow.iconColor
        }

        Text {
            x: columnsRow.nameX
            width: Math.max(0, columnsRow.sizeX - Theme.space.md + Theme.space.xxs - x)
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: columnsRow.name
            elide: Text.ElideMiddle
            color: columnsRow.header ? Theme.colors.textTertiary : Theme.colors.textPrimary
            font: columnsRow.header ? Theme.type.tiny.font : Theme.type.text13.font
        }

        Text {
            x: columnsRow.sizeX
            width: Theme.size.fileSizeColumn
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: columnsRow.size
            elide: Text.ElideRight
            color: Theme.colors.textTertiary
            font: columnsRow.header ? Theme.type.tiny.font : Theme.type.cap.figures
        }

        Text {
            x: columnsRow.timeX
            width: Theme.size.fileTimeColumn
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: columnsRow.when
            elide: Text.ElideRight
            color: Theme.colors.textTertiary
            font: columnsRow.header ? Theme.type.tiny.font : Theme.type.cap.figures
        }
    }

    component NameDialog: Dialog {
        id: nameDialog

        property string current
        property string acceptLabel
        readonly property string problem: nameField.text.trim() === ""
                                          ? "" : PhoneFiles.nameProblem(nameField.text, nameDialog.current)
        readonly property bool ready: nameField.text.trim() !== "" && problem === "" && PhoneFiles.online

        signal chosen(string name)

        function start(name: string) {
            nameDialog.current = name
            nameField.text = name
            nameDialog.open()
            const dot = name.lastIndexOf(".")
            nameField.select(0, dot > 0 ? dot : name.length)
            nameField.forceActiveFocus()
        }

        acceptText: nameDialog.acceptLabel
        acceptEnabled: nameDialog.ready
        acceptCloses: false
        onAcceptWanted: nameDialog.chosen(nameField.text)

        TextField {
            id: nameField

            objectName: "nameField"
            width: nameDialog.availableWidth
            maximumLength: 255
            selectByMouse: true
            errorText: nameDialog.problem
            Accessible.name: qsTr("Name")
            onAccepted: nameDialog.confirm()
        }
    }

    NameDialog {
        id: folderDialog

        objectName: "newFolderDialog"
        title: qsTr("New folder")
        acceptLabel: qsTr("Create")
        onChosen: name => {
            if (PhoneFiles.makeFolder(name))
                folderDialog.close()
        }
    }

    NameDialog {
        id: renameDialog

        objectName: "renameDialog"
        title: qsTr("Rename")
        acceptLabel: qsTr("Rename")
        onChosen: name => {
            if (PhoneFiles.rename(renameDialog.current, name))
                renameDialog.close()
        }
    }

    Dialog {
        id: deleteDialog

        objectName: "deleteDialog"
        title: qsTr("Delete %n item(s)?", "", PhoneFiles.selectedCount)
        acceptText: qsTr("Delete")
        danger: true

        Text {
            width: deleteDialog.availableWidth
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: PhoneFiles.selectedCount === 1 && PhoneFiles.selectedName !== ""
                  ? qsTr("“%1” will be deleted from the phone. This cannot be undone.").arg(PhoneFiles.selectedName)
                  : qsTr("They will be deleted from the phone, folders with everything in them. This cannot be undone.")
            color: Theme.colors.textSecondary
            font: Theme.type.body.font
        }

        onAccepted: PhoneFiles.removeSelected()
    }

    FileDialog {
        id: uploadPicker

        title: qsTr("Upload files to the phone")
        fileMode: FileDialog.OpenFiles
        onAccepted: {
            DialogFolders.remember(uploadPicker, "files")
            if (PhoneFiles.upload(uploadPicker.selectedFiles) > 0)
                page.transfersOpen = true
        }
    }

    FolderDialog {
        id: uploadFolderPicker

        title: qsTr("Upload a folder to the phone")
        onAccepted: {
            DialogFolders.remember(uploadFolderPicker, "files")
            if (PhoneFiles.upload([uploadFolderPicker.selectedFolder]) > 0)
                page.transfersOpen = true
        }
    }

    FolderDialog {
        id: downloadPicker

        title: qsTr("Download to")
        currentFolder: PhoneFiles.downloadsFolder
        onAccepted: {
            DialogFolders.remember(downloadPicker, "downloads")
            if (PhoneFiles.downloadSelected(downloadPicker.selectedFolder) > 0)
                page.transfersOpen = true
        }
    }

    Toast {
        id: notice
    }

    Toast {
        id: dragNotice

        objectName: "dragNotice"
        onActionTriggered: page.chooseDownload()
    }
}
