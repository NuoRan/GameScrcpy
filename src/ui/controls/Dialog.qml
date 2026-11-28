import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme

T.Dialog {
    id: control

    property string acceptText: qsTr("OK")
    property string acceptIcon
    property string rejectText: qsTr("Cancel")
    property string alternativeText
    property string alternativeIcon
    property bool alternativeCloses: true
    property bool alternativeBeside: false
    property bool acceptCloses: true
    property bool acceptEnabled: true
    property bool danger: false
    property bool closable: true
    property string iconName
    property string iconPath
    property string tone
    property string subtitle
    property string subtitleInfo
    property string footNote
    readonly property bool hasFooter: acceptText !== "" || rejectText !== "" || alternativeText !== ""

    signal alternativeChosen()
    signal acceptWanted()

    function confirm() {
        if (!control.acceptEnabled)
            return
        if (control.acceptCloses)
            control.accept()
        else
            control.acceptWanted()
    }

    function activateFocused() {
        if (alternativeButton.activeFocus) {
            if (control.alternativeCloses)
                control.close()
            control.alternativeChosen()
        } else if (rejectButton.activeFocus) {
            control.reject()
        } else {
            control.confirm()
        }
    }

    parent: T.Overlay.overlay
    anchors.centerIn: parent
    implicitWidth: Theme.size.dialogWidth
    modal: true
    focus: true
    closePolicy: T.Popup.CloseOnEscape
    onAboutToShow: {
        if (control.danger && rejectButton.visible)
            rejectButton.focus = true
    }
    onVisibleChanged: {
        if (control.visible)
            ModalStack.hold(control)
        else
            ModalStack.release(control)
    }
    horizontalPadding: Theme.size.dialogPadding
    topPadding: Theme.size.dialogBodyTop
    bottomPadding: control.hasFooter ? Theme.size.dialogBodyBottom : Theme.size.dialogFootBottom

    implicitHeight: implicitHeaderHeight + implicitContentHeight + implicitFooterHeight + topPadding + bottomPadding

    header: Item {
        visible: control.title !== ""
        implicitHeight: headRow.implicitHeight + Theme.size.dialogHeadTop + Theme.size.dialogHeadBottom
        Accessible.role: Accessible.Heading
        Accessible.name: control.title

        RowLayout {
            id: headRow

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.topMargin: Theme.size.dialogHeadTop
            anchors.leftMargin: Theme.size.dialogPadding
            anchors.rightMargin: Theme.size.dialogPadding
            spacing: Theme.space.md

            Tile {
                visible: control.iconName !== "" || control.iconPath !== ""
                large: true
                iconName: control.iconName
                iconPath: control.iconPath
                tone: control.tone !== "" ? control.tone : "slate"
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.space.xxs

                Text {
                    objectName: "dialogTitle"
                    Layout.fillWidth: true
                    topPadding: Theme.type.dialogTitle.above
                    bottomPadding: Theme.type.dialogTitle.below
                    textFormat: Text.PlainText
                    text: control.title
                    color: Theme.colors.textPrimary
                    font: Theme.type.dialogTitle.font
                    lineHeightMode: Text.FixedHeight
                    lineHeight: Theme.type.dialogTitle.lineHeight
                    elide: Text.ElideRight
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: control.subtitle !== ""
                    spacing: Theme.space.xs

                    Text {
                        objectName: "dialogSubtitle"
                        Layout.fillWidth: !subtitleInfo.visible
                        Layout.maximumWidth: subtitleInfo.visible ? implicitWidth : -1
                        topPadding: Theme.type.smallLine.above
                        bottomPadding: Theme.type.smallLine.below
                        textFormat: Text.PlainText
                        text: control.subtitle
                        color: Theme.colors.textTertiary
                        font: Theme.type.smallLine.font
                        lineHeightMode: Text.FixedHeight
                        lineHeight: Theme.type.smallLine.lineHeight
                        wrapMode: Text.Wrap
                        Accessible.role: Accessible.StaticText
                        Accessible.name: control.subtitle
                    }

                    InfoButton {
                        id: subtitleInfo

                        visible: control.subtitleInfo !== ""
                        title: control.subtitle
                        info: control.subtitleInfo
                    }

                    Item {
                        Layout.fillWidth: subtitleInfo.visible
                    }
                }
            }

            Button {
                objectName: "dialogClose"
                Layout.alignment: Qt.AlignVCenter
                visible: control.closable
                tone: "ghost"
                small: true
                iconName: "x"
                description: qsTr("Close")
                focusPolicy: Qt.NoFocus
                onClicked: control.reject()
            }
        }
    }

    footer: Item {
        visible: control.hasFooter
        implicitHeight: control.hasFooter ? Theme.size.buttonSmall + Theme.size.dialogFootTop + Theme.size.dialogFootBottom : 0

        Keys.onReturnPressed: control.activateFocused()
        Keys.onEnterPressed: control.activateFocused()

        Button {
            id: alternativeButton

            objectName: "alternative"
            anchors.left: control.alternativeBeside ? undefined : parent.left
            anchors.leftMargin: Theme.size.dialogPadding
            anchors.right: control.alternativeBeside ? buttons.left : undefined
            anchors.rightMargin: Theme.space.sm
            anchors.top: parent.top
            anchors.topMargin: Theme.size.dialogFootTop
            visible: control.alternativeText !== ""
            tone: control.alternativeBeside ? "secondary" : "ghost"
            small: true
            iconName: control.alternativeIcon
            text: control.alternativeText
            onClicked: {
                if (control.alternativeCloses)
                    control.close()
                control.alternativeChosen()
            }
        }

        Text {
            objectName: "footNote"
            readonly property bool besideAlternative: alternativeButton.visible && !control.alternativeBeside

            anchors.left: besideAlternative ? alternativeButton.right : parent.left
            anchors.leftMargin: besideAlternative ? Theme.space.xs + Theme.space.xxs : Theme.size.dialogPadding
            anchors.verticalCenter: buttons.verticalCenter
            visible: control.footNote !== ""
            textFormat: Text.PlainText
            text: control.footNote
            color: Theme.colors.textTertiary
            font: Theme.type.cap.figures
            Accessible.role: Accessible.StaticText
            Accessible.name: text
        }

        Row {
            id: buttons

            anchors.right: parent.right
            anchors.rightMargin: Theme.size.dialogPadding
            anchors.top: parent.top
            anchors.topMargin: Theme.size.dialogFootTop
            spacing: Theme.space.sm

            Button {
                id: rejectButton

                objectName: "reject"
                focus: control.danger
                visible: control.rejectText !== ""
                small: true
                text: control.rejectText
                onClicked: control.reject()
            }

            Button {
                objectName: "accept"
                focus: !control.danger
                visible: control.acceptText !== ""
                enabled: control.acceptEnabled
                small: true
                tone: "primary"
                danger: control.danger
                iconName: control.acceptIcon
                text: control.acceptText
                onClicked: control.confirm()
            }
        }
    }

    background: PopupSurface {
        radius: Theme.radius.xxl
        blur: Theme.glass.dialogBlur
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
            }
            NumberAnimation {
                property: "scale"
                from: Theme.motion.dialogScale
                to: 1
                duration: Theme.motion.bouncy
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.spring
            }
        }
    }
    exit: Transition {
        ParallelAnimation {
            NumberAnimation {
                property: "opacity"
                to: 0
                duration: Theme.motion.base
            }
            NumberAnimation {
                property: "scale"
                to: Theme.motion.dialogScale
                duration: Theme.motion.base
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.motion.standard
            }
        }
    }
}
