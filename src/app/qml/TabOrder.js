function firstStop(item) {
    if (item === null || item === undefined || item.visible === false || item.enabled === false)
        return null
    if (item.activeFocusOnTab === true)
        return item
    const kids = item.children ?? []
    for (let index = 0; index < kids.length; ++index) {
        const found = firstStop(kids[index])
        if (found !== null)
            return found
    }
    return null
}

function lastStop(item) {
    if (item === null || item === undefined || item.visible === false || item.enabled === false)
        return null
    const kids = item.children ?? []
    for (let index = kids.length - 1; index >= 0; --index) {
        const found = lastStop(kids[index])
        if (found !== null)
            return found
    }
    return item.activeFocusOnTab === true ? item : null
}

function link(before, after) {
    if (before !== null)
        before.KeyNavigation.tab = after
    if (after !== null)
        after.KeyNavigation.backtab = before
}

function remember(stops, item) {
    if (item !== null && stops.indexOf(item) < 0)
        stops.push(item)
}

function chain(header, cards, footer, previous) {
    for (const stop of (previous ?? [])) {
        if (stop === null || stop === undefined || stop.KeyNavigation === undefined || stop.KeyNavigation === null)
            continue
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
    const linked = []
    const first = firsts.length > 0 ? firsts[0] : footerFirst
    link(header, first)
    remember(linked, header)
    remember(linked, first)
    for (let at = 0; at < cards.length; ++at) {
        const after = at + 1 < cards.length ? firsts[at + 1] : footerFirst
        link(lasts[at], after)
        remember(linked, lasts[at])
        remember(linked, after)
    }
    return linked
}
