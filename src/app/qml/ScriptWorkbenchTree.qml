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

    signal opened(string path)
    signal renameFocusWanted()

    function iconOf(entry: var): string {
        switch (entry.kind) {
        case "folder":
            return "folder-open"
        case "code":
            return "code-xml"
        case "blueprint":
            return "workflow"
        case "image":
            return "camera"
        case "profile":
            return "keyboard"
        default:
            return "type"
        }
    }

    function refreshNewMenu() {
        tree.entries = tree.bench.newFileMenu()
    }

    function openNewMenu() {
        tree.refreshNewMenu()
        const at = addButton.mapToItem(tree, 0, 0)
        newMenu.popup(Math.max(Theme.space.xs, at.x + addButton.width - newMenu.implicitWidth),
                      at.y + addButton.height + Theme.space.xs)
    }

    function openNewMenuAt(x: real, y: real) {
        tree.refreshNewMenu()
        newMenu.popup(x, y)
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
        fileMenu.popup(x, y)
    }

    function startRename(path: string, label: string) {
        tree.renameProblem = ""
        tree.renaming = path
    }

    function finishRename(path: string, current: string, typed: string) {
        if (tree.renaming !== path)
            return
        const name = typed.trim()
        if (name === "" || name === current) {
            tree.renaming = ""
            return
        }
        const problem = tree.bench.renameFile(path, name)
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
        return files.indexAt(at.x, files.contentY + at.y)
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.RightButton
        onClicked: mouse => {
            if (tree.rowAt(mouse.x, mouse.y) >= 0)
                return
            tree.openNewMenuAt(mouse.x, mouse.y)
        }
    }

    Item {
        id: heading

        width: parent.width
        height: Theme.size.tab + Theme.space.xs

        Text {
            anchors.left: parent.left
            anchors.leftMargin: Theme.space.lg
            anchors.right: addButton.left
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: qsTr("Files")
            elide: Text.ElideRight
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.micro.size
            font.weight: Theme.type.micro.weight
        }

        ToolbarButton {
            id: addButton

            objectName: "newFile"
            anchors.right: parent.right
            anchors.rightMargin: Theme.space.xs
            anchors.verticalCenter: parent.verticalCenter
            iconName: "plus"
            text: qsTr("New file")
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
        anchors.bottom: cutOffRow.visible ? cutOffRow.top : treeFooter.top
        clip: true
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

        TapHandler {
            acceptedButtons: Qt.RightButton
            gesturePolicy: TapHandler.ReleaseWithinBounds
            onTapped: eventPoint => {
                if (files.indexAt(eventPoint.position.x, files.contentY + eventPoint.position.y) >= 0)
                    return
                const at = files.mapToItem(tree, eventPoint.position.x, eventPoint.position.y)
                tree.openNewMenuAt(at.x, at.y)
            }
        }

        delegate: Rectangle {
            id: row

            required property var modelData
            readonly property bool current: !modelData.folder && modelData.path === tree.bench.currentPath
            readonly property bool renamingHere: tree.renaming !== "" && tree.renaming === modelData.path

            objectName: "fileRow"
            width: ListView.view.width
            height: renamingHere ? Math.max(Theme.size.listItem, renameField.height + Theme.space.sm)
                                 : Theme.size.listItem
            color: row.current ? Theme.colors.stateSelected : rowHover.hovered ? Theme.colors.stateHover : "transparent"

            Accessible.role: row.modelData.folder ? Accessible.TreeItem : Accessible.ListItem
            Accessible.name: row.modelData.name

            HoverHandler {
                id: rowHover
            }

            TapHandler {
                onTapped: {
                    tree.renaming = ""
                    files.forceActiveFocus()
                    if (row.modelData.folder)
                        tree.bench.toggleFolder(row.modelData.path)
                    else
                        tree.opened(row.modelData.path)
                }
            }

            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: eventPoint => {
                    const at = row.mapToItem(tree, eventPoint.position.x, eventPoint.position.y)
                    if (row.modelData.folder)
                        tree.openNewMenuAt(at.x, at.y)
                    else
                        tree.openFileMenu(row.modelData, at.x, at.y)
                }
            }

            Row {
                anchors.verticalCenter: parent.verticalCenter
                x: Theme.space.sm + row.modelData.depth * Theme.space.lg
                width: Math.max(0, parent.width - x - Theme.space.sm)
                spacing: Theme.space.xs

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: row.modelData.folder ? (row.modelData.open ? "chevron-down" : "chevron-right") : ""
                    size: Theme.size.iconSmall
                    color: Theme.colors.textTertiary
                }

                Icon {
                    anchors.verticalCenter: parent.verticalCenter
                    name: tree.iconOf(row.modelData)
                    size: Theme.size.iconSmall
                    color: row.modelData.folder ? Theme.colors.accentText : Theme.colors.textSecondary
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(0, parent.width - 2 * (Theme.size.iconSmall + parent.spacing))
                    visible: !row.renamingHere
                    textFormat: Text.PlainText
                    text: row.modelData.name
                    elide: Text.ElideRight
                    color: row.current ? Theme.colors.textPrimary : Theme.colors.textSecondary
                    font.pixelSize: Theme.type.label.size
                }

                TextField {
                    id: renameField

                    objectName: "renameFileName"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(0, parent.width - 2 * (Theme.size.iconSmall + parent.spacing))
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
            }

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
        anchors.bottom: treeFooter.top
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
            elide: Text.ElideRight
            color: Theme.colors.textTertiary
            font.pixelSize: Theme.type.micro.size
            font.weight: Theme.type.micro.weight
        }
    }

    Item {
        id: treeFooter

        anchors.bottom: parent.bottom
        width: parent.width
        height: externalButton.height + 2 * Theme.space.sm

        Rectangle {
            width: parent.width
            height: Theme.size.stroke
            color: Theme.colors.strokeSubtle
        }

        Button {
            id: externalButton

            objectName: "openExternalFooter"
            x: Theme.space.sm
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - 2 * Theme.space.sm
            small: true
            tone: "ghost"
            iconName: "share"
            text: qsTr("Open in external editor")
            onClicked: tree.bench.openExternal()
        }
    }

    Menu {
        id: newMenu

        objectName: "newFileMenu"

        Instantiator {
            model: tree.entries

            delegate: MenuItem {
                required property var modelData

                objectName: "newFileMenu_" + modelData.id
                iconName: modelData.icon
                text: modelData.title
                description: modelData.detail
                onTriggered: tree.startNew(String(modelData.kind), String(modelData.path))
            }

            onObjectAdded: (index, object) => newMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => newMenu.removeItem(object)
        }

        MenuItem {
            objectName: "newFileMenu_libraryFile"
            iconName: "layers"
            text: qsTr("Blueprint function file…")
            description: qsTr("One function, in the function library folder")
            onTriggered: tree.bench.newLibraryFile()
        }
    }

    Menu {
        id: fileMenu

        objectName: "fileMenu"

        property string path: ""
        property string label: ""
        property string kindIcon: "type"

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
            onTriggered: tree.startRename(fileMenu.path, fileMenu.label)
        }

        MenuItem {
            objectName: "fileMenuDelete"
            iconName: "trash-2"
            text: qsTr("Delete…")
            onTriggered: tree.startDeleting(fileMenu.path, fileMenu.label)
        }

        MenuSeparator {
        }

        MenuItem {
            objectName: "fileMenuReveal"
            iconName: "folder-open"
            text: qsTr("Show in folder")
            onTriggered: tree.bench.revealFile(fileMenu.path)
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
            font.pixelSize: Theme.type.body.size
        }
    }
}
