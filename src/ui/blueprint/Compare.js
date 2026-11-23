.pragma library

function same(a, b): bool {
    const left = a ?? ({})
    const right = b ?? ({})
    const keys = Object.keys(left)
    if (keys.length !== Object.keys(right).length)
        return false
    for (const key of keys) {
        const one = left[key]
        const other = right[key]
        if (one === other)
            continue
        if (one === null || other === null || typeof one !== typeof other)
            return false
        if (typeof one === "object") {
            if (!same(one, other))
                return false
            continue
        }
        return false
    }
    return true
}