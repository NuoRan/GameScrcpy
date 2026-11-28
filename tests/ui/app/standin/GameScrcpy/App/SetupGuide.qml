pragma Singleton

import QtQuick

QtObject {
    property var calls: []
    property var vendors: [{
        id: "switch",
        name: { source: "Switching", comment: "" },
        aboutPath: { source: "Settings > About phone", comment: "" },
        versionLabel: { source: "Build number", comment: "" },
        developerPath: { source: "Settings > Developer options", comment: "" },
        inputSwitch: { source: "USB debugging (Security settings)", comment: "" }
    }, {
        id: "plain",
        name: { source: "Plain", comment: "" },
        aboutPath: { source: "Settings > About phone", comment: "" },
        versionLabel: { source: "Build number", comment: "" },
        developerPath: { source: "Settings > Developer options", comment: "" }
    }]

    function open(page, vendor, step) {
        calls = calls.concat([{ page: page, vendor: vendor, step: step }])
    }

    function vendorFor(manufacturer) {
        return ""
    }
}
