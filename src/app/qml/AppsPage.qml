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
    property string target
    property string openSerial: ""
    property string openTarget: ""
    readonly property string selected: AppCatalog.current
    readonly property string selectedLabel: AppCatalog.currentApp.label ?? ""
    readonly property bool canLaunch: selected !== "" && AppCatalog.ready && AppCatalog.currentApp.enabled === true
    readonly property bool canInstall: AppCatalog.canInstall
    readonly property var tones: ["orange", "azure", "teal", "lime", "rose", "amber", "violet"]

    signal back()

    component AppTile: Item {
        id: tile

        required property string packageName
        required property string label
        required property string iconUrl
        required property bool appEnabled
        required property bool checked
        readonly property bool chosen: AppCatalog.selecting ? checked : page.selected === packageName

        objectName: "appTile"
        width: grid.cellWidth
        height: grid.cellHeight
        Accessible.role: Accessible.ListItem
        Accessible.name: label
        Accessible.description: appEnabled ? "" : qsTr("Disabled")
        Accessible.selected: chosen
        Accessible.checkable: AppCatalog.selecting
        Accessible.checked: checked
        Accessible.onPressAction: tile.activate()

        function activate() {
            if (AppCatalog.selecting) {
                AppCatalog.toggleChecked(tile.packageName)
                return
            }
            page.choose(tile.packageName)
            page.launch(false)
        }

        FocusRing {
            objectName: "appTileFocus"
            visible: tile.GridView.isCurrentItem && grid.activeFocus
            baseRadius: Theme.radius.lg
        }

        Rectangle {
            width: grid.tileWidth
            height: grid.tileHeight
            radius: Theme.radius.lg
            color: tile.chosen ? Theme.colors.stateSelected : hover.hovered ? Theme.colors.stateHover
                                                                           : "transparent"
        }

        Item {
            id: art

            x: (grid.tileWidth - width) / 2
            y: Theme.size.appTilePadV
            width: Theme.size.appIcon
            height: Theme.size.appIcon
            opacity: tile.appEnabled ? 1 : Theme.disabledOpacity

            Shadows {
                anchors.fill: parent
                radius: Theme.radius.appIcon
                specs: Theme.glass.appIconShadowSpec
            }

            Rectangle {
                anchors.fill: parent
                visible: picture.status !== Image.Ready
                radius: Theme.radius.appIcon
                color: Theme.toneFill(page.toneOf(tile.packageName))

                Icon {
                    anchors.centerIn: parent
                    name: "apps"
                    size: Theme.size.iconApp
                    color: Theme.toneInk(page.toneOf(tile.packageName))
                }
            }

            Image {
                id: picture

                anchors.fill: parent
                source: tile.iconUrl
                sourceSize.width: Theme.size.appIcon * 2
                sourceSize.height: Theme.size.appIcon * 2
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                smooth: true
                mipmap: true
            }

            Rectangle {
                objectName: "disabledBadge"
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: -Theme.space.xxs
                visible: !tile.appEnabled
                width: Theme.size.badge
                height: Theme.size.badge
                radius: width / 2
                color: Theme.glass.thick
                border.width: Theme.size.stroke
                border.color: Theme.colors.strokeDefault

                Icon {
                    anchors.centerIn: parent
                    name: "power"
                    size: Theme.size.iconTiny
                    color: Theme.colors.textSecondary
                }
            }
        }

        Text {
            x: (grid.tileWidth - width) / 2
            y: art.y + art.height + Theme.size.appTileGap
            width: Math.min(implicitWidth, Theme.size.appLabel, grid.tileWidth - 2 * Theme.size.appTilePadH)
            horizontalAlignment: Text.AlignHCenter
            textFormat: Text.PlainText
            text: tile.label
            elide: Text.ElideRight
            color: tile.appEnabled ? Theme.colors.textSecondary : Theme.colors.textTertiary
            font: Theme.type.cap.font
            lineHeightMode: Text.FixedHeight
            lineHeight: Theme.type.cap.lineHeight
        }

        Checkbox {
            objectName: "appCheck"
            x: Theme.space.sm
            y: Theme.space.sm
            visible: AppCatalog.selecting
            enabled: false
            opacity: 1
            checkState: tile.checked ? Qt.Checked : Qt.Unchecked
        }

        HoverHandler {
            id: hover
        }

        TapHandler {
            acceptedModifiers: Qt.NoModifier
            onTapped: tile.activate()
        }

        TapHandler {
            acceptedModifiers: Qt.ControlModifier
            onTapped: {
                AppCatalog.selecting = true
                AppCatalog.toggleChecked(tile.packageName)
            }
        }

        TapHandler {
            acceptedButtons: Qt.RightButton
            enabled: !AppCatalog.selecting
            onTapped: eventPoint => {
                page.choose(tile.packageName)
                appMenu.popup(tile, eventPoint.position.x, eventPoint.position.y)
            }
        }
    }

    function openPhone() {
        if (page.serial === page.openSerial && page.target === page.openTarget)
            return
        page.openSerial = page.serial
        page.openTarget = page.target
        AppCatalog.openFor(page.serial, page.target)
    }

    function choose(packageName: string) {
        AppCatalog.current = packageName
    }

    function launch(independent: bool) {
        if (!canLaunch || (independent && !AppCatalog.independentDisplays))
            return
        AppCatalog.launch(selected, independent)
        notice.show(independent ? qsTr("Opening %1 on an independent display").arg(selectedLabel)
                                : qsTr("Starting %1 on the phone").arg(selectedLabel), "info")
    }

    function act(action: string, batch: bool) {
        const plan = AppCatalog.plan(action, batch)
        if ((plan.count ?? 0) === 0)
            return
        if (plan.confirm === true) {
            confirmDialog.plan = plan
            confirmDialog.open()
        } else {
            AppCatalog.run(action, plan.packages)
        }
    }

    function apksIn(urls: list<url>): int {
        let found = 0
        for (let i = 0; i < urls.length; ++i) {
            const text = urls[i].toString()
            if (text.startsWith("file:") && text.toLowerCase().endsWith(".apk"))
                ++found
        }
        return found
    }

    function toneOf(packageName: string): string {
        let hash = 0
        for (let i = 0; i < packageName.length; ++i)
            hash = (hash * 31 + packageName.charCodeAt(i)) >>> 0
        return tones[hash % tones.length]
    }

    onSerialChanged: page.openPhone()
    onTargetChanged: page.openPhone()
    Component.onCompleted: page.openPhone()
    Component.onDestruction: AppCatalog.close()

    Row {
        id: toolbar

        objectName: "appToolbar"
        width: parent.width
        visible: !AppCatalog.selecting
        spacing: Theme.space.sm

        SearchField {
            objectName: "appSearch"
            anchors.verticalCenter: parent.verticalCenter
            width: Theme.size.appSearch
            placeholderText: qsTr("Search apps")
            onTextChanged: AppCatalog.query = text
        }

        Repeater {
            model: [
                { text: qsTr("All"), count: AppCatalog.total, icon: "" },
                { text: qsTr("Games"), count: AppCatalog.games, icon: "gamepad" },
                { text: qsTr("System"), count: AppCatalog.systemApps, icon: "" }
            ]

            delegate: FilterChip {
                required property var modelData
                required property int index

                objectName: "appFilter"
                anchors.verticalCenter: parent.verticalCenter
                text: modelData.text
                count: AppCatalog.ready ? modelData.count : -1
                iconName: modelData.icon
                selected: AppCatalog.filter === index
                onClicked: AppCatalog.filter = index
            }
        }
    }

    Button {
        objectName: "launchDesktop"
        anchors.right: parent.right
        anchors.verticalCenter: toolbar.verticalCenter
        visible: !AppCatalog.selecting
        small: true
        iconName: "monitor"
        text: qsTr("Desktop on an independent display")
        enabled: AppCatalog.independentDisplays
        onClicked: AppCatalog.openDesktop()
    }

    Item {
        id: selectionBar

        objectName: "selectionBar"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: toolbar.verticalCenter
        visible: AppCatalog.selecting
        height: toolbar.height

        Row {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm

            Text {
                objectName: "selectionCount"
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: qsTr("%n app(s) selected", "", AppCatalog.checkedCount)
                color: Theme.colors.textPrimary
                font: Theme.type.label.font
            }

            Button {
                objectName: "selectAll"
                anchors.verticalCenter: parent.verticalCenter
                small: true
                tone: "ghost"
                text: qsTr("Select all")
                enabled: grid.count > 0
                onClicked: AppCatalog.checkAll()
            }

            Button {
                objectName: "selectNone"
                anchors.verticalCenter: parent.verticalCenter
                small: true
                tone: "ghost"
                text: qsTr("Select none")
                enabled: AppCatalog.checkedCount > 0
                onClicked: AppCatalog.clearChecked()
            }
        }

        Row {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm

            Repeater {
                model: [
                    { action: "forceStop", name: "batchForceStop", icon: "stop", text: qsTr("Force stop") },
                    { action: "disable", name: "batchDisable", icon: "power", text: qsTr("Disable") },
                    { action: "enable", name: "batchEnable", icon: "power", text: qsTr("Enable") },
                    { action: "clearData", name: "batchClearData", icon: "reset", text: qsTr("Clear data…") },
                    { action: "uninstall", name: "batchUninstall", icon: "trash", text: qsTr("Uninstall…") }
                ]

                delegate: Button {
                    required property var modelData

                    objectName: modelData.name
                    anchors.verticalCenter: parent.verticalCenter
                    small: true
                    danger: modelData.action === "uninstall"
                    iconName: modelData.icon
                    text: modelData.text
                    enabled: AppCatalog.ready && !AppCatalog.busy && (AppCatalog.eligible[modelData.action] ?? 0) > 0
                    onClicked: page.act(modelData.action, true)
                }
            }

            Button {
                objectName: "selectionDone"
                anchors.verticalCenter: parent.verticalCenter
                small: true
                tone: "primary"
                text: qsTr("Done")
                onClicked: AppCatalog.selecting = false
            }
        }
    }

    InlineAlert {
        id: alert

        objectName: "appsProblem"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: toolbar.bottom
        anchors.topMargin: Theme.space.md + Theme.space.xxs
        visible: AppCatalog.problem !== ""
        tone: "warn"
        title: AppCatalog.problem
        actionText: AppCatalog.needsMirror ? qsTr("Connect without mirroring")
                                           : AppCatalog.canRetry ? qsTr("Try again") : ""
        onActionTriggered: {
            if (AppCatalog.needsMirror)
                DeviceManager.connectWithoutWindow(page.serial)
            else
                AppCatalog.reload()
        }
    }

    GridView {
        id: grid

        readonly property real tileWidth: cellWidth - Theme.size.appGapH
        readonly property real tileHeight: 2 * Theme.size.appTilePadV + Theme.size.appIcon + Theme.size.appTileGap
                                           + Theme.type.cap.lineHeight

        objectName: "appGrid"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: alert.visible ? alert.bottom : toolbar.bottom
        anchors.bottom: parent.bottom
        anchors.rightMargin: -Theme.size.appGapH
        anchors.topMargin: Theme.space.md + Theme.space.xxs
        cellWidth: width / Theme.size.appColumns
        cellHeight: tileHeight + Theme.size.appGapV
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: AppCatalog.apps
        activeFocusOnTab: true

        T.ScrollBar.vertical: ScrollBar {}

        onActiveFocusChanged: if (activeFocus && grid.currentIndex < 0)
                                  grid.currentIndex = 0

        function columnsFor(): int {
            return Math.max(1, Math.round(grid.width / grid.cellWidth))
        }

        function moveCurrent(by: int) {
            if (grid.count === 0)
                return
            const next = Math.min(grid.count - 1, Math.max(0, grid.currentIndex + by))
            if (next !== grid.currentIndex) {
                grid.currentIndex = next
                grid.positionViewAtIndex(next, GridView.Contain)
            }
        }

        function currentActivate() {
            const item = grid.currentItem as AppTile
            if (item !== null)
                item.activate()
        }

        Keys.onLeftPressed: event => {
            grid.moveCurrent(-1)
            event.accepted = true
        }
        Keys.onRightPressed: event => {
            grid.moveCurrent(1)
            event.accepted = true
        }
        Keys.onUpPressed: event => {
            grid.moveCurrent(-grid.columnsFor())
            event.accepted = true
        }
        Keys.onDownPressed: event => {
            grid.moveCurrent(grid.columnsFor())
            event.accepted = true
        }
        Keys.onReturnPressed: event => {
            grid.currentActivate()
            event.accepted = true
        }
        Keys.onEnterPressed: event => {
            grid.currentActivate()
            event.accepted = true
        }
        Keys.onSpacePressed: event => {
            if (!event.isAutoRepeat)
                grid.currentActivate()
            event.accepted = true
        }

        delegate: AppTile {}

        TapHandler {
            acceptedButtons: Qt.RightButton
            enabled: !AppCatalog.selecting
            onTapped: eventPoint => {
                if (grid.itemAt(eventPoint.position.x + grid.contentX, eventPoint.position.y + grid.contentY) === null)
                    pageMenu.popup(grid, eventPoint.position.x, eventPoint.position.y)
            }
        }
    }

    Text {
        anchors.centerIn: grid
        width: Math.min(implicitWidth, grid.width)
        visible: grid.count === 0 && AppCatalog.problem === ""
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.PlainText
        text: AppCatalog.loading ? qsTr("Reading the apps on the phone…")
                                 : AppCatalog.query.trim() !== "" ? qsTr("No app matches “%1”.").arg(AppCatalog.query.trim())
                                                                  : qsTr("No app here.")
        color: Theme.colors.textSecondary
        font: Theme.type.body.font
        wrapMode: Text.Wrap
    }

    Menu {
        id: appMenu

        objectName: "appMenu"
        width: Theme.size.appMenu

        MenuItem {
            objectName: "appMenuLaunch"
            iconName: "play"
            text: qsTr("Open")
            enabled: page.canLaunch
            onTriggered: page.launch(false)
        }
        MenuItem {
            objectName: "appMenuIndependent"
            visible: AppCatalog.independentDisplays
            iconName: "monitor"
            text: qsTr("Open on an independent display")
            enabled: page.canLaunch
            onTriggered: page.launch(true)
        }
        MenuSeparator {
        }
        MenuItem {
            objectName: "appMenuInfo"
            iconName: "info"
            text: qsTr("App info")
            enabled: page.selected !== "" && AppCatalog.ready
            onTriggered: AppCatalog.showAppInfo(page.selected)
        }
    }

    Menu {
        id: pageMenu

        objectName: "appsPageMenu"
        width: Theme.size.appMenu

        MenuItem {
            objectName: "installApkButton"
            iconName: "download"
            text: qsTr("Install APK…")
            enabled: page.canInstall
            onTriggered: DialogFolders.open(apkDialog, "apps")
        }
        MenuItem {
            objectName: "selectButton"
            iconName: "check"
            text: qsTr("Select apps")
            enabled: AppCatalog.ready && AppCatalog.total > 0
            onTriggered: AppCatalog.selecting = true
        }
        MenuItem {
            objectName: "reloadApps"
            iconName: "refresh"
            text: qsTr("Read the list again")
            enabled: AppCatalog.ready || AppCatalog.canRetry
            onTriggered: AppCatalog.reload()
        }
    }

    Dialog {
        id: confirmDialog

        property var plan: ({})

        objectName: "appConfirmDialog"
        title: confirmDialog.plan.title ?? ""
        acceptText: confirmDialog.plan.accept ?? ""
        danger: confirmDialog.plan.danger === true
        onAccepted: AppCatalog.run(confirmDialog.plan.action ?? "", confirmDialog.plan.packages ?? [])

        Text {
            width: parent.width
            visible: text !== ""
            textFormat: Text.PlainText
            text: confirmDialog.plan.text ?? ""
            color: Theme.colors.textSecondary
            font: Theme.type.body.font
            wrapMode: Text.Wrap
        }
    }

    FileDialog {
        id: apkDialog

        title: qsTr("Install APK on %1").arg(AppCatalog.phoneName)
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Android apps (*.apk)")]
        onAccepted: {
            DialogFolders.remember(apkDialog, "apps")
            AppCatalog.install(apkDialog.selectedFiles)
        }
    }

    DropArea {
        id: apkDrop

        objectName: "apkDrop"
        anchors.fill: parent
        onEntered: drag => {
            if (!page.canInstall || AppCatalog.selecting || page.apksIn(drag.urls) === 0)
                drag.accepted = false
            else
                drag.accept(Qt.CopyAction)
        }
        onDropped: drop => {
            if (page.apksIn(drop.urls) === 0)
                return
            drop.accept(Qt.CopyAction)
            AppCatalog.install(drop.urls)
        }

        Rectangle {
            anchors.fill: parent
            visible: apkDrop.containsDrag
            radius: Theme.radius.lg
            color: Theme.glass.thick
            border.width: Theme.size.focusRing
            border.color: Theme.colors.accentLine

            Column {
                anchors.centerIn: parent
                spacing: Theme.space.md

                Icon {
                    anchors.horizontalCenter: parent.horizontalCenter
                    name: "download"
                    size: Theme.size.iconHero
                    color: Theme.colors.accentText
                }

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    textFormat: Text.PlainText
                    text: qsTr("Drop to install on %1").arg(AppCatalog.phoneName)
                    color: Theme.colors.textPrimary
                    font: Theme.type.sub.font
                }
            }
        }
    }

    Connections {
        target: AppCatalog

        function onReported(text: string, tone: string) {
            notice.show(text, tone)
        }
    }

    Toast {
        id: notice
    }
}
