pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls

Item {
    id: side

    required property var pin
    required property bool output
    required property string nodeKey
    property bool readOnly: false
    property string target: ""
    property string valueTag: ""
    property var keyName: null
    property var describe: null
    property var acceptPin: null
    readonly property bool exec: (pin.type ?? "") === "exec"
    readonly property bool connected: pin.connected === true
    readonly property bool hasEditor: !output && !connected && (pin.editor ?? "") !== ""
    readonly property bool hasValue: !output && !connected && (pin.editor ?? "") === "" && (pin.value ?? "") !== ""
    readonly property color tone: BlueprintLook.pin(pin.type ?? "")
    readonly property string title: {
        if ((pin.label ?? "") !== "")
            return pin.label
        if (exec)
            return output ? qsTr("Then") : qsTr("Run")
        return pin.name ?? ""
    }
    readonly property real edge: Theme.space.sm + Theme.space.xxs
    readonly property real gap: Theme.space.xs + Theme.space.xxs
    readonly property real reach: (Theme.size.bpPinHit - Theme.size.bpPin) / 2

    signal handlePressed(int button, int modifiers, point scene)
    signal handleMoved(point scene)
    signal handleReleased(point scene)
    signal committed(var value)
    signal pickRequested(string kind)
    signal choicesRequested(point scene)
    signal hintShown(string text, point scene)
    signal hintHidden()
    signal finished()

    implicitWidth: edge + handle.width + (editorLoader.active ? gap + editorLoader.width : 0)
                   + (valueLoader.active ? gap + valueLoader.width : 0)
    implicitHeight: Theme.size.bpPinRow

    component PinCard: InfoCard {
        id: pinFace

        required property string pinTitle
        required property var hint
        required property color pinTone

        readonly property var facts: {
            const made = []
            made.push({ label: qsTr("Required"), value: hint.required === true ? qsTr("Yes") : qsTr("No") })
            if (String(hint.fallback ?? "") !== "")
                made.push({ label: qsTr("Left empty"), value: String(hint.fallback) })
            return made
        }

        objectName: "bpPinCardFace"
        title: pinTitle
        kind: String(hint.type ?? "")
        kindColor: pinTone
        kindDot: pinTone
        description: String(hint.description ?? "")
        inputs: []
        outputs: []
        facts: pinFace.facts
    }

    Component {
        id: pinCardFace

        PinCard {
            pinTitle: side.title
            pinTone: side.tone
            hint: {
                const ask = side.describe
                if (typeof ask !== "function")
                    return ({})
                const asked = ask(side.nodeKey, side.pin.name ?? "")
                return asked !== null && asked !== undefined ? asked : ({})
            }
        }
    }

    Component {
        id: execGlyph

        ExecPin {
            filled: side.connected
            color: side.target === "ok" ? Theme.colors.accent : side.tone
        }
    }

    Component {
        id: dataGlyph

        Rectangle {
            width: Theme.size.bpPin
            height: width
            radius: width / 2
            color: side.connected ? border.color : "transparent"
            border.width: Theme.size.focusRing
            border.color: side.target === "ok" ? Theme.colors.accent : side.tone
        }
    }

    Item {
        id: handle

        readonly property bool output: side.output

        objectName: "bpPin_" + side.nodeKey + "_" + (side.pin.name ?? "")
        x: side.output ? side.width - side.edge - width : side.edge
        anchors.verticalCenter: parent.verticalCenter
        width: glyphBox.width + (labelLoader.active ? side.gap + labelLoader.width : 0)
        height: Theme.size.bpPinRow

        Accessible.role: Accessible.Button
        Accessible.name: (side.output ? qsTr("Output: %1") : qsTr("Input: %1")).arg(side.title)

        Item {
            id: glyphBox

            x: side.output ? handle.width - width : 0
            anchors.verticalCenter: parent.verticalCenter
            width: Theme.size.bpPin
            height: Theme.size.bpExecHeight
            opacity: side.target !== "" && side.target !== "ok" ? Theme.disabledOpacity : 1

            Rectangle {
                anchors.centerIn: parent
                visible: side.target === "ok"
                width: Theme.size.bpPin + 2 * Theme.size.fieldGlow
                height: width
                radius: width / 2
                color: Theme.colors.accentRing
            }

            Loader {
                anchors.centerIn: parent
                sourceComponent: side.exec ? execGlyph : dataGlyph
            }
        }

        Loader {
            id: labelLoader

            x: side.output ? 0 : glyphBox.width + side.gap
            anchors.verticalCenter: parent.verticalCenter
            active: (side.pin.label ?? "") !== ""

            sourceComponent: Text {
                textFormat: Text.PlainText
                text: side.pin.label ?? ""
                color: Theme.colors.textSecondary
                font.pixelSize: Theme.type.caption.size
            }
        }

        MouseArea {
            id: handleArea

            anchors.fill: parent
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            preventStealing: true
            hoverEnabled: true
            cursorShape: side.readOnly ? Qt.ArrowCursor : Qt.CrossCursor
            onPressed: mouse => {
                const point = handleArea.mapToItem(null, mouse.x, mouse.y)
                const ask = side.acceptPin
                if (mouse.button === Qt.LeftButton && typeof ask === "function"
                        && !ask(side.nodeKey, side.pin.name ?? "", side.output, point)) {
                    mouse.accepted = false
                    return
                }
                side.handlePressed(mouse.button, mouse.modifiers, point)
            }
            onPositionChanged: mouse => side.handleMoved(handleArea.mapToItem(null, mouse.x, mouse.y))
            onReleased: mouse => side.handleReleased(handleArea.mapToItem(null, mouse.x, mouse.y))
        }

        Loader {
            active: handleArea.containsMouse && side.title !== ""

            sourceComponent: Tooltip {
                readonly property var hint: {
                    const ask = side.describe
                    if (typeof ask !== "function")
                        return ({})
                    const asked = ask(side.nodeKey, side.pin.name ?? "")
                    return asked !== null && asked !== undefined ? asked : ({})
                }

                objectName: "bpPinTip_" + side.nodeKey + "_" + (side.pin.name ?? "")
                parent: handle
                wanted: true
                radius: Theme.radius.md
                body: pinCardFace
            }
        }
    }

    Loader {
        id: editorLoader

        x: handle.x + handle.width + side.gap
        anchors.verticalCenter: parent.verticalCenter
        active: side.hasEditor
        sourceComponent: PinEditor {
            pin: side.pin
            readOnly: side.readOnly
            keyName: side.keyName
            onCommitted: value => side.committed(value)
            onPickRequested: kind => side.pickRequested(kind)
            onChoicesRequested: scene => side.choicesRequested(scene)
            onHintShown: (text, scene) => side.hintShown(text, scene)
            onHintHidden: side.hintHidden()
            onFinished: side.finished()
        }
    }

    Loader {
        id: valueLoader

        x: handle.x + handle.width + side.gap
        anchors.verticalCenter: parent.verticalCenter
        active: side.hasValue

        sourceComponent: Text {
            textFormat: Text.PlainText
            text: side.pin.value ?? ""
            color: Theme.colors.textPrimary
            font.family: Theme.type.monoFamily
            font.pixelSize: Theme.type.micro.size
        }
    }

    Loader {
        x: side.output ? side.width + Theme.space.xs : -width - Theme.space.xs
        anchors.verticalCenter: parent.verticalCenter
        active: side.valueTag !== ""

        sourceComponent: Rectangle {
            objectName: "bpValue_" + side.nodeKey + "_" + (side.pin.name ?? "")
            width: tagText.implicitWidth + 2 * Theme.space.xs + Theme.space.xxs
            height: Theme.size.badge
            radius: Theme.radius.xs
            color: Theme.colors.bpBubble
            border.width: Theme.size.stroke
            border.color: Theme.colors.accentLine

            Text {
                id: tagText

                anchors.centerIn: parent
                textFormat: Text.PlainText
                text: side.valueTag
                color: Theme.colors.textPrimary
                font.family: Theme.type.monoFamily
                font.pixelSize: Theme.type.micro.size
            }
        }
    }
}
