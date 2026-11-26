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
    tone: "azure"
    implicitWidth: parent ? Math.min(parent.width - 2 * Theme.space.xxl, Theme.size.timelineSheet + Theme.size.sideNav)
                          : Theme.size.timelineSheet
    acceptText: qsTr("Done")
    rejectText: ""

    contentItem: Item {
        implicitHeight: (dialog.parent ? dialog.parent.height : Theme.size.timelineSheet) - 2 * Theme.space.x3l
                        - dialog.implicitHeaderHeight - dialog.implicitFooterHeight - dialog.topPadding
                        - dialog.bottomPadding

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
            framed: true
            onBack: dialog.close()
        }
    }

    Component {
        id: filesComponent

        FilesPage {
            serial: dialog.serial
            framed: true
            onBack: dialog.close()
        }
    }
}
