import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme

T.Dialog {
    id: control

    property string acceptText: qsTr("OK")
    property string rejectText: qsTr("Cancel")
    property string alternativeText
    property bool acceptEnabled: true
    property bool danger: false
    property string iconName
    property string iconPath
    property string tone
    property string subtitle

    signal alternativeChosen()

    function activateFocused() {
        if (alternativeButton.activeFocus) {
            control.close()
            control.alternativeChosen()
        } else if (rejectButton.activeFocus) {
            control.reject()
        } else if (control.acceptEnabled) {
            control.accept()
        }
    }

    parent: T.Overlay.overlay
    anchors.centerIn: parent
    implicitWidth: Theme.size.dialogWidth
    modal: true
    focus: true
    closePolicy: T.Popup.CloseOnEscape
    onVisibleChanged: {
        if (control.visible)
            ModalStack.hold(control)
        else
            ModalStack.release(control)
    }
    horizontalPadding: Theme.space.xxl
    topPadding: Theme.space.md
    bottomPadding: 0

    implicitHeight: implicitHeaderHeight + implicitContentHeight + implicitFooterHeight + topPadding + bottomPadding

    header: Item {
        visible: control.title !== ""
        implicitHeight: headRow.implicitHeight + Theme.space.xxl
        Accessible.role: Accessible.Heading
        Accessible.name: control.title

        RowLayout {
            id: headRow

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: Theme.space.xxl
            anchors.rightMargin: Theme.space.xxl
            spacing: Theme.space.md

            Tile {
                visible: control.iconName !== "" || control.iconPath !== ""
                large: true
                iconName: control.iconName
                iconPath: control.iconPath
                tone: control.tone
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.space.xxs

                Text {
                    objectName: "dialogTitle"
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: control.title
                    color: Theme.colors.textPrimary
                    font.pixelSize: Theme.type.subtitle.size
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                Text {
                    objectName: "dialogSubtitle"
                    Layout.fillWidth: true
                    visible: text !== ""
                    textFormat: Text.PlainText
                    text: control.subtitle
                    color: Theme.colors.textTertiary
                    font.pixelSize: Theme.type.caption.size
                    wrapMode: Text.Wrap
                }
            }
        }
    }

    footer: Item {
        implicitHeight: buttons.implicitHeight + 2 * Theme.space.xl

        Keys.onReturnPressed: control.activateFocused()
        Keys.onEnterPressed: control.activateFocused()

        Button {
            id: alternativeButton

            objectName: "alternative"
            anchors.left: parent.left
            anchors.leftMargin: Theme.space.xxl
            anchors.verticalCenter: parent.verticalCenter
            visible: control.alternativeText !== ""
            tone: "ghost"
            text: control.alternativeText
            onClicked: {
                control.close()
                control.alternativeChosen()
            }
        }

        Row {
            id: buttons

            anchors.right: parent.right
            anchors.rightMargin: Theme.space.xxl
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.sm

            Button {
                id: rejectButton

                objectName: "reject"
                focus: control.danger
                visible: control.rejectText !== ""
                text: control.rejectText
                onClicked: control.reject()
            }

            Button {
                objectName: "accept"
                focus: !control.danger
                visible: control.acceptText !== ""
                enabled: control.acceptEnabled
                tone: control.danger ? "danger" : "primary"
                text: control.acceptText
                onClicked: control.accept()
            }
        }
    }

    background: PopupSurface {
        radius: Theme.radius.xxl
    }

    T.Overlay.modal: Rectangle {
        color: Theme.colors.scrim

        Behavior on opacity {
            NumberAnimation {
                duration: Theme.motion.fast
            }
        }
    }

    enter: Transition {
        ParallelAnimation {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.motion.snappy
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
            NumberAnimation {
                property: "scale"
                from: Theme.motion.dialogScale
                to: 1
                duration: Theme.motion.bouncy
                easing.type: Easing.OutBack
                easing.overshoot: Theme.motion.overshoot
            }
        }
    }
    exit: Transition {
        ParallelAnimation {
            NumberAnimation {
                property: "opacity"
                to: 0
                duration: Theme.motion.fast
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.exit
            }
            NumberAnimation {
                property: "scale"
                to: Theme.motion.dialogScale
                duration: Theme.motion.fast
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.exit
            }
        }
    }
}
