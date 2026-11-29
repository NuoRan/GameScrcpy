import QtQuick

QtObject {
    id: document

    property string path: ""
    property string name: "script.ts"
    property bool image: false
    property bool readOnly: false
    property bool draft: false
    property bool script: true
    property bool blueprint: false
    property url source: ""
    property bool dirty: false
    property bool changedOnDisk: false
    property var marks: []
    property bool recorded: false
    property string keyControl: ""
    property real codeLineHeight: 21
    property string body: ""
    property var lineGaps: ({})
    property var blueprintData: ({ count: 0, functionCount: 0, functions: [], places: [], more: 0, name: "" })
    property var bench: null
    property var lineGeometry: []
    property real contentWidth: 600
    property int referenceCalls: 0

    function rebuild() {
        const rows = String(document.body).split("\n")
        const geometry = []
        let top = 4
        for (let index = 0; index < rows.length; ++index) {
            if (index > 0)
                top += Number(document.lineGaps[String(index)] ?? 0)
            geometry.push({ line: index + 1, top: top, height: document.codeLineHeight,
                            baseline: top + document.codeLineHeight * 0.8,
                            width: Math.max(0, rows[index].length * 7) })
            top += document.codeLineHeight
        }
        document.lineGeometry = geometry
        let widest = 0
        for (const row of rows)
            widest = Math.max(widest, row.length * 7)
        document.contentWidth = widest + 8
    }

    onBodyChanged: rebuild()
    onLineGapsChanged: rebuild()
    onCodeLineHeightChanged: rebuild()
    Component.onCompleted: rebuild()

    function attach(textDocument) {
    }

    function blueprintReferences() {
        document.referenceCalls += 1
        return document.blueprintData
    }

    function setLineGaps(gaps) {
        document.lineGaps = gaps
    }

    function lineOf(position) {
        const text = String(document.body)
        const at = Math.max(0, Math.min(Number(position), text.length))
        let line = 1
        for (let index = 0; index < at; ++index) {
            if (text.charCodeAt(index) === 10)
                line += 1
        }
        return line
    }

    function positionOf(line, column) {
        const rows = String(document.body).split("\n")
        const row = Math.max(0, Math.min(Number(line) - 1, rows.length - 1))
        let position = 0
        for (let index = 0; index < row; ++index)
            position += rows[index].length + 1
        return position + Math.max(0, Math.min(Number(column) - 1, rows[row].length))
    }

    function completion(position, asked) {
        return { items: [] }
    }

    function lineBreak(position) {
        return "\n"
    }

    function referenceAt(position) {
        return ({})
    }

    function findReferences(position) {
    }

    function reload() {
    }

    function keepMine() {
    }
}
