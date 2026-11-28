.pragma library

const tolerance = 1
const elideNone = 3
const noWrap = 0
const fixedSize = 0

function isText(item) {
    return item.elide !== undefined && item.textFormat !== undefined && item.lineCount !== undefined
        && item.contentWidth !== undefined && typeof item.text === "string"
}

function paints(item) {
    if (!item.visible || item.opacity <= 0 || item.color === undefined || item.border === undefined
            || item.radius === undefined)
        return false
    return item.color.a > 0 || item.border.width > 0
}

function backed(item, via) {
    if (paints(item))
        return true
    for (let index = 0; index < item.children.length; ++index) {
        const child = item.children[index]
        if (child !== via && paints(child) && Math.abs(child.x) <= tolerance && Math.abs(child.y) <= tolerance
                && Math.abs(child.width - item.width) <= tolerance && Math.abs(child.height - item.height) <= tolerance)
            return true
    }
    return false
}

function scrolls(item) {
    return item.parent !== null && item.parent.contentItem === item && item.parent.contentY !== undefined
}

function isBox(item, via) {
    if (item.width <= 0 || item.height <= 0)
        return false
    return item.clip === true || item.availableWidth !== undefined || backed(item, via)
}

function paintedRect(text) {
    const width = text.contentWidth
    const height = text.contentHeight
    const across = text.width - text.leftPadding - text.rightPadding
    const down = text.height - text.topPadding - text.bottomPadding
    const horizontal = text.effectiveHorizontalAlignment
    const vertical = text.verticalAlignment
    const x = text.leftPadding + (horizontal === Qt.AlignRight ? across - width
                                  : horizontal === Qt.AlignHCenter ? (across - width) / 2 : 0)
    const y = text.topPadding + (vertical === Qt.AlignBottom ? down - height
                                 : vertical === Qt.AlignVCenter ? (down - height) / 2 : 0)
    return Qt.rect(x, y, width, height)
}

function inside(rect, item) {
    return rect.x >= -tolerance && rect.y >= -tolerance
        && rect.x + rect.width <= item.width + tolerance && rect.y + rect.height <= item.height + tolerance
}

function meets(rect, item) {
    return rect.x < item.width && rect.y < item.height && rect.x + rect.width > 0 && rect.y + rect.height > 0
}

function describe(item) {
    const parts = []
    for (let at = item; at !== null && parts.length < 7; at = at.parent) {
        const kind = String(at).split("(")[0].replace(/_QMLTYPE_\d+$/, "").replace(/_QML_\d+$/, "")
        parts.unshift(at.objectName !== "" ? kind + "#" + at.objectName : kind)
    }
    return parts.join("/")
}

function check(text, root, found) {
    const rect = paintedRect(text)
    const boxes = []
    let searching = true
    let via = text
    for (let at = text.parent; at !== null; at = at.parent) {
        const mapped = text.mapToItem(at, rect.x, rect.y, rect.width, rect.height)
        if (at.clip === true && !meets(mapped, at))
            return
        if (searching) {
            if (scrolls(at)) {
                searching = false
            } else {
                if (isBox(at, via))
                    boxes.push(at)
                if (at === root)
                    searching = false
            }
        }
        via = at
    }
    const name = "\"" + text.text + "\" " + describe(text)
    if (text.elide === elideNone && text.wrapMode === noWrap && text.fontSizeMode === fixedSize
            && text.implicitWidth > text.width + tolerance)
        found.push(name + ": " + Math.round(text.implicitWidth) + " wide in " + Math.round(text.width) + " without eliding")
    if (text.wrapMode !== noWrap && text.lineCount > 1 && text.lineCount >= Array.from(text.text).length)
        found.push(name + ": one character per line")
    for (const box of boxes) {
        const mapped = text.mapToItem(box, rect.x, rect.y, rect.width, rect.height)
        if (!inside(mapped, box)) {
            found.push(name + ": drawn at " + Math.round(mapped.x) + "," + Math.round(mapped.y) + " "
                       + Math.round(mapped.width) + "x" + Math.round(mapped.height) + " outside "
                       + describe(box) + " " + Math.round(box.width) + "x" + Math.round(box.height))
            return
        }
    }
}

function visit(item, root, found) {
    if (!item.visible || item.opacity <= 0)
        return
    if (isText(item) && item.text !== "")
        check(item, root, found)
    for (let index = 0; index < item.children.length; ++index)
        visit(item.children[index], root, found)
}

function overflows(root) {
    const found = []
    visit(root, root, found)
    return found
}
