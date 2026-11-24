pragma Singleton

import QtQuick

QtObject {
    id: stack

    property var holders: []

    readonly property int openCount: stack.holders.length
    readonly property bool anyOpen: stack.holders.length > 0

    signal layersChanged()

    function windowOf(layer: var): var {
        const parent = layer !== null && layer !== undefined ? layer.parent : null
        return parent !== null && parent !== undefined ? parent.Window.window : null
    }

    function anyOpenIn(window: var): bool {
        for (const holder of stack.holders) {
            if (holder.window === window)
                return true
        }
        return false
    }

    function openCountIn(window: var): int {
        let count = 0
        for (const holder of stack.holders) {
            if (holder.window === window)
                ++count
        }
        return count
    }

    function hold(layer: var) {
        if (layer === null || layer === undefined)
            return
        for (const holder of stack.holders) {
            if (holder.layer === layer)
                return
        }
        const next = stack.holders.slice()
        next.push({ layer: layer, window: stack.windowOf(layer) })
        stack.holders = next
        stack.layersChanged()
    }

    function release(layer: var) {
        if (layer === null || layer === undefined)
            return
        const next = stack.holders.filter(holder => holder.layer !== layer)
        if (next.length === stack.holders.length)
            return
        stack.holders = next
        stack.layersChanged()
    }
}
