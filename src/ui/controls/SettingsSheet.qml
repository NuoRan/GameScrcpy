import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import GameScrcpy.Theme

Dialog {
    id: sheet

    default property alias body: column.data

    readonly property real bodyLimit: Math.max(Theme.size.settingRow,
                                               (parent ? parent.height : Theme.size.sheetWidth)
                                               - implicitHeaderHeight - implicitFooterHeight
                                               - topPadding - bottomPadding - 2 * Theme.space.xxl)

    implicitWidth: Theme.size.sheetWidth
    acceptText: qsTr("Done")
    rejectText: ""
    alternativeCloses: false
    alternativeIcon: "reset"
    horizontalPadding: 0
    topPadding: Theme.space.md - Theme.space.xxs

    contentItem: Flickable {
        id: scroller

        implicitWidth: column.implicitWidth
        implicitHeight: Math.min(column.implicitHeight, sheet.bodyLimit)
        contentWidth: width
        contentHeight: column.implicitHeight
        clip: true
        interactive: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds

        T.ScrollBar.vertical: ScrollBar {}

        ColumnLayout {
            id: column

            width: scroller.width
            spacing: 0
        }
    }
}
