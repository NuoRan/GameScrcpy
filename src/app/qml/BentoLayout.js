.pragma library

function arrange(count, columns, cell, gap, featuring, heights, minimum) {
    const spots = []
    const taken = []
    const occupy = (row, column) => {
        while (taken.length <= row)
            taken.push(new Array(columns).fill(false))
        taken[row][column] = true
    }
    const free = (row, column) => row >= taken.length || !taken[row][column]
    let start = 0
    if (featuring && count > 0) {
        const span = count === 1 ? columns : Math.min(2, columns)
        const rows = columns >= 3 && span < columns && count - 1 >= columns - span ? 2 : 1
        for (let row = 0; row < rows; ++row)
            for (let column = 0; column < span; ++column)
                occupy(row, column)
        spots.push({ row: 0, column: 0, span: span, rows: rows })
        start = 1
    }
    let row = 0
    let column = 0
    for (let index = start; index < count; ++index) {
        while (!free(row, column)) {
            ++column
            if (column >= columns) {
                column = 0
                ++row
            }
        }
        occupy(row, column)
        spots.push({ row: row, column: column, span: 1, rows: 1 })
    }
    const lines = taken.length
    const tall = new Array(lines).fill(minimum)
    for (let index = 0; index < spots.length; ++index) {
        if (spots[index].rows === 1)
            tall[spots[index].row] = Math.max(tall[spots[index].row], heights[index] ?? 0)
    }
    for (let index = 0; index < spots.length; ++index) {
        const spot = spots[index]
        if (spot.rows === 1)
            continue
        let covered = (spot.rows - 1) * gap
        for (let line = spot.row; line < spot.row + spot.rows; ++line)
            covered += tall[line]
        const missing = (heights[index] ?? 0) - covered
        if (missing > 0)
            tall[spot.row + spot.rows - 1] += missing
    }
    const tops = []
    let y = 0
    for (let line = 0; line < lines; ++line) {
        tops.push(y)
        y += tall[line] + gap
    }
    return {
        height: lines > 0 ? y - gap : 0,
        places: spots.map(spot => {
            let h = (spot.rows - 1) * gap
            for (let line = spot.row; line < spot.row + spot.rows; ++line)
                h += tall[line]
            return {
                x: spot.column * (cell + gap),
                y: tops[spot.row],
                width: spot.span * cell + (spot.span - 1) * gap,
                height: h
            }
        })
    }
}
