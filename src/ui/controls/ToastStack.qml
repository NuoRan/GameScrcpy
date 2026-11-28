pragma Singleton

import QtQuick
import GameScrcpy.Theme

QtObject {
    id: stack

    property var shown: []

    function show(toast: var) {
        if (stack.shown.includes(toast))
            return
        const next = stack.shown.slice()
        next.push(toast)
        stack.shown = next
    }

    function hide(toast: var) {
        const next = stack.shown.filter(other => other !== toast)
        if (next.length !== stack.shown.length)
            stack.shown = next
    }

    function below(toast: var): real {
        let room = 0
        for (const other of stack.shown) {
            if (other === toast)
                break
            if (other.parent === toast.parent)
                room += other.height + Theme.space.sm
        }
        return room
    }
}
