pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons
import GameScrcpy.Controls
import GameScrcpy.App

Flickable {
    id: settings

    required property string ref
    required property bool locked
    readonly property var info: ComponentLibrary.details[settings.ref] ?? ({})
    readonly property var users: ProfileLibrary.usage[settings.ref] ?? []

    function store(key: string, field: TextField, text: string) {
        if (!ComponentLibrary.setInfo(settings.ref, key, text))
            field.revert()
    }

    function copyMine(ref: string) {
        const made = ComponentLibrary.copyToMine(ref)
        if (made !== "")
            DeviceManager.openComponent(made)
    }

    objectName: "componentSettings"
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    contentHeight: column.implicitHeight + 2 * (Theme.space.md + Theme.space.xxs)

    T.ScrollBar.vertical: ScrollBar {}

    component FieldLabel: Text {
        width: parent ? parent.width : 0
        topPadding: Theme.space.md
        bottomPadding: Theme.space.sm - Theme.space.xxs
        elide: Text.ElideRight
        textFormat: Text.PlainText
        color: Theme.colors.textSecondary
        font: Theme.type.capMedium.font
    }

    Column {
        id: column

        x: Theme.space.lg
        y: Theme.space.md + Theme.space.xxs
        width: settings.width - 2 * Theme.space.lg

        Row {
            width: parent.width
            spacing: Theme.space.md

            Tile {
                anchors.verticalCenter: parent.verticalCenter
                large: true
                iconName: settings.info.icon ?? "workflow"
                tone: "teal"
            }

            Column {
                width: parent.width - Theme.size.tileLarge - parent.spacing
                anchors.verticalCenter: parent.verticalCenter
                spacing: Theme.space.xxs

                Text {
                    objectName: "componentTitle"
                    width: parent.width
                    textFormat: Text.PlainText
                    text: settings.info.name ?? ""
                    elide: Text.ElideRight
                    color: Theme.colors.textPrimary
                    font: Theme.type.label.font
                }

                Text {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: settings.locked ? qsTr("Example component · read only") : qsTr("My component · blueprint")
                    elide: Text.ElideRight
                    color: Theme.colors.textTertiary
                    font: Theme.type.cap.font
                }
            }
        }

        Column {
            width: parent.width
            visible: settings.locked
            topPadding: Theme.space.md + Theme.space.xxs
            spacing: Theme.space.md

            Text {
                width: parent.width
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: qsTr("Copy it to your components to change your own copy.")
                color: Theme.colors.textSecondary
                font: Theme.type.small.font
            }

            Button {
                objectName: "copyToMine"
                small: true
                iconName: "copy"
                text: qsTr("Copy to my components")
                onClicked: {
                    if ((settings.info.extensionId ?? "") !== "")
                        copyToMineDialog.ask("component", settings.ref, settings.info.name ?? "")
                    else
                        settings.copyMine(settings.ref)
                }
            }
        }

        Column {
            width: parent.width
            visible: !settings.locked

            FieldLabel {
                topPadding: Theme.space.md + Theme.space.xxs
                text: qsTr("Name")
            }

            TextField {
                id: nameField

                objectName: "componentName"
                width: parent.width
                value: settings.info.name ?? ""
                maximumLength: 64
                onEdited: entered => settings.store("name", nameField, entered)
            }

            FieldLabel {
                text: qsTr("Description")
            }

            TextField {
                id: descriptionField

                objectName: "componentDescription"
                width: parent.width
                value: settings.info.description ?? ""
                maximumLength: 128
                onEdited: entered => settings.store("description", descriptionField, entered)
            }

            FieldLabel {
                text: qsTr("Icon")
            }

            Flow {
                objectName: "componentIcons"
                width: parent.width
                spacing: Theme.space.xs

                Repeater {
                    model: ComponentLibrary.icons

                    delegate: ToolbarButton {
                        id: iconChoice

                        required property string modelData

                        iconName: iconChoice.modelData
                        text: iconChoice.modelData
                        selected: iconChoice.modelData === (settings.info.icon ?? "")
                        onClicked: ComponentLibrary.setInfo(settings.ref, "icon", iconChoice.modelData)
                    }
                }
            }

            FieldLabel {
                text: qsTr("Category")
            }

            TextField {
                id: categoryField

                objectName: "componentCategory"
                width: parent.width
                value: settings.info.category ?? ""
                maximumLength: 64
                onEdited: entered => settings.store("category", categoryField, entered)
            }
        }

        FieldLabel {
            text: qsTr("Profiles that use it")
        }

        Text {
            width: parent.width
            visible: settings.users.length === 0
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: qsTr("No profile uses it yet")
            color: Theme.colors.textTertiary
            font: Theme.type.small.font
        }

        Repeater {
            model: settings.users

            delegate: ListRow {
                id: user

                required property var modelData

                objectName: "componentUser"
                width: column.width
                iconName: "layers"
                text: user.modelData.name
                detail: qsTr("%n place(s)", "", user.modelData.count)
            }
        }

        Item {
            width: parent.width
            height: shareButton.height + Theme.space.md - Theme.space.xxs
            visible: !settings.locked

            Button {
                id: shareButton

                objectName: "shareComponent"
                y: Theme.space.md - Theme.space.xxs
                small: true
                iconName: "share"
                text: qsTr("Share…")
                onClicked: exportPackageDialog.start("component", settings.ref, settings.info.name ?? "")
            }
        }
    }

    CopyToMineDialog {
        id: copyToMineDialog

        onConfirmed: (kind, source, sourceName) => settings.copyMine(source)
    }

    ExportPackageDialog {
        id: exportPackageDialog
    }
}
