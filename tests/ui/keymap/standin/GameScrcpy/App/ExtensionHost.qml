pragma Singleton

import QtQuick

QtObject {
    property var nativeBehaviors: []
    property var nativeAttachments: []
    property var addOns: ({})
    property int addOnsRevision: 0
    property int nativeRevision: 0
}
