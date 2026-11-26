import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme

T.MenuSeparator {
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: implicitContentHeight + topPadding + bottomPadding
    height: visible || parent === null || !parent.visible ? implicitHeight : 0
    horizontalPadding: Theme.space.sm
    verticalPadding: Theme.space.xs + Theme.size.stroke

    contentItem: Rectangle {
        implicitHeight: Theme.size.stroke
        color: Theme.glass.divider
    }
}
