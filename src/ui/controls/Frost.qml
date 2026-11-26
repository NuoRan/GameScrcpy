pragma Singleton

import QtQuick

QtObject {
    id: frost

    property var holders: []

    signal changed()

    function attach(window: var, item: var) {
        if (window === null || window === undefined || item === null || item === undefined)
            return
        const next = frost.holders.filter(holder => holder.window !== window)
        next.push({ window: window, item: item })
        frost.holders = next
        frost.changed()
    }

    function detach(window: var) {
        const next = frost.holders.filter(holder => holder.window !== window)
        if (next.length === frost.holders.length)
            return
        frost.holders = next
        frost.changed()
    }

    function itemFor(window: var): var {
        for (const holder of frost.holders) {
            if (holder.window === window)
                return holder.item
        }
        return null
    }
}
