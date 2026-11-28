pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Dialog {
    id: dialog

    required property string serial
    property string masterName
    property bool syncing: false
    property bool touches: true
    property bool keys: true
    property var candidates: []
    property var chosen: []

    signal notified(string message)

    function show() {
        const options = DeviceManager.syncOptions(serial)
        syncing = options.syncing === true
        touches = options.touches !== false
        keys = options.keys !== false
        masterName = nameOf(serial)
        candidates = DeviceManager.syncCandidates(serial)
        chosen = candidates.filter(candidate => candidate.checked).map(candidate => candidate.serial)
        open()
    }

    function nameOf(phone: string): string {
        const lead = DeviceManager.mirrors.find(each => each.serial === phone)
        return lead !== undefined ? lead.name ?? "" : ""
    }

    function stateText(candidate: var): string {
        switch (candidate.state) {
        case "mirroring":
            return qsTr("Mirroring")
        case "online":
            return qsTr("Online")
        case "unauthorized":
            return qsTr("Waiting for authorization")
        }
        return ""
    }

    function noteOf(candidate: var): string {
        return candidate.note ?? ""
    }

    function reasonOf(candidate: var): string {
        return [dialog.stateText(candidate), dialog.noteOf(candidate)].filter(part => part !== "").join(" · ")
    }

    function choose(phone: string, on: bool) {
        const others = chosen.filter(each => each !== phone)
        chosen = on ? others.concat([phone]) : others
    }

    objectName: "syncDialog"
    implicitWidth: Theme.size.syncDialogWidth
    width: parent ? Math.min(implicitWidth, parent.width - 2 * Theme.space.lg) : implicitWidth
    iconName: "sync"
    tone: "violet"
    title: qsTr("Sync actions")
    subtitle: dialog.masterName !== "" ? qsTr("Leading: %1").arg(dialog.masterName) : ""
    acceptText: syncing ? qsTr("Apply") : qsTr("Start syncing")
    acceptIcon: "sync"
    alternativeText: syncing ? qsTr("Stop syncing") : ""
    alternativeIcon: "stop"
    acceptEnabled: dialog.chosen.length > 0 && (dialog.touches || dialog.keys)

    onAccepted: {
        const problem = DeviceManager.setSyncFollowers(dialog.serial, dialog.chosen)
        if (problem !== "") {
            dialog.notified(problem)
            return
        }
        const actions = DeviceManager.setSyncActions(dialog.serial, dialog.touches, dialog.keys)
        if (actions !== "")
            dialog.notified(actions)
    }
    onAlternativeChosen: DeviceManager.stopSync(dialog.serial)

    Column {
        width: parent.width

        Text {
            objectName: "syncReach"
            width: parent.width
            visible: dialog.candidates.length > 0
            bottomPadding: Theme.space.sm
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: qsTr("Any phone that is online can follow. A phone that is not mirroring connects for control only.")
            color: Theme.colors.textSecondary
            font: Theme.type.cap.font
        }

        Text {
            objectName: "syncNobody"
            width: parent.width
            visible: dialog.candidates.length === 0
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            text: qsTr("No other phone is online now.")
            color: Theme.colors.textTertiary
            font: Theme.type.body.font
        }

        ListView {
            objectName: "syncCandidates"
            width: parent.width
            height: Math.min(contentHeight, Theme.size.syncListRows * (Theme.size.syncRow + spacing))
            visible: count > 0
            clip: true
            spacing: Theme.space.xs
            boundsBehavior: Flickable.StopAtBounds
            model: dialog.candidates

            T.ScrollBar.vertical: ScrollBar {}

            delegate: T.AbstractButton {
                id: entry

                required property var modelData
                readonly property bool picked: dialog.chosen.includes(modelData.serial)

                objectName: "syncCandidate"
                width: ListView.view.width
                implicitHeight: Theme.size.syncRow
                enabled: modelData.enabled
                hoverEnabled: true
                checkable: true
                checked: picked
                text: modelData.name
                Accessible.role: Accessible.CheckBox
                Accessible.name: modelData.name
                onClicked: dialog.choose(modelData.serial, !picked)

                background: Rectangle {
                    radius: Theme.radius.md
                    color: entry.hovered && entry.enabled ? Theme.colors.stateHover : "transparent"

                    FocusRing {
                        visible: entry.visualFocus
                        baseRadius: parent.radius
                    }
                }

                contentItem: Row {
                    leftPadding: Theme.space.sm + Theme.space.xxs
                    spacing: Theme.space.sm + Theme.space.xxs

                    Checkbox {
                        objectName: "syncCandidateMark"
                        anchors.verticalCenter: parent.verticalCenter
                        enabled: false
                        opacity: entry.enabled ? 1 : Theme.disabledOpacity
                        checkState: entry.picked ? Qt.Checked : Qt.Unchecked
                        Accessible.ignored: true
                    }

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: entry.modelData.name
                        color: entry.enabled ? Theme.colors.textPrimary : Theme.colors.textDisabled
                        font: Theme.type.label.font
                    }

                    Text {
                        objectName: "syncCandidateState"
                        anchors.verticalCenter: parent.verticalCenter
                        textFormat: Text.PlainText
                        text: dialog.reasonOf(entry.modelData)
                        color: entry.modelData.state === "unauthorized" ? Theme.colors.warningText : Theme.colors.textTertiary
                        font: Theme.type.cap.font
                    }
                }
            }
        }

        Rectangle {
            width: parent.width
            height: Theme.size.stroke + 2 * Theme.space.sm
            color: "transparent"

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: Theme.size.stroke
                color: Theme.glass.divider
            }
        }

        SyncOption {
            objectName: "syncTouches"
            title: qsTr("Sync taps and swipes")
            description: qsTr("Each phone gets the touches at the same place on its own screen, scaled to its aspect ratio.")
            checked: dialog.touches
            onToggled: on => dialog.touches = on
        }

        SyncOption {
            objectName: "syncKeys"
            divider: true
            title: qsTr("Sync keys")
            checked: dialog.keys
            onToggled: on => dialog.keys = on
        }
    }

    component SyncOption: SettingsRow {
        id: option

        property bool checked

        signal toggled(bool on)

        width: parent ? parent.width : implicitWidth
        divider: false
        compact: true

        Switch {
            checked: option.checked
            Accessible.name: option.title
            onToggled: on => option.toggled(on)
        }
    }
}
