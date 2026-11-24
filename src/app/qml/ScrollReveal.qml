import QtQuick

QtObject {
    id: reveal

    property Flickable view: null
    property Item target: null
    property real margin: 0

    signal finished(bool reached)

    function request(item: Item) {
        reveal.target = item
        reveal.tryScroll()
    }

    function cancel() {
        if (reveal.target === null)
            return
        reveal.target = null
        reveal.finished(false)
    }

    function placed(item: Item): bool {
        if (item.x !== 0 || item.y !== 0 || item.parent === null)
            return true
        for (const sibling of item.parent.children) {
            if (sibling === item)
                return true
            if (sibling.visible && sibling.width > 0 && sibling.height > 0)
                return false
        }
        return true
    }

    function laidOut(item: Item): bool {
        if (!reveal.placed(item))
            return false
        const spot = item.mapToItem(reveal.view.contentItem, 0, 0)
        return reveal.view.contentHeight <= reveal.view.height
               || reveal.view.contentHeight >= spot.y + item.height
    }

    function tryScroll() {
        const item = reveal.target
        if (item === null || reveal.view === null)
            return
        if (!item.visible) {
            reveal.target = null
            reveal.finished(false)
            return
        }
        if (item.height <= 0 || !reveal.laidOut(item))
            return
        const spot = item.mapToItem(reveal.view.contentItem, 0, 0)
        const room = Math.max(0, reveal.view.contentHeight - reveal.view.height)
        reveal.target = null
        reveal.view.contentY = Math.max(0, Math.min(spot.y - reveal.margin, room))
        reveal.finished(true)
    }

    onViewChanged: reveal.tryScroll()

    readonly property Connections targetWatch: Connections {
        target: reveal.target

        function onXChanged() {
            reveal.tryScroll()
        }

        function onYChanged() {
            reveal.tryScroll()
        }

        function onHeightChanged() {
            reveal.tryScroll()
        }

        function onVisibleChanged() {
            reveal.tryScroll()
        }
    }

    readonly property Connections viewWatch: Connections {
        target: reveal.view

        function onContentHeightChanged() {
            reveal.tryScroll()
        }

        function onHeightChanged() {
            reveal.tryScroll()
        }
    }
}
