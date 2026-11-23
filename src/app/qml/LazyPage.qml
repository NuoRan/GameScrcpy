import QtQuick

Item {
    id: lazy

    property Component page
    readonly property Item item: loader.item as Item
    readonly property bool ready: loader.item !== null
    property var waiting: []

    signal itemReady(Item item)

    function ensure(): Item {
        loader.active = true
        return loader.item as Item
    }

    function whenReady(callback: var) {
        if (loader.item !== null) {
            callback(loader.item)
            return
        }
        lazy.waiting = lazy.waiting.concat([callback])
        lazy.ensure()
    }

    onVisibleChanged: {
        if (visible)
            lazy.ensure()
    }

    Loader {
        id: loader

        anchors.fill: parent
        active: false
        sourceComponent: lazy.page
        onItemChanged: {
            if (item === null)
                return
            lazy.itemReady(item)
            const waiting = lazy.waiting
            lazy.waiting = []
            for (const callback of waiting) {
                if (callback !== null)
                    callback(item)
            }
        }
    }
}
