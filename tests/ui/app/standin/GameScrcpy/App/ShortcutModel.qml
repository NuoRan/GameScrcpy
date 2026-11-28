import QtQml.Models

ListModel {
    property bool device: false
    property bool filtered: false
    property var hits: ({})
    property string query
    property bool assignedOnly: false
}
