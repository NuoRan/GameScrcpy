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
