pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Dialog {
    id: dialog

    property string kind
    property string serial
    property string target
    readonly property bool apps: dialog.kind === "apps"
    readonly property real room: parent ? parent.height - 2 * Theme.space.xxl : Theme.size.appsDialogHeight

    function showApps(serial: string, target: string) {
        dialog.kind = "apps"
        dialog.serial = serial
        dialog.target = target
        dialog.open()
    }

    function showFiles(serial: string) {
        dialog.kind = "files"
        dialog.serial = serial
        dialog.target = ""
        dialog.open()
    }

    objectName: dialog.apps ? "appsDialog" : "filesDialog"
    title: dialog.apps ? qsTr("Apps") : qsTr("Files")
    subtitle: dialog.apps
              ? [AppCatalog.phoneName, AppCatalog.total > 0 ? qsTr("%n app(s)", "", AppCatalog.total) : ""]
                .filter(part => part !== "").join(" · ")
              : [PhoneFiles.phoneName, PhoneFiles.storageText].filter(part => part !== "").join(" · ")
    iconName: dialog.apps ? "apps" : "folder"
    tone: dialog.apps ? "teal" : "amber"
    implicitWidth: Math.min(parent ? parent.width - 2 * Theme.space.xxl : Infinity,
                            dialog.apps ? Theme.size.appsDialogWidth : Theme.size.filesDialogWidth)
    implicitHeight: Math.min(dialog.room, dialog.apps ? Theme.size.appsDialogHeight : Theme.size.filesDialogHeight)
    acceptText: dialog.apps ? "" : qsTr("Done")
    rejectText: ""

    contentItem: Item {
        Loader {
            anchors.fill: parent
            active: dialog.visible && dialog.serial !== ""
            sourceComponent: dialog.apps ? appsComponent : filesComponent
        }
    }

    Component {
        id: appsComponent

        AppsPage {
            serial: dialog.serial
            target: dialog.target
            onBack: dialog.close()
        }
    }

    Component {
        id: filesComponent

        FilesPage {
            serial: dialog.serial
            onBack: dialog.close()
        }
    }
}
