pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Dialog {
    id: dialog

    property var info: ({})
    property string packageUrl
    property string source
    property string origin

    readonly property string version: info.version ?? ""
    readonly property var changes: info.changes ?? null
    readonly property var addedPermissions: dialog.changes ? dialog.changes.addedPermissions : []
    readonly property var removedPermissions: dialog.changes ? dialog.changes.removedPermissions : []
    readonly property var addedDependencies: dialog.changes ? dialog.changes.addedDependencies : []
    readonly property var removedDependencies: dialog.changes ? dialog.changes.removedDependencies : []
    readonly property var interfaces: dialog.changes ? dialog.changes.interfaces : []
    readonly property var authors: info.authors ?? []
    readonly property string description: info.description ?? ""
    readonly property string installedVersion: info.installedVersion ?? ""
    readonly property var permissions: info.permissions ?? []
    readonly property var dependencies: info.dependencies ?? []
    readonly property var problems: info.problems ?? []
    readonly property string writtenFor: info.writtenFor ?? ""
    readonly property bool needsNewer: dialog.problems.some(problem => problem.code === "host-api-missing"
                                                                       || problem.code === "host-api-version")
    readonly property bool madeForOlder: dialog.problems.some(problem => problem.code === "host-api-outdated")
    readonly property string compatibilityText: [
        dialog.needsNewer ? (dialog.writtenFor !== ""
                             ? qsTr("Made for GameScrcpy %1; needs a newer GameScrcpy").arg(dialog.writtenFor)
                             : qsTr("Needs a newer GameScrcpy")) : "",
        dialog.madeForOlder ? (dialog.writtenFor !== ""
                               ? qsTr("Made for GameScrcpy %1; does not work with %2").arg(dialog.writtenFor)
                                     .arg(ExtensionHost.hostVersion)
                               : qsTr("Made for an older GameScrcpy")) : ""
    ].filter(part => part !== "").join(" · ")
    readonly property var security: info.security ?? ({})
    readonly property bool nativeCode: dialog.security.native === true
    readonly property bool refused: dialog.nativeCode && dialog.security.refused === true
    readonly property bool signedByAuthor: dialog.nativeCode && dialog.security.author === "valid"
    readonly property bool unsignedNative: dialog.nativeCode && dialog.security.author === "unsigned"
    readonly property var publisher: info.publisher ?? ({})
    readonly property bool restricted: dialog.nativeCode && dialog.security.restricted === true
    readonly property var capabilities: dialog.nativeCode ? (dialog.security.capabilities ?? []) : []
    readonly property var warnings: dialog.nativeCode ? (dialog.security.warnings ?? []) : []
    readonly property bool readable: (info.id ?? "") !== ""
    readonly property bool installable: info.ok === true && !ExtensionHost.installing
    readonly property real bodyLimit: (dialog.parent ? dialog.parent.height : 0) - 2 * Theme.space.x6l
                                      - dialog.implicitHeaderHeight - dialog.implicitFooterHeight
                                      - dialog.topPadding - dialog.bottomPadding

    title: info.name || info.id || decodeURIComponent(packageUrl.substring(packageUrl.lastIndexOf("/") + 1))
    onClosed: {
        dialog.source = ""
        dialog.origin = ""
        ExtensionLinks.release()
        ExtensionUpdates.release()
    }

    footer: Item {
        implicitHeight: buttons.implicitHeight + 2 * Theme.space.xl

        Row {
            id: buttons

            anchors.right: parent.right
            anchors.rightMargin: Theme.space.xxl
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm

            Button {
                objectName: "reject"
                text: qsTr("Cancel")
                onClicked: dialog.reject()
            }

            Button {
                objectName: "accept"
                tone: "primary"
                text: dialog.nativeCode ? qsTr("Trust and install")
                                        : dialog.origin === "update" ? qsTr("Update") : qsTr("Install")
                enabled: dialog.installable
                onClicked: {
                    ExtensionHost.installPackage(dialog.packageUrl)
                    dialog.accept()
                }
            }
        }
    }

    Flickable {
        id: scroller

        width: dialog.availableWidth
        height: implicitHeight
        implicitHeight: Math.max(0, Math.min(body.implicitHeight, dialog.bodyLimit))
        contentWidth: width
        contentHeight: body.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        T.ScrollBar.vertical: ScrollBar {}

        Column {
            id: body

            width: scroller.width
            spacing: Theme.space.lg

            Column {
                width: parent.width
                spacing: Theme.space.xxs

                Text {
                    objectName: "installMadeFor"
                    width: parent.width
                    visible: text !== ""
                    textFormat: Text.PlainText
                    text: [dialog.version !== "" ? qsTr("Version %1").arg(dialog.version) : "",
                           dialog.authors.length > 0 ? qsTr("By %1").arg(dialog.authors.join(qsTr(", ", "list separator"))) : "",
                           dialog.writtenFor !== "" ? qsTr("Made for GameScrcpy %1").arg(dialog.writtenFor) : ""]
                          .filter(part => part !== "").join(" · ")
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.caption.size
                    wrapMode: Text.Wrap
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                Text {
                    width: parent.width
                    visible: dialog.installedVersion !== ""
                    textFormat: Text.PlainText
                    text: qsTr("Replaces version %1").arg(dialog.installedVersion)
                    color: Theme.colors.infoText
                    font.pixelSize: Theme.type.caption.size
                    wrapMode: Text.Wrap
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                Text {
                    objectName: "installPublisher"
                    width: parent.width
                    visible: text !== ""
                    textFormat: Text.PlainText
                    text: dialog.publisher.text ?? ""
                    color: dialog.publisher.state === "verified" ? Theme.colors.successText
                         : dialog.publisher.state === "unsigned" || dialog.publisher.state === "signed"
                           ? Theme.colors.textSecondary
                         : Theme.colors.warningText
                    font.pixelSize: Theme.type.caption.size
                    wrapMode: Text.Wrap
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                Text {
                    objectName: "installSource"
                    width: parent.width
                    visible: dialog.source !== ""
                    textFormat: Text.PlainText
                    text: dialog.origin === "update"
                          ? qsTr("Downloaded from %1 · size and SHA-256 match the update list").arg(dialog.source)
                          : qsTr("Downloaded from %1 · SHA-256 matches the link").arg(dialog.source)
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.caption.size
                    wrapMode: Text.Wrap
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }
            }

            InlineAlert {
                objectName: "unsignedNative"
                width: parent.width
                visible: dialog.unsignedNative && !dialog.refused
                tone: dialog.restricted ? "info" : "warn"
                title: qsTr("Unsigned native code")
                detail: dialog.restricted
                        ? qsTr("The package is not signed, so there is no way to tell who made it.")
                        : qsTr("Its DLL runs with full rights on this computer, and without a signature nobody can tell "
                               + "who made it or whether it was changed.")
            }

            Text {
                width: parent.width
                visible: dialog.description !== ""
                textFormat: Text.PlainText
                text: dialog.description
                color: Theme.colors.textPrimary
                font.pixelSize: Theme.type.body.size
                wrapMode: Text.Wrap
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            Text {
                width: parent.width
                visible: dialog.info.ok !== true
                textFormat: Text.PlainText
                text: qsTr("This package can't be installed.")
                color: Theme.colors.dangerText
                font.pixelSize: Theme.type.body.size
                wrapMode: Text.Wrap
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
            }

            InlineAlert {
                objectName: "installCompatibility"
                width: parent.width
                visible: dialog.compatibilityText !== ""
                tone: "bad"
                title: dialog.compatibilityText
            }

            Column {
                objectName: "installChanges"
                width: parent.width
                visible: dialog.changes !== null
                spacing: Theme.space.sm

                Row {
                    width: parent.width
                    spacing: Theme.space.sm

                    Heading {
                        width: Math.min(implicitWidth, parent.width - (changesInfo.visible ? changesInfo.width + parent.spacing : 0))
                        text: qsTr("What changes from version %1").arg(dialog.changes?.from ?? "")
                    }

                    InfoButton {
                        id: changesInfo

                        objectName: "installInterfaces"
                        anchors.verticalCenter: parent.verticalCenter
                        visible: dialog.interfaces.length > 0
                        title: qsTr("What changes from version %1").arg(dialog.changes?.from ?? "")
                        info: qsTr("Interface versions: %1").arg(dialog.interfaces.map(
                            item => item.before === "" ? qsTr("%1 %2 (new)").arg(item.point).arg(item.after)
                                  : item.after === "" ? qsTr("%1 (no longer used)").arg(item.point)
                                  : qsTr("%1 %2 → %3").arg(item.point).arg(item.before).arg(item.after))
                            .join(qsTr(", ", "list separator")))
                    }
                }

                InlineAlert {
                    objectName: "installConsent"
                    width: parent.width
                    visible: dialog.changes?.needsConsent === true
                    tone: "warn"
                    title: qsTr("It asks for more than before")
                    detail: qsTr("It stays off after installing until you turn it on again in Extensions.")
                }

                Text {
                    width: parent.width
                    visible: dialog.addedPermissions.length + dialog.removedPermissions.length
                             + dialog.addedDependencies.length + dialog.removedDependencies.length === 0
                    textFormat: Text.PlainText
                    text: qsTr("Its permissions and dependencies stay the same")
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.caption.size
                    wrapMode: Text.Wrap
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                Repeater {
                    model: dialog.addedPermissions

                    delegate: ChangeLine {
                        required property var modelData

                        objectName: "addedPermission"
                        iconName: "plus"
                        tint: Theme.colors.warningText
                        title: qsTr("New: %1").arg(modelData.title ?? "")
                        info: modelData.reason ?? ""
                        detail: modelData.scope ?? ""
                    }
                }

                Repeater {
                    model: dialog.removedPermissions

                    delegate: ChangeLine {
                        required property var modelData

                        objectName: "removedPermission"
                        iconName: "minus"
                        title: qsTr("No longer: %1").arg(modelData.title ?? "")
                    }
                }

                Repeater {
                    model: dialog.addedDependencies

                    delegate: ChangeLine {
                        required property string modelData

                        objectName: "addedDependency"
                        iconName: "plus"
                        tint: Theme.colors.warningText
                        title: qsTr("Now needs %1").arg(modelData)
                    }
                }

                Repeater {
                    model: dialog.removedDependencies

                    delegate: ChangeLine {
                        required property string modelData

                        objectName: "removedDependency"
                        iconName: "minus"
                        title: qsTr("No longer needs %1").arg(modelData)
                    }
                }
            }

            Column {
                objectName: "nativeCheck"
                width: parent.width
                visible: dialog.nativeCode
                spacing: Theme.space.sm

                Row {
                    width: parent.width
                    spacing: Theme.space.sm

                    Heading {
                        width: Math.min(implicitWidth, parent.width - (nativeInfo.visible ? nativeInfo.width + parent.spacing : 0))
                        text: dialog.restricted ? qsTr("Restricted native code") : qsTr("Native code")
                    }

                    InfoButton {
                        id: nativeInfo

                        anchors.verticalCenter: parent.verticalCenter
                        title: dialog.restricted ? qsTr("Restricted native code") : qsTr("Native code")
                        info: dialog.restricted
                              ? qsTr("It runs its own Windows code in a separate process without rights of its own.")
                              : qsTr("It runs its own Windows code in a separate process.")
                    }
                }

                Text {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: qsTr("GameScrcpy checked this code before installing:")
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.caption.size
                    wrapMode: Text.Wrap
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                InlineAlert {
                    objectName: "nativeRestricted"
                    width: parent.width
                    visible: dialog.restricted && !dialog.refused
                    tone: "info"
                    title: qsTr("Restricted: it can only do what it declares")
                    detail: qsTr("Its code cannot open your files, use the network or start other programs.")
                }

                InlineAlert {
                    objectName: "nativeRefused"
                    width: parent.width
                    visible: dialog.refused
                    tone: "bad"
                    title: qsTr("Not installed, for your safety")
                    detail: dialog.refused ? [dialog.security.reason ?? "", dialog.security.detail ?? ""]
                                             .filter(part => part !== "").join("\n")
                                           : ""
                }

                InlineAlert {
                    objectName: "nativeAuthor"
                    width: parent.width
                    visible: dialog.signedByAuthor
                             && (dialog.publisher.state === "verified" || dialog.publisher.state === "signed")
                    tone: "info"
                    title: qsTr("Signed by its author")
                }

                Row {
                    width: parent.width
                    visible: dialog.nativeCode && dialog.security.scan === "clean"
                    spacing: Theme.space.sm

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: "circle-check"
                        size: Theme.size.iconSmall
                        color: Theme.colors.successText
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("Windows Security found no threat")
                        color: Theme.colors.textSecondary
                        font.pixelSize: Theme.type.caption.size
                        Accessible.role: Accessible.StaticText
                        Accessible.name: text
                    }
                }

                Text {
                    width: parent.width
                    visible: dialog.nativeCode && dialog.capabilities.length === 0
                    textFormat: Text.PlainText
                    text: qsTr("Its code uses none of the system functions that are checked: network, files, keyboard and mouse, other programs.")
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.caption.size
                    wrapMode: Text.Wrap
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                Text {
                    objectName: "nativeBlocked"
                    width: parent.width
                    visible: dialog.restricted && dialog.capabilities.length > 0
                    textFormat: Text.PlainText
                    text: qsTr("Its code calls these system functions; the sandbox blocks them:")
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.caption.size
                    wrapMode: Text.Wrap
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                Repeater {
                    model: dialog.capabilities

                    delegate: Row {
                        id: capability

                        required property var modelData

                        objectName: "nativeCapability"
                        width: parent ? parent.width : implicitWidth
                        spacing: Theme.space.sm

                        Icon {
                            y: Theme.space.xxs
                            name: capability.modelData.blocked === true ? "shield"
                                  : capability.modelData.declared === true ? "check" : "triangle-alert"
                            size: Theme.size.iconSmall
                            color: capability.modelData.blocked === true || capability.modelData.declared === true
                                   ? Theme.colors.textSecondary : Theme.colors.warningText
                        }

                        Column {
                            width: capability.width - Theme.size.iconSmall - capability.spacing
                            spacing: Theme.space.xxs

                            Text {
                                width: parent.width
                                textFormat: Text.PlainText
                                text: capability.modelData.title ?? ""
                                color: Theme.colors.textPrimary
                                font.pixelSize: Theme.type.label.size
                                font.weight: Theme.type.label.weight
                                wrapMode: Text.Wrap
                                Accessible.role: Accessible.StaticText
                                Accessible.name: text
                            }

                            Text {
                                width: parent.width
                                visible: text !== ""
                                textFormat: Text.PlainText
                                text: (capability.modelData.functions ?? []).join(", ")
                                color: Theme.colors.textTertiary
                                font.family: Theme.type.monoFamily
                                font.pixelSize: Theme.type.caption.size
                                wrapMode: Text.Wrap
                                Accessible.role: Accessible.StaticText
                                Accessible.name: text
                            }
                        }
                    }
                }

                Repeater {
                    model: dialog.warnings

                    delegate: Row {
                        id: warning

                        required property string modelData

                        objectName: "nativeWarning"
                        width: parent ? parent.width : implicitWidth
                        spacing: Theme.space.sm

                        Icon {
                            y: Theme.space.xxs
                            name: "triangle-alert"
                            size: Theme.size.iconSmall
                            color: Theme.colors.warningText
                        }

                        Text {
                            width: warning.width - Theme.size.iconSmall - warning.spacing
                            textFormat: Text.PlainText
                            text: warning.modelData
                            color: Theme.colors.textPrimary
                            font.pixelSize: Theme.type.caption.size
                            wrapMode: Text.Wrap
                            Accessible.role: Accessible.AlertMessage
                            Accessible.name: text
                        }
                    }
                }
            }

            Column {
                width: parent.width
                visible: dialog.readable
                spacing: Theme.space.sm

                Heading {
                    text: qsTr("Permissions")
                }

                Text {
                    width: parent.width
                    visible: dialog.permissions.length === 0
                    textFormat: Text.PlainText
                    text: qsTr("Needs no permissions")
                    color: Theme.colors.textSecondary
                    font.pixelSize: Theme.type.body.size
                    wrapMode: Text.Wrap
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                Repeater {
                    model: dialog.permissions

                    delegate: Column {
                        id: permission

                        required property var modelData

                        width: parent ? parent.width : implicitWidth
                        spacing: Theme.space.xxs

                        Row {
                            width: parent.width
                            spacing: Theme.space.sm

                            Text {
                                width: Math.min(implicitWidth, parent.width - (permissionInfo.visible ? permissionInfo.width + parent.spacing : 0))
                                textFormat: Text.PlainText
                                text: permission.modelData.title ?? ""
                                color: Theme.colors.textPrimary
                                font.pixelSize: Theme.type.label.size
                                font.weight: Theme.type.label.weight
                                wrapMode: Text.Wrap
                                Accessible.role: Accessible.StaticText
                                Accessible.name: text
                            }

                            InfoButton {
                                id: permissionInfo

                                anchors.verticalCenter: parent.verticalCenter
                                visible: (permission.modelData.reason ?? "") !== ""
                                title: permission.modelData.title ?? ""
                                info: permission.modelData.reason ?? ""
                            }
                        }

                        Text {
                            objectName: "permissionScope"
                            width: parent.width
                            visible: text !== ""
                            textFormat: Text.PlainText
                            text: permission.modelData.scope ?? ""
                            color: Theme.colors.textTertiary
                            font.pixelSize: Theme.type.caption.size
                            wrapMode: Text.Wrap
                            Accessible.role: Accessible.StaticText
                            Accessible.name: text
                        }
                    }
                }
            }

            Column {
                width: parent.width
                visible: dialog.dependencies.length > 0
                spacing: Theme.space.sm

                Heading {
                    text: qsTr("Dependencies")
                }

                Repeater {
                    model: dialog.dependencies

                    delegate: Row {
                        id: dependency

                        required property var modelData

                        width: parent ? parent.width : implicitWidth
                        spacing: Theme.space.sm

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.min(implicitWidth, dependency.width - range.width - dependency.spacing
                                            - (optional.visible ? optional.width + dependency.spacing : 0))
                            textFormat: Text.PlainText
                            text: dependency.modelData.id ?? ""
                            color: Theme.colors.textPrimary
                            font.pixelSize: Theme.type.label.size
                            font.weight: Theme.type.label.weight
                            elide: Text.ElideMiddle
                            Accessible.role: Accessible.StaticText
                            Accessible.name: text
                        }

                        Text {
                            id: range

                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: dependency.modelData.range ?? ""
                            color: Theme.colors.textSecondary
                            font.family: Theme.type.monoFamily
                            font.pixelSize: Theme.type.caption.size
                            Accessible.role: Accessible.StaticText
                            Accessible.name: text
                        }

                        StatusPill {
                            id: optional

                            anchors.verticalCenter: parent.verticalCenter
                            visible: dependency.modelData.optional === true
                            text: qsTr("Optional")
                        }
                    }
                }
            }

            ProblemList {
                width: parent.width
                problems: dialog.problems
            }

            Text {
                width: parent.width
                visible: dialog.info.ok === true && ExtensionHost.installing
                textFormat: Text.PlainText
                text: qsTr("Another installation is in progress.")
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.caption.size
                wrapMode: Text.Wrap
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
        }
    }

    component Heading: Text {
        textFormat: Text.PlainText
        width: parent ? parent.width : implicitWidth
        color: Theme.colors.textTertiary
        font.pixelSize: Theme.type.caption.size
        font.weight: Font.DemiBold
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }

    component ChangeLine: Row {
        id: line

        property string iconName
        property string title
        property string info
        property string detail
        property color tint: Theme.colors.textSecondary

        width: parent ? parent.width : implicitWidth
        spacing: Theme.space.sm

        Icon {
            y: Theme.space.xxs
            name: line.iconName
            size: Theme.size.iconSmall
            color: line.tint
        }

        Column {
            width: line.width - Theme.size.iconSmall - line.spacing
            spacing: Theme.space.xxs

            Row {
                width: parent.width
                spacing: Theme.space.sm

                Text {
                    width: Math.min(implicitWidth, parent.width - (lineInfo.visible ? lineInfo.width + parent.spacing : 0))
                    textFormat: Text.PlainText
                    text: line.title
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.label.size
                    font.weight: Theme.type.label.weight
                    wrapMode: Text.Wrap
                    Accessible.role: Accessible.StaticText
                    Accessible.name: text
                }

                InfoButton {
                    id: lineInfo

                    anchors.verticalCenter: parent.verticalCenter
                    visible: line.info !== ""
                    title: line.title
                    info: line.info
                }
            }

            Text {
                width: parent.width
                visible: text !== ""
                textFormat: Text.PlainText
                text: line.detail
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.caption.size
                wrapMode: Text.Wrap
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }
        }
    }
}
