pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQml.Models
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App
import "ExtensionLook.js" as ExtensionLook

SettingsSheet {
    id: sheet

    property string entryKey
    readonly property var entry: ExtensionHost.entries.find(item => item.key === sheet.entryKey) ?? null
    readonly property string extensionId: sheet.entry !== null ? sheet.entry.id : ""
    readonly property string lead: sheet.entry !== null ? ExtensionLook.lead(sheet.entry) : ""
    readonly property var parameters: SettingsCatalog.extensionGroups.find(group => group.id === sheet.extensionId)?.settings
                                      ?? []
    readonly property var grants: HardwareAccess.grants[sheet.extensionId] ?? []
    readonly property var folders: FileAccess.folders[sheet.extensionId] ?? []
    readonly property var extensionPanels: ExtensionPanels.panels.filter(each => each.where === "extension"
                                                                         && each.extension === sheet.extensionId)
    readonly property var addOns: sheet.extensionId !== "" ? ExtensionHost.addOns[sheet.extensionId] ?? [] : []
    readonly property var settingRows: {
        const found = []
        for (let i = 0; i < parameterRows.count; ++i) {
            const row = parameterRows.itemAt(i) as SettingRow
            if (row !== null)
                found.push(row)
        }
        return found
    }
    readonly property bool restorable: sheet.settingRows.some(row => row.changed)

    function openFor(item: var) {
        sheet.entryKey = item.key ?? ""
        sheet.open()
    }

    function restoreAll() {
        for (const row of sheet.settingRows) {
            if (row.changed)
                row.restore()
        }
    }

    objectName: "extensionSettingsSheet"
    title: sheet.entry !== null ? sheet.entry.name : ""
    subtitle: sheet.entry !== null
              ? [qsTr("Extension"), sheet.entry.version, sheet.entry.builtin ? qsTr("Built-in") : (sheet.entry.authors ?? "")]
                .filter(part => part !== "").join(" · ")
              : ""
    statusText: ExtensionHost.addOnProblem !== "" ? qsTr("Not saved") : ""
    statusTone: "bad"
    iconName: ExtensionLook.icon(sheet.lead)
    tone: ExtensionLook.tone(sheet.lead)
    alternativeText: qsTr("Restore defaults")
    onAlternativeChosen: sheet.restoreAll()
    onEntryChanged: {
        if (sheet.opened && (sheet.entry === null || sheet.entry.active !== true))
            sheet.close()
    }

    SectionLabel {
        objectName: "extensionParameters"
        Layout.fillWidth: true
        visible: sheet.parameters.length > 0
        text: qsTr("Parameters")
    }

    Repeater {
        id: parameterRows

        model: sheet.parameters

        delegate: DelegateChooser {
            role: "control"

            DelegateChoice {
                roleValue: "switch"

                SwitchSetting {
                    required property var modelData

                    Layout.fillWidth: true
                    path: modelData.path
                    scopeDevice: ""
                    visible: true
                    highlight: ""
                }
            }
            DelegateChoice {
                roleValue: "select"

                SelectSetting {
                    id: choiceRow

                    required property var modelData

                    Layout.fillWidth: true
                    path: modelData.path
                    scopeDevice: ""
                    visible: true
                    highlight: ""
                    labels: choiceRow.entry?.choiceLabels ?? ({})
                }
            }
            DelegateChoice {
                roleValue: "slider"

                SliderSetting {
                    id: sliderRow

                    required property var modelData

                    Layout.fillWidth: true
                    path: modelData.path
                    scopeDevice: ""
                    visible: true
                    highlight: ""
                    step: sliderRow.entry?.step ?? 1
                    decimals: sliderRow.entry?.decimals ?? 0
                }
            }
            DelegateChoice {
                roleValue: "number"

                NumberSetting {
                    id: numberRow

                    required property var modelData

                    Layout.fillWidth: true
                    path: modelData.path
                    scopeDevice: ""
                    visible: true
                    highlight: ""
                    decimals: numberRow.entry?.decimals ?? 0
                }
            }
            DelegateChoice {
                roleValue: "text"

                TextSetting {
                    required property var modelData

                    Layout.fillWidth: true
                    path: modelData.path
                    scopeDevice: ""
                    visible: true
                    highlight: ""
                }
            }
        }
    }

    Repeater {
        model: sheet.extensionPanels.length

        delegate: ColumnLayout {
            id: panelGroup

            required property int index
            readonly property var panelEntry: sheet.extensionPanels[panelGroup.index] ?? null

            objectName: "extensionPanel"
            Layout.fillWidth: true
            spacing: 0

            SectionLabel {
                Layout.fillWidth: true
                topPadding: Theme.space.md + Theme.space.xxs
                text: panelGroup.panelEntry !== null ? panelGroup.panelEntry.title : ""
            }

            UiPanelBlock {
                objectName: "extensionPanelView"
                Layout.fillWidth: true
                Layout.leftMargin: Theme.size.dialogPadding
                Layout.rightMargin: Theme.size.dialogPadding
                Layout.preferredHeight: implicitHeight
                entry: panelGroup.panelEntry
                shown: sheet.visible
            }
        }
    }

    SectionLabel {
        objectName: "extensionAddOns"
        Layout.fillWidth: true
        visible: sheet.addOns.length > 0
        topPadding: Theme.space.md + Theme.space.xxs
        text: qsTr("Add-ons for every profile")
    }

    InlineAlert {
        objectName: "addOnProblem"
        Layout.fillWidth: true
        Layout.leftMargin: Theme.size.dialogPadding
        Layout.rightMargin: Theme.size.dialogPadding
        visible: ExtensionHost.addOnProblem !== ""
        tone: "bad"
        compact: true
        title: ExtensionHost.addOnProblem
        actionText: qsTr("Dismiss")
        onActionTriggered: ExtensionHost.reportAddOnProblem("")
    }

    Repeater {
        model: sheet.addOns.length

        delegate: SettingsRow {
            id: addOnRow

            required property int index
            readonly property var modelData: index < sheet.addOns.length ? sheet.addOns[index] : ({})

            objectName: "extensionAddOn"
            Layout.fillWidth: true
            divider: true
            title: modelData.title ?? ""
            description: modelData.description ?? ""
            note: qsTr("Works on: %1").arg(modelData.fits ?? "")

            Switch {
                id: addOnOn

                objectName: "extensionAddOnSwitch"
                checked: addOnRow.modelData.on === true
                Accessible.name: addOnRow.modelData.title ?? ""
                onToggled: on => ExtensionHost.setGlobalAddOn(sheet.extensionId, addOnRow.modelData.name ?? "", on)
            }

            below: DeclaredParams {
                width: parent ? parent.width : 0
                visible: addOnRow.modelData.on === true && addOnRow.modelData.paramsUnreadable !== true
                         && params.length > 0
                params: addOnRow.modelData.params ?? []
                onEdited: (key, json) => ExtensionHost.setGlobalAddOnParam(sheet.extensionId,
                                                                          addOnRow.modelData.name ?? "", key, json)
            }

            Text {
                width: parent ? parent.width : 0
                visible: addOnRow.modelData.on === true && addOnRow.modelData.paramsUnreadable === true
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: qsTr("The saved values of this add-on are nested too deeply to be read, so they cannot be shown here and nothing will be changed.")
                color: Theme.colors.warningText
                font: Theme.type.cap.font
            }
        }
    }

    SectionLabel {
        objectName: "extensionDevices"
        Layout.fillWidth: true
        visible: sheet.grants.length > 0
        topPadding: Theme.space.md + Theme.space.xxs
        text: qsTr("Devices it may use")
    }

    AllowedDevices {
        Layout.fillWidth: true
        visible: sheet.grants.length > 0
        owner: sheet.extensionId
    }

    SectionLabel {
        objectName: "extensionFolders"
        Layout.fillWidth: true
        visible: sheet.folders.length > 0
        topPadding: Theme.space.md + Theme.space.xxs
        text: qsTr("Folders it may use")
    }

    AllowedFolders {
        Layout.fillWidth: true
        visible: sheet.folders.length > 0
        owner: sheet.extensionId
    }

    Item {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.space.sm
    }
}
