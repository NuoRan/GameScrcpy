pragma ComponentBehavior: Bound

import QtQuick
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

    signal opened(string path)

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
        renameFileDialog.start(path, label)
    }

    function startDeleting(path: string, label: string) {
        deleteFileDialog.start(path, label)
    }

    function finishAdding() {
        const problem = tree.bench.newFile(nameField.text, tree.addingKind)
        if (problem !== "") {
            nameField.errorText = problem
            return
        }
        tree.adding = false
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.RightButton
        onClicked: mouse => tree.openNewMenuAt(mouse.x, mouse.y)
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
        anchors.bottom: footer.top
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: tree.bench.files

        TapHandler {
            acceptedButtons: Qt.RightButton
            gesturePolicy: TapHandler.ReleaseWithinBounds
            onTapped: eventPoint => {
                const at = files.mapToItem(tree, eventPoint.position.x, eventPoint.position.y)
                tree.openNewMenuAt(at.x, at.y)
            }
        }

        delegate: Rectangle {
            id: row

            required property var modelData
            readonly property bool current: !modelData.folder && modelData.path === tree.bench.currentPath

            objectName: "fileRow"
            width: ListView.view.width
            height: Theme.size.listItem
            color: row.current ? Theme.colors.stateSelected : rowHover.hovered ? Theme.colors.stateHover : "transparent"

            Accessible.role: row.modelData.folder ? Accessible.TreeItem : Accessible.ListItem
            Accessible.name: row.modelData.name

            HoverHandler {
                id: rowHover
            }

            TapHandler {
                onTapped: {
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
                    textFormat: Text.PlainText
                    text: row.modelData.name
                    elide: Text.ElideRight
                    color: row.current ? Theme.colors.textPrimary : Theme.colors.textSecondary
                    font.pixelSize: Theme.type.label.size
                }
            }
        }
    }

    Item {
        id: footer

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
    }

    Menu {
        id: fileMenu

        objectName: "fileMenu"

        property string path: ""
        property string label: ""
        property string kindIcon: "type"

        MenuItem {
            objectName: "fileMenuOpen"
            iconName: fileMenu.kindIcon
            text: qsTr("Open")
            onTriggered: tree.opened(fileMenu.path)
        }

        MenuItem {
            objectName: "fileMenuRename"
            iconName: "pencil"
            text: qsTr("Rename…")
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
        id: renameFileDialog

        objectName: "renameFileDialog"

        property string path: ""
        property string current: ""
        property string problem: ""
        readonly property bool ready: renameFileField.text.trim() !== ""
                                               && renameFileField.text.trim() !== renameFileDialog.current

        function start(filePath: string, label: string) {
            renameFileDialog.path = filePath
            renameFileDialog.current = label
            renameFileDialog.problem = ""
            renameFileField.text = label
            renameFileDialog.open()
            renameFileField.selectAll()
            renameFileField.forceActiveFocus()
        }

        function submit() {
            if (!renameFileDialog.ready)
                return
            const problem = tree.bench.renameFile(renameFileDialog.path, renameFileField.text)
            if (problem !== "") {
                renameFileDialog.problem = problem
                return
            }
            renameFileDialog.close()
        }

        title: qsTr("Rename file")

        footer: Item {
            implicitHeight: renameButtons.implicitHeight + 2 * Theme.space.xl

            Row {
                id: renameButtons

                anchors.right: parent.right
                anchors.rightMargin: Theme.space.xxl
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Button {
                    objectName: "renameFileCancel"
                    text: qsTr("Cancel")
                    onClicked: renameFileDialog.reject()
                }

                Button {
                    objectName: "renameFileAccept"
                    tone: "primary"
                    text: qsTr("Rename")
                    enabled: renameFileDialog.ready
                    onClicked: renameFileDialog.submit()
                }
            }
        }

        Column {
            width: renameFileDialog.availableWidth
            spacing: Theme.space.md

            Text {
                width: parent.width
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: qsTr("The extension stays when the new name has none.")
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.caption.size
            }

            TextField {
                id: renameFileField

                objectName: "renameFileName"
                width: parent.width
                selectByMouse: true
                errorText: renameFileDialog.problem
                Accessible.name: qsTr("New name")
                onTextEdited: renameFileDialog.problem = ""
                onAccepted: renameFileDialog.submit()
            }
        }
    }

    Dialog {
        id: deleteFileDialog

        objectName: "deleteFileDialog"

        property string path: ""
        property string label: ""
        property string problem: ""

        function start(filePath: string, shown: string) {
            deleteFileDialog.path = filePath
            deleteFileDialog.label = shown
            deleteFileDialog.problem = ""
            deleteFileDialog.open()
        }

        function submit() {
            const problem = tree.bench.deleteFile(deleteFileDialog.path)
            if (problem !== "") {
                deleteFileDialog.problem = problem
                return
            }
            deleteFileDialog.close()
        }

        title: qsTr("Delete %1?").arg(deleteFileDialog.label)

        footer: Item {
            implicitHeight: deleteButtons.implicitHeight + 2 * Theme.space.xl

            Row {
                id: deleteButtons

                anchors.right: parent.right
                anchors.rightMargin: Theme.space.xxl
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.sm

                Button {
                    objectName: "deleteFileCancel"
                    text: qsTr("Cancel")
                    onClicked: deleteFileDialog.reject()
                }

                Button {
                    objectName: "deleteFileAccept"
                    tone: "danger"
                    text: qsTr("Delete")
                    onClicked: deleteFileDialog.submit()
                }
            }
        }

        Column {
            width: deleteFileDialog.availableWidth
            spacing: Theme.space.md

            Text {
                width: parent.width
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: qsTr("The file goes to the recycle bin. A file with changes that are not saved is kept.")
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.body.size
            }

            Text {
                width: parent.width
                visible: deleteFileDialog.problem !== ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: deleteFileDialog.problem
                color: Theme.colors.dangerText
                font.pixelSize: Theme.type.caption.size
            }
        }
    }
}
