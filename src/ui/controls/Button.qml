pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme
import GameScrcpy.Icons

T.Button {
    id: control

    property string iconName
    property string tone: "secondary"
    property bool small: false
    property bool tiny: false
    property bool selected: false
    property bool danger: false
    property bool busy: false
    property bool chevron: false
    property var keys: []
    property string description
    property string joined
    property string toolTip
    property string shortcut
    property bool showHover: false
    property bool showFocus: false
    property bool spinnerReached: false
    property bool tooltipReached: false
    property bool focusRingReached: false
    property bool keysReached: false
    property bool chevronReached: false
    property bool backgroundReached: false
    readonly property bool tooltipWanted: control.toolTip !== "" && control.hovered && !control.down
    readonly property bool focusWanted: control.visualFocus || control.showFocus
    readonly property bool lit: (control.hovered || control.showHover) && control.enabled
    readonly property bool raised: tone !== "ghost"
    readonly property bool edged: (control.raised || !Theme.dark) && control.tone !== "accent" && !control.selected
    readonly property bool iconOnly: text === ""
    readonly property int size: tiny ? Theme.size.buttonTiny : small ? Theme.size.buttonSmall : Theme.size.button
    readonly property real cornerRadius: tiny ? Theme.radius.sm : Theme.radius.md

    readonly property color foreground: {
        if (control.tone === "accent")
            return Theme.colors.textOnAccent
        if (control.danger)
            return Theme.colors.dangerText
        if (control.selected)
            return Theme.colors.textPrimary
        switch (control.tone) {
        case "primary":
            return Theme.colors.accentText
        case "danger":
            return Theme.colors.dangerText
        case "ghost":
            return control.lit ? Theme.colors.textPrimary : Theme.colors.textSecondary
        }
        return Theme.colors.textPrimary
    }
    readonly property color fill: {
        if (control.tone === "accent")
            return Theme.colors.accent
        if (control.selected)
            return Theme.colors.stateSelected
        switch (control.tone) {
        case "ghost":
            return control.lit ? Theme.colors.stateHover : "transparent"
        case "primary":
            return Theme.glass.primary
        }
        return control.lit ? Theme.glass.controlHover : Theme.glass.control
    }

    onBusyChanged: if (busy) control.spinnerReached = true
    onTooltipWantedChanged: if (tooltipWanted) control.tooltipReached = true
    onFocusWantedChanged: if (focusWanted) control.focusRingReached = true
    onKeysChanged: if (keys.length > 0) control.keysReached = true
    onChevronChanged: if (chevron) control.chevronReached = true
    onVisibleChanged: if (visible) control.backgroundReached = true
    Component.onCompleted: {
        if (busy)
            control.spinnerReached = true
        if (tooltipWanted)
            control.tooltipReached = true
        if (focusWanted)
            control.focusRingReached = true
        if (keys.length > 0)
            control.keysReached = true
        if (chevron)
            control.chevronReached = true
        if (visible)
            control.backgroundReached = true
    }

    implicitHeight: control.size
    implicitWidth: control.iconOnly ? control.size : implicitContentWidth + leftPadding + rightPadding
    leftPadding: control.iconOnly ? 0 : control.tiny ? Theme.size.buttonPaddingTiny
                                     : control.small ? Theme.size.buttonPaddingSmall : Theme.size.buttonPadding
    rightPadding: leftPadding
    verticalPadding: 0
    spacing: control.tiny ? Theme.size.buttonGapTiny : control.small ? Theme.size.buttonGapSmall : Theme.size.buttonGap
    hoverEnabled: true
    opacity: enabled ? 1 : Theme.disabledOpacity
    font: control.tiny ? Theme.type.capMedium.font : control.small ? Theme.type.smallMedium.font : Theme.type.label.font
    scale: down ? Theme.motion.pressScale : 1

    Behavior on scale {
        NumberAnimation {
            duration: Theme.motion.fast
            easing.type: Easing.BezierSpline
            easing.bezierCurve: Theme.motion.spring
        }
    }

    Accessible.name: text !== "" ? text : description !== "" ? description : toolTip
    Accessible.description: text !== "" ? description : ""
    Keys.onReturnPressed: control.click()
    Keys.onEnterPressed: control.click()

    Loader {
        id: tooltipLoader

        active: control.tooltipReached
        sourceComponent: Tooltip {
            objectName: "toolTip"
            parent: control
            text: control.toolTip
            shortcut: control.shortcut
            wanted: control.tooltipWanted
        }
    }

    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight

        Row {
            id: row

            anchors.centerIn: parent
            spacing: control.spacing

            Loader {
                anchors.verticalCenter: parent.verticalCenter
                active: control.spinnerReached
                visible: control.busy
                sourceComponent: Spinner {
                    objectName: "spinner"
                    visible: control.busy
                }
            }

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                visible: control.iconName !== "" && !control.busy
                name: control.iconName
                color: control.foreground
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: control.text !== ""
                textFormat: Text.PlainText
                text: control.text
                font: control.font
                color: control.foreground
            }

            Loader {
                anchors.verticalCenter: parent.verticalCenter
                active: control.keysReached
                visible: control.keys.length > 0
                sourceComponent: Row {
                    objectName: "keycapRow"
                    leftPadding: Theme.space.xs - Theme.space.xxs
                    spacing: Theme.space.xxs

                    Repeater {
                        model: control.keys

                        delegate: Keycap {
                            required property string modelData

                            text: modelData
                        }
                    }
                }
            }

            Loader {
                anchors.verticalCenter: parent.verticalCenter
                active: control.chevronReached
                visible: control.chevron
                sourceComponent: Icon {
                    objectName: "chevron"
                    visible: control.chevron
                    name: "cd"
                    color: Theme.colors.textTertiary
                }
            }
        }
    }

    background: Item {
        implicitWidth: control.size
        implicitHeight: control.size

        Loader {
            anchors.fill: parent
            active: control.backgroundReached
            sourceComponent: Item {
                anchors.fill: parent

                Shadows {
                    objectName: "edgeShadow"
                    anchors.fill: parent
                    visible: control.edged
                    radius: face.radius
                    specs: control.tone === "primary" ? Theme.glass.primaryShadow : Theme.glass.controlShadow
                }

                Rectangle {
                    objectName: "edgeRing"
                    anchors.fill: parent
                    anchors.margins: -Theme.size.stroke
                    visible: !Theme.dark && control.edged
                    radius: face.radius + Theme.size.stroke
                    topLeftRadius: control.joined === "end" ? 0 : radius
                    bottomLeftRadius: control.joined === "end" ? 0 : radius
                    topRightRadius: control.joined === "start" ? 0 : radius
                    bottomRightRadius: control.joined === "start" ? 0 : radius
                    color: "transparent"
                    border.width: Theme.size.stroke
                    border.color: Theme.glass.lightEdge
                }

                Rectangle {
                    id: face

                    objectName: "face"
                    anchors.fill: parent
                    radius: control.cornerRadius
                    topLeftRadius: control.joined === "end" ? 0 : radius
                    bottomLeftRadius: control.joined === "end" ? 0 : radius
                    topRightRadius: control.joined === "start" ? 0 : radius
                    bottomRightRadius: control.joined === "start" ? 0 : radius
                    color: control.fill

                    Behavior on color {
                        ColorAnimation {
                            duration: Theme.motion.fast
                        }
                    }
                }

                Glint {
                    anchors.fill: parent
                    visible: control.raised && color.a > 0
                    radius: face.radius
                    angleDegrees: Theme.glass.buttonGlintAngle
                    reach: Theme.glass.buttonGlintReach
                }
            }
        }

        Loader {
            anchors.fill: parent
            active: control.focusRingReached
            sourceComponent: FocusRing {
                objectName: "focusRing"
                visible: control.focusWanted
                baseRadius: control.cornerRadius
            }
        }
    }
}
