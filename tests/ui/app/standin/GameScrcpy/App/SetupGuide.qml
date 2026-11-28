pragma Singleton

import QtQuick

QtObject {
    property var calls: []
    property var vendors: [{
        id: "switch",
        name: { source: "Switching" },
        aboutPath: { source: "Settings > About phone" },
        versionLabel: { source: "Build number" },
        developerPath: { source: "Settings > Developer options" },
        inputSwitch: { source: "USB debugging (Security settings)" }
    }, {
        id: "plain",
        name: { source: "Plain" },
        aboutPath: { source: "Settings > About phone" },
        versionLabel: { source: "Build number" },
        developerPath: { source: "Settings > Developer options" }
    }]

    function open(page, vendor, step) {
        calls = calls.concat([{ page: page, vendor: vendor, step: step }])
    }

    function vendorFor(manufacturer) {
        return ""
    }
}
