pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App
import "ExtensionLook.js" as ExtensionLook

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
    readonly property var permissionIcons: ({
        "device.input": "tap",
        "device.screen": "image",
        "device.clipboard": "copy",
        "device.apps": "apps",
        "devices.other": "monitor-smartphone",
        "mapping": "keyboard",
        "notify": "bell",
        "network": "globe",
        "files.pick": "file",
        "files.paths": "folder",
        "input.read": "mouse",
        "hardware": "usb",
        "ai": "sparkles",
        "devices.provide": "smartphone",
        "network.listen": "plug",
        "speech.listen": "mic",
        "events.app": "activity",
        "input.provide": "gamepad",
        "transport": "link",
        "media.capture": "camera",
        "media.output": "share"
    })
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
    readonly property string fileName: decodeURIComponent(packageUrl.substring(packageUrl.lastIndexOf("/") + 1))
    readonly property string lead: ExtensionLook.lead(dialog.info)
    readonly property real bodyLimit: (dialog.parent ? dialog.parent.height : 0) - 2 * Theme.space.x4
                                      - dialog.implicitHeaderHeight - dialog.implicitFooterHeight
                                      - dialog.topPadding - dialog.bottomPadding

    objectName: "installDialog"
    iconName: ExtensionLook.icon(dialog.lead)
    tone: ExtensionLook.tone(dialog.lead)
    implicitWidth: Theme.size.choiceDialog
    title: {
        const name = info.name || info.id || dialog.fileName
        if (dialog.origin === "update")
            return dialog.version !== "" ? qsTr("Update “%1” to %2?").arg(name).arg(dialog.version)
                                         : qsTr("Update “%1”?").arg(name)
        return dialog.version !== "" ? qsTr("Install “%1” %2?").arg(name).arg(dialog.version)
                                     : qsTr("Install “%1”?").arg(name)
    }
    subtitle: [dialog.publisher.text ?? (dialog.authors.length > 0 ? dialog.authors.join(qsTr(", ", "list separator")) : ""),
               dialog.fileName, info.license ?? ""].filter(part => part !== "").join(" · ")
    acceptText: dialog.nativeCode ? qsTr("Trust and install")
                                  : dialog.origin === "update" ? qsTr("Update") : qsTr("Install")
    acceptEnabled: dialog.installable
    onAccepted: ExtensionHost.installPackage(dialog.packageUrl)
    onClosed: {
        dialog.source = ""
        dialog.origin = ""
        ExtensionLinks.release()
        ExtensionUpdates.release()
    }

    component Heading: Text {
        textFormat: Text.PlainText
        width: parent ? parent.width : implicitWidth
        color: Theme.colors.textSecondary
        font: Theme.type.cap.font
        Accessible.role: Accessible.Heading
        Accessible.name: text
    }

    component Fact: Text {
        width: parent ? parent.width : implicitWidth
        visible: text !== ""
        textFormat: Text.PlainText
        color: Theme.colors.textTertiary
        font: Theme.type.cap.font
        wrapMode: Text.Wrap
        Accessible.role: Accessible.StaticText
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

            Row {
                width: parent.width
                spacing: Theme.space.xs

                Text {
                    width: Math.min(implicitWidth, parent.width - (lineInfo.visible ? lineInfo.width + parent.spacing : 0))
                    textFormat: Text.PlainText
                    text: line.title
                    color: Theme.colors.textPrimary
                    font: Theme.type.label.font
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

            Fact {
                text: line.detail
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
            spacing: Theme.space.md

            Text {
                width: parent.width
                visible: dialog.description !== ""
                textFormat: Text.PlainText
                text: dialog.description
                color: Theme.colors.textSecondary
                font: Theme.type.text13.font
                wrapMode: Text.Wrap
                Accessible.role: Accessible.StaticText
                Accessible.name: text
            }

            Column {
                width: parent.width
                visible: dialog.installedVersion !== "" || dialog.source !== ""

                Fact {
                    text: dialog.installedVersion !== "" ? qsTr("Replaces version %1").arg(dialog.installedVersion) : ""
                }

                Fact {
                    objectName: "installSource"
                    text: dialog.source === "" ? ""
                          : dialog.origin === "update"
                            ? qsTr("Downloaded from %1 · size and SHA-256 match the update list").arg(dialog.source)
                            : qsTr("Downloaded from %1 · SHA-256 matches the link").arg(dialog.source)
                }

                Fact {
                    objectName: "installPublisher"
                    visible: dialog.publisher.state !== undefined && dialog.publisher.state !== "verified"
                             && dialog.publisher.state !== "unsigned" && dialog.publisher.state !== "signed"
                    color: Theme.colors.warningText
                    text: dialog.publisher.text ?? ""
                }
            }

            InlineAlert {
                objectName: "unsignedNative"
                width: parent.width
                visible: dialog.unsignedNative && !dialog.refused
                compact: true
                tone: dialog.restricted ? "info" : "warn"
                title: qsTr("Unsigned native code")
                detail: dialog.restricted
                        ? qsTr("The package is not signed, so there is no way to tell who made it.")
                        : qsTr("Its DLL runs with full rights on this computer, and without a signature nobody can tell "
                               + "who made it or whether it was changed.")
            }

            InlineAlert {
                width: parent.width
                visible: dialog.info.ok !== true
                compact: true
                tone: "bad"
                title: qsTr("This package can't be installed.")
            }

            InlineAlert {
                objectName: "installCompatibility"
                width: parent.width
                visible: dialog.compatibilityText !== ""
                compact: true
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
                    spacing: Theme.space.xs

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
                    compact: true
                    tone: "warn"
                    title: qsTr("It asks for more than before")
                    detail: qsTr("It stays off after installing until you turn it on again in Extensions.")
                }

                Fact {
                    visible: dialog.addedPermissions.length + dialog.removedPermissions.length
                             + dialog.addedDependencies.length + dialog.removedDependencies.length === 0
                    text: qsTr("Its permissions and dependencies stay the same")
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
                width: parent.width
                visible: dialog.readable
                spacing: Theme.space.sm + Theme.space.xxs

                Heading {
                    text: qsTr("Permissions it needs")
                }

                Fact {
                    visible: dialog.permissions.length === 0
                    color: Theme.colors.textSecondary
                    text: qsTr("Needs no permissions")
                }

                Repeater {
                    model: dialog.permissions

                    delegate: Row {
                        id: permission

                        required property var modelData

                        objectName: "installPermission"
                        width: parent ? parent.width : implicitWidth
                        spacing: Theme.space.sm + Theme.space.xxs

                        Tile {
                            small: true
                            tone: "slate"
                            iconName: dialog.permissionIcons[permission.modelData.name ?? ""] ?? "shield"
                        }

                        Column {
                            width: permission.width - Theme.size.tileSmall - permission.spacing

                            Text {
                                width: parent.width
                                textFormat: Text.PlainText
                                text: permission.modelData.title ?? ""
                                color: Theme.colors.textPrimary
                                font: Theme.type.label.font
                                wrapMode: Text.Wrap
                                Accessible.role: Accessible.StaticText
                                Accessible.name: text
                            }

                            Fact {
                                objectName: "permissionReason"
                                text: (permission.modelData.reason ?? "") !== ""
                                      ? qsTr("The author says: %1").arg(permission.modelData.reason) : ""
                            }

                            Fact {
                                objectName: "permissionScope"
                                text: permission.modelData.scope ?? ""
                            }
                        }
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
                    spacing: Theme.space.xs

                    Heading {
                        width: Math.min(implicitWidth, parent.width - (nativeInfo.visible ? nativeInfo.width + parent.spacing : 0))
                        text: dialog.restricted ? qsTr("Restricted native code · it runs its own program on this computer")
                                                : qsTr("Native code · it runs its own program on this computer")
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

                InlineAlert {
                    objectName: "nativeRestricted"
                    width: parent.width
                    visible: dialog.restricted && !dialog.refused
                    compact: true
                    tone: "info"
                    title: qsTr("Restricted: it can only do what it declares")
                    detail: qsTr("Its code cannot open your files, use the network or start other programs.")
                }

                InlineAlert {
                    objectName: "nativeRefused"
                    width: parent.width
                    visible: dialog.refused
                    compact: true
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
                    compact: true
                    tone: "info"
                    title: qsTr("Signed by its author")
                }

                Row {
                    width: parent.width
                    visible: dialog.nativeCode && dialog.security.scan === "clean"
                    spacing: Theme.space.sm

                    Icon {
                        anchors.verticalCenter: parent.verticalCenter
                        name: "okc"
                        size: Theme.size.iconSmall
                        color: Theme.colors.successText
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: qsTr("Windows Security found no threat")
                        color: Theme.colors.textSecondary
                        font: Theme.type.cap.font
                        Accessible.role: Accessible.StaticText
                        Accessible.name: text
                    }
                }

                Fact {
                    visible: dialog.nativeCode && dialog.capabilities.length === 0
                    color: Theme.colors.textSecondary
                    text: qsTr("Its code uses none of the system functions that are checked: network, files, keyboard and mouse, other programs.")
                }

                Fact {
                    objectName: "nativeBlocked"
                    visible: dialog.restricted && dialog.capabilities.length > 0
                    color: Theme.colors.textSecondary
                    text: qsTr("Its code calls these system functions; the sandbox blocks them:")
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
                                  : capability.modelData.declared === true ? "check" : "alert"
                            size: Theme.size.iconSmall
                            color: capability.modelData.blocked === true || capability.modelData.declared === true
                                   ? Theme.colors.textSecondary : Theme.colors.warningText
                        }

                        Column {
                            width: capability.width - Theme.size.iconSmall - capability.spacing

                            Text {
                                width: parent.width
                                textFormat: Text.PlainText
                                text: capability.modelData.title ?? ""
                                color: Theme.colors.textPrimary
                                font: Theme.type.label.font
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
                                font: Theme.type.monoSmall.font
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
                            name: "alert"
                            size: Theme.size.iconSmall
                            color: Theme.colors.warningText
                        }

                        Text {
                            width: warning.width - Theme.size.iconSmall - warning.spacing
                            textFormat: Text.PlainText
                            text: warning.modelData
                            color: Theme.colors.textPrimary
                            font: Theme.type.cap.font
                            wrapMode: Text.Wrap
                            Accessible.role: Accessible.AlertMessage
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
                            font: Theme.type.label.font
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
                            font: Theme.type.monoSmall.font
                            Accessible.role: Accessible.StaticText
                            Accessible.name: text
                        }

                        Chip {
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

            Fact {
                visible: dialog.info.ok === true && ExtensionHost.installing
                color: Theme.colors.textSecondary
                text: qsTr("Another installation is in progress.")
            }
        }
    }
}
