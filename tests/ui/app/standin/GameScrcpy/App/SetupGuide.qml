pragma Singleton

import QtQuick

QtObject {
    property var calls: []

    function open(page, vendor, step) {
        calls = calls.concat([{ page: page, vendor: vendor, step: step }])
    }

    function vendorFor(manufacturer) {
        return ""
    }
}
