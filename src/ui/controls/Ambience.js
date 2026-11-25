.pragma library

function toLinear(value) {
    return value <= 0.04045 ? value / 12.92 : Math.pow((value + 0.055) / 1.055, 2.4)
}

function toEncoded(value) {
    const clamped = Math.max(0, Math.min(1, value))
    return clamped <= 0.0031308 ? clamped * 12.92 : 1.055 * Math.pow(clamped, 1 / 2.4) - 0.055
}

function luminance(color) {
    return 0.2126 * toLinear(color.r) + 0.7152 * toLinear(color.g) + 0.0722 * toLinear(color.b)
}

function grey(color) {
    return toEncoded(luminance(color))
}

function contrast(first, second) {
    const high = Math.max(first, second)
    const low = Math.min(first, second)
    return (high + 0.05) / (low + 0.05)
}

function surfaceOver(background, layers) {
    let value = background
    for (const layer of layers)
        value = grey(layer) * layer.a + value * (1 - layer.a)
    return value
}

function shadeFloor(brightest, shade, layers, text, target) {
    if (brightest < 0)
        return 0
    const textLuminance = luminance(text)
    const source = toEncoded(brightest)
    if (textLuminance <= luminance(shade))
        return 0
    const ceiling = toEncoded((textLuminance + 0.05) / target - 0.05)
    let keep = 1
    let floor = 0
    for (const layer of layers) {
        floor = grey(layer) * layer.a + floor * (1 - layer.a)
        keep *= 1 - layer.a
    }
    if (keep <= 0)
        return 0
    const room = (ceiling - floor) / keep
    const darkest = grey(shade)
    if (source <= room)
        return 0
    if (source <= darkest)
        return 0
    return Math.max(0, Math.min(1, (source - room) / (source - darkest)))
}
