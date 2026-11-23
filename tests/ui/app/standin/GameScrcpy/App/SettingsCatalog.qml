pragma Singleton

import QtQuick

QtObject {
    property bool searching: false
    property string query: ""
    property string device: ""
    property var hits: ({})
    property var entries: ({})
    property var extensionGroups: []
    property bool scoped: false
}
