import QtQuick

Item {
    property var menu
    property string format
    property var before
    property bool shown: false
    property bool usable: true

    signal picked(var converter)
}
