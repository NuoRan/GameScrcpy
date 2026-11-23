import QtQuick

Item {
    id: lazy

    property Component page
    readonly property Item item: loader.item as Item
    readonly property bool ready: loader.item !== null
    property var waiting: null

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
        lazy.waiting = callback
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
            const callback = lazy.waiting
            lazy.waiting = null
            if (callback !== null)
                callback(item)
        }
    }
}
