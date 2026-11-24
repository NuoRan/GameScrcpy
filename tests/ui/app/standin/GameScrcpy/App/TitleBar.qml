import QtQuick

Item {
    id: bar

    property var window: null
    readonly property Item minimizeButton: minimize
    readonly property Item maximizeButton: maximize
    readonly property Item closeButton: close

    implicitHeight: 40

    Item {
        id: minimize

        objectName: "standinMinimize"
        width: 1
        height: 1
    }

    Item {
        id: maximize

        objectName: "standinMaximize"
        width: 1
        height: 1
    }

    Item {
        id: close

        objectName: "standinClose"
        width: 1
        height: 1
    }
}
