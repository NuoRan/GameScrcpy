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

    function laidOut(item: Item): bool {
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
