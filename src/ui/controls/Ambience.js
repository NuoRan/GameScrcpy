.pragma library

const scenes = new Map()

function hexRgb(h) {
    return [1, 3, 5].map(i => parseInt(h.slice(i, i + 2), 16) / 255)
}

function mulberry32(a) {
    return function () {
        a |= 0; a = a + 0x6D2B79F5 | 0
        let t = Math.imul(a ^ a >>> 15, 1 | a)
        t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t
        return ((t ^ t >>> 14) >>> 0) / 4294967296
    }
}

function scene(theme, style, palette, shade, seed) {
    const key = `${theme}/${style}/${seed}`
    const kept = scenes.get(key)
    if (kept !== undefined)
        return kept
    const rnd = mulberry32(seed)
    const blobs = palette.blobs.map(b => {
        const size = 0.8 + 0.4 * rnd()
        return {
            color: hexRgb(b.color), alpha: b.alpha, rx: b.rx * size, ry: b.ry * size,
            angle: 180 * rnd(), spin: (2 * rnd() - 1) * 4,
            cx: 0.2 + 0.6 * rnd(), cy: 0.2 + 0.6 * rnd(),
            ax: 0.25 + 0.2 * rnd(), ay: 0.25 + 0.2 * rnd(),
            tx: 30 + 40 * rnd(), ty: 30 + 40 * rnd(),
            px: 2 * Math.PI * rnd(), py: 2 * Math.PI * rnd(),
            ar: 0.12 + 0.08 * rnd(), tr: 8 + 6 * rnd(), pr: 2 * Math.PI * rnd(),
            ab: 0.2 + 0.15 * rnd(), tb: 9 + 6 * rnd(), pb: 2 * Math.PI * rnd()
        }
    })
    const made = {
        base: hexRgb(palette.base),
        blobs: blobs,
        shade: shade === null ? null : { color: hexRgb(shade.color), stops: shade.stops }
    }
    scenes.set(key, made)
    return made
}

function blobsAt(scene, t) {
    const w = 2 * Math.PI * t
    return scene.blobs.map(b => {
        const k = 1 + b.ar * Math.sin(w / b.tr + b.pr)
        const th = (b.angle + b.spin * t) * Math.PI / 180
        return {
            x: b.cx + b.ax * Math.sin(w / b.tx + b.px),
            y: b.cy + b.ay * Math.sin(w / b.ty + b.py),
            rx: b.rx * k, ry: b.ry * k,
            cos: Math.cos(th), sin: Math.sin(th),
            a: b.alpha * (1 - b.ab * (0.5 - 0.5 * Math.sin(w / b.tb + b.pb))),
            c: b.color
        }
    })
}

function shadeAt(stops, y) {
    for (let k = 1; k < stops.length; k++) {
        if (y <= stops[k][0] || k === stops.length - 1) {
            const f = Math.min(1, Math.max(0, (y - stops[k - 1][0]) / (stops[k][0] - stops[k - 1][0])))
            return stops[k - 1][1] + (stops[k][1] - stops[k - 1][1]) * f
        }
    }
    return 0
}

function colorAt(scene, blobs, x, y, aspect) {
    const s = scene.shade !== null ? shadeAt(scene.shade.stops, y) : 0
    const X = x * aspect
    let r = scene.base[0], g = scene.base[1], b = scene.base[2]
    for (const o of blobs) {
        const dx = X - o.x * aspect, dy = y - o.y
        const u = (dx * o.cos + dy * o.sin) / o.rx, v = (-dx * o.sin + dy * o.cos) / o.ry
        const a = o.a * Math.exp(-(u * u + v * v))
        r += (o.c[0] - r) * a; g += (o.c[1] - g) * a; b += (o.c[2] - b) * a
    }
    if (scene.shade !== null) {
        const tone = scene.shade.color
        r += (tone[0] - r) * s; g += (tone[1] - g) * s; b += (tone[2] - b) * s
    }
    return [r, g, b]
}
