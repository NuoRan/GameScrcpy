pragma ComponentBehavior: Bound

import QtQuick
import GameScrcpy.Theme

Item {
    id: frame

    property rect picture
    property rect area: Qt.rect(0, 0, 1, 1)
    property real smallest: 0.05
    readonly property rect shown: Qt.rect(picture.x + area.x * picture.width, picture.y + area.y * picture.height,
                                          area.width * picture.width, area.height * picture.height)

    signal released()

    function place(left: real, top: real, right: real, bottom: real) {
        const x1 = Math.max(0, Math.min(left, 1 - frame.smallest))
        const y1 = Math.max(0, Math.min(top, 1 - frame.smallest))
        const x2 = Math.min(1, Math.max(right, x1 + frame.smallest))
        const y2 = Math.min(1, Math.max(bottom, y1 + frame.smallest))
        frame.area = Qt.rect(x1, y1, x2 - x1, y2 - y1)
    }

    function fractionX(at: real): real {
        return frame.picture.width > 0 ? (at - frame.picture.x) / frame.picture.width : 0
    }

    function fractionY(at: real): real {
        return frame.picture.height > 0 ? (at - frame.picture.y) / frame.picture.height : 0
    }

    Rectangle {
        x: frame.picture.x
        y: frame.picture.y
        width: frame.picture.width
        height: frame.shown.y - frame.picture.y
        color: Theme.glass.keymapDim
    }

    Rectangle {
        x: frame.picture.x
        y: frame.shown.y + frame.shown.height
        width: frame.picture.width
        height: frame.picture.y + frame.picture.height - y
        color: Theme.glass.keymapDim
    }

    Rectangle {
        x: frame.picture.x
        y: frame.shown.y
        width: frame.shown.x - frame.picture.x
        height: frame.shown.height
        color: Theme.glass.keymapDim
    }

    Rectangle {
        x: frame.shown.x + frame.shown.width
        y: frame.shown.y
        width: frame.picture.x + frame.picture.width - x
        height: frame.shown.height
        color: Theme.glass.keymapDim
    }

    Rectangle {
        objectName: "cropBox"
        x: frame.shown.x
        y: frame.shown.y
        width: frame.shown.width
        height: frame.shown.height
        color: "transparent"
        border.width: Theme.size.focusRing
        border.color: Theme.colors.accent

        MouseArea {
            property point grabbed
            property rect started

            anchors.fill: parent
            cursorShape: Qt.SizeAllCursor
            preventStealing: true
            onPressed: mouse => {
                grabbed = mapToItem(frame, mouse.x, mouse.y)
                started = frame.area
            }
            onPositionChanged: mouse => {
                if (!pressed)
                    return
                const at = mapToItem(frame, mouse.x, mouse.y)
                const dx = frame.picture.width > 0 ? (at.x - grabbed.x) / frame.picture.width : 0
                const dy = frame.picture.height > 0 ? (at.y - grabbed.y) / frame.picture.height : 0
                const left = Math.max(0, Math.min(started.x + dx, 1 - started.width))
                const top = Math.max(0, Math.min(started.y + dy, 1 - started.height))
                frame.area = Qt.rect(left, top, started.width, started.height)
            }
            onReleased: frame.released()
        }
    }

    component Handle: Rectangle {
        id: handle

        required property bool atLeft
        required property bool atTop

        x: (handle.atLeft ? frame.shown.x : frame.shown.x + frame.shown.width) - width / 2
        y: (handle.atTop ? frame.shown.y : frame.shown.y + frame.shown.height) - height / 2
        width: Theme.size.cropHandle
        height: width
        radius: Theme.radius.handle
        color: Theme.colors.knob
        border.width: Theme.size.selectRing
        border.color: Theme.colors.accent

        MouseArea {
            anchors.fill: parent
            anchors.margins: -Theme.space.xs
            cursorShape: handle.atLeft === handle.atTop ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
            preventStealing: true
            onPositionChanged: mouse => {
                if (!pressed)
                    return
                const at = mapToItem(frame, mouse.x, mouse.y)
                const x = frame.fractionX(at.x)
                const y = frame.fractionY(at.y)
                const area = frame.area
                frame.place(handle.atLeft ? x : area.x, handle.atTop ? y : area.y,
                            handle.atLeft ? area.x + area.width : x, handle.atTop ? area.y + area.height : y)
            }
            onReleased: frame.released()
        }
    }

    Handle {
        objectName: "cropHandleTopLeft"
        atLeft: true
        atTop: true
    }

    Handle {
        objectName: "cropHandleTopRight"
        atLeft: false
        atTop: true
    }

    Handle {
        objectName: "cropHandleBottomLeft"
        atLeft: true
        atTop: false
    }

    Handle {
        objectName: "cropHandleBottomRight"
        atLeft: false
        atTop: false
    }
}
