.pragma library

function round(value) {
    return Math.round(value * 1000) / 1000
}

function at(x, y, rx, ry, degrees) {
    const angle = degrees * Math.PI / 180
    return [x + rx * Math.cos(angle), y + ry * Math.sin(angle)]
}

function pair(point) {
    return round(point[0]) + " " + round(point[1])
}

function polyline(points, closed) {
    if (points.length === 0)
        return ""
    return points.map((point, index) => (index === 0 ? "M" : " L") + pair(point)).join("") + (closed ? "Z" : "")
}

function chevron(tip, degrees, size, open) {
    return polyline([at(tip[0], tip[1], size, size, degrees + open), tip,
                     at(tip[0], tip[1], size, size, degrees - open)], false)
}

function ellipse(x, y, rx, ry) {
    const left = pair([x - rx, y])
    const right = pair([x + rx, y])
    const radii = round(rx) + " " + round(ry)
    return "M" + left + " A" + radii + " 0 1 1 " + right + " A" + radii + " 0 1 1 " + left + "Z"
}

function circle(x, y, radius) {
    return ellipse(x, y, radius, radius)
}

function arc(x, y, radius, from, to) {
    const large = Math.abs(to - from) > 180 ? 1 : 0
    const sweep = to > from ? 1 : 0
    return "M" + pair(at(x, y, radius, radius, from)) + " A" + round(radius) + " " + round(radius) + " 0 " + large + " "
           + sweep + " " + pair(at(x, y, radius, radius, to))
}

function sector(innerX, innerY, outerX, outerY, from, to) {
    const large = Math.abs(to - from) > 180 ? 1 : 0
    return "M" + pair(at(0, 0, outerX, outerY, from)) + " A" + round(outerX) + " " + round(outerY) + " 0 " + large
           + " 1 " + pair(at(0, 0, outerX, outerY, to)) + " L" + pair(at(0, 0, innerX, innerY, to)) + " A"
           + round(innerX) + " " + round(innerY) + " 0 " + large + " 0 " + pair(at(0, 0, innerX, innerY, from)) + "Z"
}

function capsule(halfWidth, halfHeight) {
    return capsuleRun(halfWidth, halfHeight, 1) + "Z"
}

function capsuleRun(halfWidth, halfHeight, fraction) {
    const radius = halfHeight
    const straight = Math.max(0, halfWidth - halfHeight)
    const turn = Math.PI * radius
    const total = 4 * straight + 2 * turn
    let left = Math.max(0, Math.min(1, fraction)) * total
    let d = "M0 " + round(-radius)
    const line = (length, toX, toY, fromX) => {
        const step = Math.min(left, length)
        left -= step
        if (step <= 0)
            return
        const share = length > 0 ? step / length : 0
        d += " L" + pair([fromX + (toX - fromX) * share, toY])
    }
    const bend = (centerX, from) => {
        const step = Math.min(left, turn)
        left -= step
        if (step <= 0)
            return
        const to = from + 180 * step / turn
        d += " A" + round(radius) + " " + round(radius) + " 0 0 1 " + pair(at(centerX, 0, radius, radius, to))
    }
    line(straight, straight, -radius, 0)
    bend(straight, -90)
    line(2 * straight, -straight, radius, straight)
    bend(-straight, 90)
    line(straight, 0, -radius, -straight)
    return d
}

function eye(halfWidth, lift) {
    const width = round(halfWidth)
    return "M" + -width + " 0 Q0 " + round(-lift) + " " + width + " 0 Q0 " + round(lift) + " " + -width + " 0Z"
}

function hexagon(halfWidth, radius) {
    const slant = radius / 2
    const half = radius * Math.sqrt(3) / 2
    return polyline([[halfWidth, 0], [halfWidth - slant, half], [slant - halfWidth, half], [-halfWidth, 0],
                     [slant - halfWidth, -half], [halfWidth - slant, -half]], true)
}

function mouseButton(halfWidth, halfHeight, corner, split, side) {
    return "M0 " + round(-halfHeight) + " A" + round(corner) + " " + round(corner) + " 0 0 " + (side > 0 ? 1 : 0) + " "
           + pair([side * halfWidth, corner - halfHeight]) + " V" + round(split - halfHeight) + " H0Z"
}

function extent(points) {
    if (points.length === 0)
        return Qt.rect(0, 0, 0, 0)
    const xs = points.map(point => point[0])
    const ys = points.map(point => point[1])
    const left = Math.min(...xs)
    const top = Math.min(...ys)
    return Qt.rect(left, top, Math.max(...xs) - left, Math.max(...ys) - top)
}

function union(rects) {
    const shown = rects.filter(rect => rect.width > 0 || rect.height > 0)
    if (shown.length === 0)
        return Qt.rect(0, 0, 0, 0)
    const left = Math.min(...shown.map(rect => rect.x))
    const top = Math.min(...shown.map(rect => rect.y))
    const right = Math.max(...shown.map(rect => rect.x + rect.width))
    const bottom = Math.max(...shown.map(rect => rect.y + rect.height))
    return Qt.rect(left, top, right - left, bottom - top)
}

function grown(rect, by) {
    return Qt.rect(rect.x - by, rect.y - by, rect.width + 2 * by, rect.height + 2 * by)
}

function around(item, by) {
    return Qt.rect(item.x - by, item.y - by, item.width + 2 * by, item.height + 2 * by)
}

function oval(rx, ry) {
    return Qt.rect(-rx, -ry, 2 * rx, 2 * ry)
}
