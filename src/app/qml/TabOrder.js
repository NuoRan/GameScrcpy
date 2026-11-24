function stopsIn(item, found) {
    if (item === null || item === undefined || item.visible === false || item.enabled === false)
        return found
    if (item.activeFocusOnTab === true)
        found.push(item)
    const kids = item.children ?? []
    for (let index = 0; index < kids.length; ++index)
        stopsIn(kids[index], found)
    return found
}

function firstStop(item) {
    const all = stopsIn(item, [])
    return all.length > 0 ? all[0] : null
}

function lastStop(item) {
    const all = stopsIn(item, [])
    return all.length > 0 ? all[all.length - 1] : null
}

function link(before, after) {
    if (before !== null)
        before.KeyNavigation.tab = after
    if (after !== null)
        after.KeyNavigation.backtab = before
}

function chain(header, cards, footer) {
    const stops = []
    for (const card of cards)
        stopsIn(card, stops)
    if (footer !== null)
        stopsIn(footer, stops)
    for (const stop of stops) {
        stop.KeyNavigation.tab = null
        stop.KeyNavigation.backtab = null
    }
    const firsts = []
    const lasts = []
    for (const card of cards) {
        firsts.push(firstStop(card))
        lasts.push(lastStop(card))
    }
    const footerFirst = footer !== null ? firstStop(footer) : null
    link(header, firsts.length > 0 ? firsts[0] : footerFirst)
    for (let at = 0; at < cards.length; ++at)
        link(lasts[at], at + 1 < cards.length ? firsts[at + 1] : footerFirst)
}
