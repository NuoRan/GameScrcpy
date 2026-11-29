pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Item {
    id: tree

    required property ScriptWorkbench bench
    property bool adding: false
    property string addingKind: "code"
    property var entries: []
    property string renaming: ""
    property string renameProblem: ""
    property bool committingRename: false
    property bool scrolls: true
    readonly property real wantedHeight: heading.height + (tree.adding ? nameField.height + Theme.space.xs : 0)
                                         + files.contentHeight + (cutOffRow.visible ? cutOffRow.height : 0)
                                         + Theme.space.xs

    signal opened(string path)
    signal renameFocusWanted()

    function iconOf(entry: var): string {
        if (entry.unreadable === true)
            return "triangle-alert"
        if (entry.folder)
            return entry.open ? "cd" : "cr"
        switch (entry.kind) {
        case "code":
            return "code"
        case "blueprint":
            return "workflow"
        case "image":
            return "image"
        case "profile":
            return "keyboard"
        default:
            return "doc"
        }
    }

    function inkOf(entry: var): color {
        if (entry.unreadable === true)
            return Theme.colors.warningText
        if (entry.folder || entry.onDisk === false)
            return Theme.colors.textTertiary
        return entry.kind === "code" ? Theme.colors.bpText : Theme.colors.textSecondary
    }

    function refreshNewMenu() {
        tree.entries = tree.bench.newFileMenu()
    }

    function openNewMenu() {
        tree.refreshNewMenu()
        const at = addButton.mapToItem(tree, 0, 0)
        newMenu.openAt(newMenu.parentItem,
                       Math.max(Theme.space.xs, at.x + addButton.width - newMenu.implicitWidth),
                       at.y + addButton.height + Theme.space.xs)
    }

    function openNewMenuAt(x: real, y: real) {
        tree.refreshNewMenu()
        newMenu.openAt(newMenu.parentItem, x, y)
    }

    function startNew(kind: string, path: string) {
        if (kind === "blueprint") {
            tree.bench.newBlueprintFile(path)
            return
        }
        Qt.callLater(tree.startAdding, kind)
    }

    function startAdding(kind: string) {
        nameField.text = ""
        nameField.errorText = ""
        tree.addingKind = kind
        tree.adding = true
        nameField.forceActiveFocus()
    }

    function openFileMenu(entry: var, x: real, y: real) {
        fileMenu.path = entry.path
        fileMenu.label = entry.name
        fileMenu.kindIcon = tree.iconOf(entry)
        fileMenu.onDisk = entry.onDisk !== false
        fileMenu.openAt(fileMenu.parentItem, x, y)
    }

    function startRename(path: string, label: string) {
        tree.renameProblem = ""
        tree.renaming = path
    }

    function finishRename(path: string, current: string, typed: string) {
        if (tree.renaming !== path || tree.committingRename)
            return
        const name = typed.trim()
        if (name === "" || name === current) {
            tree.renaming = ""
            return
        }
        tree.committingRename = true
        const problem = tree.bench.renameFile(path, name)
        tree.committingRename = false
        if (problem !== "") {
            tree.renameProblem = problem
            return
        }
        tree.renaming = ""
    }

    function startDeleting(path: string, label: string) {
        deleteFileDialog.path = path
        deleteFileDialog.label = label
        deleteFileDialog.open()
    }

    function finishAdding() {
        const problem = tree.bench.newFile(nameField.text, tree.addingKind)
        if (problem !== "") {
            nameField.errorText = problem
            return
        }
        tree.adding = false
    }

    function rowAt(x: real, y: real): int {
        const at = tree.mapToItem(files, x, y)
        if (at.x < 0 || at.y < 0 || at.x >= files.width || at.y >= files.height)
            return -1
        const index = files.indexAt(at.x, files.contentY + at.y)
        if (index < 0)
            return -1
        const row = files.itemAtIndex(index)
        if (row === null)
            return -1
        const corner = row.mapToItem(files, 0, 0)
        return at.x >= corner.x && at.x < corner.x + row.width
               && at.y >= corner.y && at.y < corner.y + row.height ? index : -1
    }

    TapHandler {
        objectName: "treeBlankMenu"
        acceptedButtons: Qt.RightButton
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: eventPoint => {
            if (tree.rowAt(eventPoint.position.x, eventPoint.position.y) >= 0)
                return
            tree.openNewMenuAt(eventPoint.position.x, eventPoint.position.y)
        }
    }

    Item {
        id: heading

        width: parent.width
        height: Theme.space.md + Theme.size.buttonTiny + Theme.space.sm - Theme.space.xxs

        Text {
            anchors.left: parent.left
            anchors.leftMargin: Theme.space.md + Theme.space.xxs
            anchors.right: addButton.left
            anchors.verticalCenter: addButton.verticalCenter
            textFormat: Text.PlainText
            text: qsTr("Files")
            elide: Text.ElideRight
            color: Theme.colors.textTertiary
            font: Theme.type.micro.font
        }

        Button {
            id: addButton

            objectName: "newFile"
            anchors.right: parent.right
            anchors.rightMargin: Theme.space.md + Theme.space.xxs
            y: Theme.space.md
            tiny: true
            tone: "ghost"
            iconName: "plus"
            description: qsTr("New file")
            toolTip: description
            onClicked: tree.openNewMenu()
        }
    }

    TextField {
        id: nameField

        objectName: "newFileName"
        visible: tree.adding
        x: Theme.space.sm
        y: heading.height
        width: parent.width - 2 * Theme.space.sm
        dense: true
        mono: true
        placeholderText: tree.addingKind === "file" ? qsTr("File name, such as notes.json")
                                                    : qsTr("File name, such as helper.ts")
        Keys.onReturnPressed: tree.finishAdding()
        Keys.onEnterPressed: tree.finishAdding()
        Keys.onEscapePressed: tree.adding = false
        onActiveFocusChanged: {
            if (!nameField.activeFocus && nameField.text.trim() === "")
                tree.adding = false
        }
        onTextEdited: nameField.errorText = ""
    }

    ListView {
        id: files

        objectName: "fileTree"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: tree.adding ? nameField.bottom : heading.bottom
        anchors.topMargin: tree.adding ? Theme.space.xs : 0
        anchors.bottom: cutOffRow.visible ? cutOffRow.top : parent.bottom
        anchors.leftMargin: Theme.space.sm
        anchors.rightMargin: Theme.space.sm
        clip: true
        interactive: tree.scrolls
        boundsBehavior: Flickable.StopAtBounds
        model: tree.bench.files
        focus: true

        T.ScrollBar.vertical: ScrollBar {}

        Keys.onPressed: event => {
            if (event.key === Qt.Key_F2 && tree.renaming === "" && tree.bench.currentPath !== "") {
                const path = tree.bench.currentPath
                tree.startRename(path, path.substring(path.lastIndexOf("/") + 1))
                event.accepted = true
            }
        }

        delegate: ListRow {
            id: row

            required property var modelData
            readonly property bool renamingHere: tree.renaming !== "" && tree.renaming === modelData.path

            objectName: "fileRow"
            width: ListView.view.width
            height: renamingHere ? Math.max(Theme.size.treeRow, renameField.height + Theme.space.xs) : Theme.size.treeRow
            treeStyle: true
            depth: row.modelData.depth
            current: !row.modelData.folder && row.modelData.path === tree.bench.currentPath
            iconName: tree.iconOf(row.modelData)
            iconColor: tree.inkOf(row.modelData)
            text: row.renamingHere ? "" : row.modelData.name
            note: row.modelData.unreadable === true ? qsTr("Can't be read")
                  : row.modelData.default === true ? qsTr("Default") : ""
            markerSlot: row.modelData.keyFile === true
            marker: row.modelData.modified === true ? Theme.colors.accentText : "transparent"
            focusPolicy: Qt.NoFocus
            Accessible.role: row.modelData.folder ? Accessible.TreeItem : Accessible.ListItem
            Accessible.name: row.modelData.name
            Accessible.description: row.modelData.modified === true ? qsTr("Changed") : row.note
            onClicked: {
                tree.renaming = ""
                files.forceActiveFocus()
                if (row.modelData.folder)
                    tree.bench.toggleFolder(row.modelData.path)
                else
                    tree.opened(row.modelData.path)
            }

            overlay: [
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: eventPoint => {
                        const at = row.mapToItem(tree, eventPoint.position.x, eventPoint.position.y)
                        if (row.modelData.folder)
                            tree.openNewMenuAt(at.x, at.y)
                        else
                            tree.openFileMenu(row.modelData, at.x, at.y)
                    }
                },
                TextField {
                    id: renameField

                    objectName: "renameFileName"
                    x: row.leftPadding + Theme.size.icon + row.spacing
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(0, row.width - x - row.rightPadding)
                    visible: row.renamingHere
                    dense: true
                    mono: true
                    errorText: row.renamingHere ? tree.renameProblem : ""
                    Accessible.name: qsTr("New name")

                    function takeFocus() {
                        forceActiveFocus()
                        const dot = text.lastIndexOf(".")
                        select(0, dot > 0 ? dot : text.length)
                    }

                    onVisibleChanged: {
                        if (!visible)
                            return
                        text = row.modelData.name
                        renameField.takeFocus()
                    }
                    onTextEdited: tree.renameProblem = ""
                    onAccepted: tree.finishRename(row.modelData.path, row.modelData.name, text)
                    onActiveFocusChanged: {
                        if (!activeFocus && row.renamingHere && !fileMenu.visible && tree.renameProblem === "")
                            tree.finishRename(row.modelData.path, row.modelData.name, text)
                    }
                    Keys.onEscapePressed: {
                        tree.renameProblem = ""
                        tree.renaming = ""
                    }
                }
            ]

            Connections {
                target: tree

                function onRenameFocusWanted() {
                    if (row.renamingHere)
                        renameField.takeFocus()
                }
            }
        }
    }

    Item {
        id: cutOffRow

        objectName: "filesCutOff"

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: cutOffText.height + 2 * Theme.space.xs
        visible: tree.bench.filesCutOff

        Text {
            id: cutOffText

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: Theme.space.lg
            anchors.rightMargin: Theme.space.lg
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: qsTr("Not every file is listed here; open the folder in an external editor to see the rest")
            wrapMode: Text.Wrap
            color: Theme.colors.textTertiary
            font: Theme.type.cap.font
        }
    }

    Menu {
        id: newMenu

        objectName: "newFileMenu"

        Instantiator {
            model: tree.entries

            delegate: MenuItem {
                id: newEntry

                required property var modelData

                objectName: "newFileMenu_" + newEntry.modelData.id
                iconName: newEntry.modelData.icon
                text: newEntry.modelData.title
                description: newEntry.modelData.detail
                onTriggered: tree.startNew(String(newEntry.modelData.kind), String(newEntry.modelData.path))
            }

            onObjectAdded: (index, object) => newMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => newMenu.removeItem(object)
        }

        MenuSeparator {}

        MenuItem {
            objectName: "openExternalFooter"
            iconName: "external-link"
            text: qsTr("Open in external editor")
            onTriggered: {
                const problem = tree.bench.openExternal()
                if (problem !== "")
                    tree.bench.notify(problem, "bad")
            }
        }
    }

    Menu {
        id: fileMenu

        objectName: "fileMenu"

        property string path: ""
        property string label: ""
        property string kindIcon: "doc"
        property bool onDisk: true

        onClosed: {
            if (tree.renaming !== "")
                tree.renameFocusWanted()
        }

        MenuItem {
            objectName: "fileMenuOpen"
            iconName: fileMenu.kindIcon
            text: qsTr("Open")
            onTriggered: tree.opened(fileMenu.path)
        }

        MenuItem {
            objectName: "fileMenuRename"
            iconName: "pencil"
            text: qsTr("Rename")
            enabled: fileMenu.onDisk
            onTriggered: tree.startRename(fileMenu.path, fileMenu.label)
        }

        MenuItem {
            objectName: "fileMenuDelete"
            iconName: "trash"
            text: qsTr("Delete…")
            enabled: fileMenu.onDisk
            onTriggered: tree.startDeleting(fileMenu.path, fileMenu.label)
        }

        MenuSeparator {
        }

        MenuItem {
            objectName: "fileMenuReveal"
            iconName: "folder"
            text: qsTr("Show in folder")
            enabled: fileMenu.onDisk
            onTriggered: {
                const problem = tree.bench.revealFile(fileMenu.path)
                if (problem !== "")
                    tree.bench.notify(problem, "bad")
            }
        }

        MenuItem {
            objectName: "fileMenuExternal"
            iconName: "external-link"
            text: qsTr("Open in external editor")
            onTriggered: {
                const problem = tree.bench.openExternal()
                if (problem !== "")
                    tree.bench.notify(problem, "bad")
            }
        }
    }

    Dialog {
        id: deleteFileDialog

        property string path: ""
        property string label: ""

        objectName: "deleteFileDialog"
        title: qsTr("Delete %1?").arg(deleteFileDialog.label)
        acceptText: qsTr("Delete")
        rejectText: qsTr("Cancel")
        danger: true
        onAccepted: {
            const problem = tree.bench.deleteFile(deleteFileDialog.path)
            if (problem !== "")
                tree.bench.notify(problem, "bad")
        }

        Text {
            width: parent.width
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: qsTr("It goes to the recycle bin.")
            color: Theme.colors.textSecondary
            font: Theme.type.body.font
        }
    }
}
