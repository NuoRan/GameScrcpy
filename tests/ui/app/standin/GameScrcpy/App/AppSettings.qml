pragma Singleton

import QtQuick

QtObject {
    property string saveProblem: ""
    property int retries: 0

    function retrySave() {
        retries += 1
    }
}
