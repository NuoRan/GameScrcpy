pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.App

Item {
    id: draftLayer

    property ProfileEditor editor
    property rect stage
    property rect surface: Qt.rect(0, 0, width, height)
    property bool active: true

    readonly property var draftData: {
        if (editor === null || stage.width <= 0)
            return ({ revision: -1, guesses: -1, drafts: [] })
        return ({ revision: editor.contentRevision,
                  guesses: editor.suggestionRevision,
                  drafts: editor.suggestionMarkers(stage.width, stage.height) })
    }
    readonly property var drafts: draftData.drafts

    objectName: "keymapDraftLayer"
    visible: active && drafts.length > 0

    Repeater {
        model: draftLayer.drafts

        delegate: Item {
            id: draft

            required property var modelData
            property point pressAt
            property point moved
            property bool dragging: false

            readonly property real ring: Math.max(keycap.width + 2 * (Theme.space.xs + Theme.size.focusRing),
                                                  2 * Math.max(modelData.rx, modelData.ry))
            readonly property point center: Qt.point(draftLayer.stage.x + modelData.x + moved.x,
                                                     draftLayer.stage.y + modelData.y + moved.y)
            readonly property bool onSurface: center.x >= draftLayer.surface.x
                                              && center.x <= draftLayer.surface.x + draftLayer.surface.width
                                              && center.y >= draftLayer.surface.y
                                              && center.y <= draftLayer.surface.y + draftLayer.surface.height

            objectName: "keymapDraft"
            x: draftLayer.stage.x + modelData.x + moved.x - ring / 2
            y: draftLayer.stage.y + modelData.y + moved.y - ring / 2
            width: ring
            height: ring

            Shape {
                anchors.fill: parent

                ShapePath {
                    strokeColor: Theme.colors.accent
                    strokeWidth: Theme.size.focusRing
                    strokeStyle: ShapePath.DashLine
                    fillColor: Theme.colors.keyHintRingFill

                    PathAngleArc {
                        centerX: draft.ring / 2
                        centerY: draft.ring / 2
                        radiusX: draft.ring / 2 - Theme.size.focusRing
                        radiusY: draft.ring / 2 - Theme.size.focusRing
                        startAngle: 0
                        sweepAngle: 360
                    }
                }
            }

            KeyHint {
                id: keycap

                anchors.centerIn: parent
                type: draft.modelData.type ?? ""
                frosted: false
                text: draft.modelData.keyText !== "" ? draft.modelData.keyText : "?"
            }

            MouseArea {
                objectName: "keymapDraftHandle"
                anchors.fill: parent
                enabled: draftLayer.active && draft.onSurface
                preventStealing: true
                cursorShape: draft.dragging ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                onPressed: mouse => {
                    draft.pressAt = mapToItem(draftLayer, mouse.x, mouse.y)
                    draft.dragging = false
                }
                onPositionChanged: mouse => {
                    if (!pressed)
                        return
                    const at = mapToItem(draftLayer, mouse.x, mouse.y)
                    draft.dragging = true
                    const moved = Qt.point(at.x - draft.pressAt.x, at.y - draft.pressAt.y)
                    const center = Qt.point(draftLayer.stage.x + draft.modelData.x + moved.x,
                                            draftLayer.stage.y + draft.modelData.y + moved.y)
                    const inside = Qt.point(Math.max(draftLayer.surface.x,
                                                    Math.min(center.x, draftLayer.surface.x
                                                             + draftLayer.surface.width)),
                                            Math.max(draftLayer.surface.y,
                                                     Math.min(center.y, draftLayer.surface.y
                                                              + draftLayer.surface.height)))
                    draft.moved = Qt.point(moved.x + inside.x - center.x, moved.y + inside.y - center.y)
                }
                onReleased: {
                    if (draft.dragging && draft.onSurface)
                        draftLayer.editor.placeSuggestion(draft.modelData.id,
                                                     (draft.modelData.x + draft.moved.x) / draftLayer.stage.width,
                                                     (draft.modelData.y + draft.moved.y) / draftLayer.stage.height)
                    draft.dragging = false
                    draft.moved = Qt.point(0, 0)
                }
                onCanceled: {
                    draft.dragging = false
                    draft.moved = Qt.point(0, 0)
                }
            }

            Rectangle {
                objectName: "keymapDraftCard"
                anchors.top: parent.bottom
                anchors.topMargin: Theme.space.xs
                anchors.horizontalCenter: parent.horizontalCenter
                width: card.implicitWidth + 2 * Theme.space.sm
                height: card.implicitHeight + 2 * Theme.space.xs
                radius: Theme.radius.md
                color: Theme.colors.bgOverlay
                border.width: Theme.size.stroke
                border.color: Theme.colors.strokeDefault
                visible: !draft.dragging

                Column {
                    id: card

                    anchors.centerIn: parent
                    spacing: Theme.space.xs

                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        textFormat: Text.PlainText
                        text: draft.modelData.name !== "" ? draft.modelData.name : draft.modelData.type
                        color: Theme.colors.textPrimary
                        font: Theme.type.cap.font
                    }

                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: Theme.space.xs

                        Button {
                            objectName: "keymapDraftAccept"
                            small: true
                            tone: "primary"
                            iconName: "check"
                            text: qsTr("Accept")
                            onClicked: draftLayer.editor.acceptSuggestion(draft.modelData.id)
                        }

                        Button {
                            objectName: "keymapDraftReject"
                            small: true
                            iconName: "x"
                            text: qsTr("Reject")
                            onClicked: draftLayer.editor.rejectSuggestion(draft.modelData.id)
                        }
                    }
                }
            }
        }
    }
}
