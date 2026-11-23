import QtQuick

Item {
    property var menu
    property string format
    property var before
    property bool shown: false

    signal picked(var converter)
}
