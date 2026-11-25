import QtQuick

QtObject {
    id: console

    property string serial: "A"
    property string phoneName: "Pixel 8"
    property bool online: true
    property bool running: false
    property bool logging: false
    property bool logPaused: false
    property string logProblem: ""
    readonly property int logCount: logLines.count
    property ListModel logLines: ListModel {}
    property var calls: []
    property var dangerKinds: ({})
    property var entries: []
    property int minimumLevel: 0
    property string filterText: ""

    function run(command) {
        calls = calls.concat([{ call: "run", command: command }])
    }

    function stop() {
        calls = calls.concat([{ call: "stop" }])
    }

    function startLog() {
        calls = calls.concat([{ call: "startLog" }])
        logging = true
    }

    function stopLog() {
        calls = calls.concat([{ call: "stopLog" }])
        logging = false
    }

    function clearLog() {
        calls = calls.concat([{ call: "clearLog" }])
        entries = []
        logLines.clear()
    }

    function setLogLevel(level) {
        calls = calls.concat([{ call: "setLogLevel", level: level }])
        minimumLevel = level
        rebuild()
    }

    function setLogFilter(text) {
        calls = calls.concat([{ call: "setLogFilter", text: text }])
        filterText = text
        rebuild()
    }

    function setLogPaused(paused) {
        calls = calls.concat([{ call: "setLogPaused", paused: paused }])
        logPaused = paused
    }

    function saveLog(url) {
        calls = calls.concat([{ call: "saveLog", url: url.toString() }])
        return true
    }

    function dangerKind(command) {
        return dangerKinds[command] ?? "none"
    }

    function dangerSummary(command) {
        return dangerKinds[command] === undefined ? "" : "It does something that cannot be undone."
    }

    function appendLine(time, level, tag, message) {
        if (logPaused)
            return
        const rank = ({ V: 0, D: 1, I: 2, W: 3, E: 4, F: 5 })[level] ?? 0
        if (rank < minimumLevel)
            return
        const shown = filterText === "" || tag.toLowerCase().indexOf(filterText.toLowerCase()) >= 0
                      || message.toLowerCase().indexOf(filterText.toLowerCase()) >= 0
        if (!shown)
            return
        entries = entries.concat([{ time: time, level: level, tag: tag, message: message }])
        logLines.append({ time: time, level: level, tag: tag, message: message })
    }

    function rebuild() {
        logLines.clear()
        for (const entry of entries)
            logLines.append(entry)
    }

    signal outputAdded(string kind, string text)
}