import QtQuick

QtObject {
    id: bench

    signal filesChanged()

    property var files: []
    property bool filesCutOff: false
    property string currentPath: ""
    property int dirtyCount: 0
    property var problems: []
    property var references: ({ name: "", count: 0, places: [], more: 0 })
    property bool checking: false
    property string checkNotice: ""
    property int cancelChecks: 0
    property bool hasLogic: true
    property string phone: ""
    property var renameCalls: []
    property var createdFiles: []
    property var deletedFiles: []
    property var notices: []
    property string openFolderProblem: ""
    property string openExternalProblem: ""
    property var revealedFiles: []
    property string revealFileProblem: ""
    property bool recording: false
    property bool canRecord: false
    property string recordWhy: ""
    property string recordElapsed: ""
    property url lastRecording: ""
    property string lastRecordingNote: ""
    property url recordingStill: ""
    property var recordings: null
    property ListModel consoleLines: ListModel {}

    function startRecording() {
        bench.recording = true
        bench.recordElapsed = "00:00"
    }

    function stopRecording() {
        bench.recording = false
        bench.recordElapsed = ""
    }

    function toggleRecording() {
        if (bench.recording)
            bench.stopRecording()
        else
            bench.startRecording()
    }

    function refreshRecordings() {
    }

    function runOnLatestRecording() {
    }

    function newFileMenu() {
        return [
            { id: "code", title: "Code file", detail: "helper.ts", icon: "code-xml", kind: "code", path: "" },
            { id: "file", title: "File", detail: "notes.json", icon: "type", kind: "file", path: "" }
        ]
    }

    function renameFile(path, name) {
        bench.renameCalls = bench.renameCalls.concat([{ path: path, name: name }])
        const slash = path.lastIndexOf("/")
        const folder = slash >= 0 ? path.substring(0, slash + 1) : ""
        const next = []
        for (const entry of bench.files) {
            if (entry.path !== path) {
                next.push(entry)
                continue
            }
            next.push({ path: folder + name, name: name, folder: false, depth: entry.depth, open: true,
                        kind: entry.kind })
        }
        bench.files = next
        if (bench.currentPath === path)
            bench.currentPath = folder + name
        return ""
    }

    function newFile(name, mode) {
        bench.createdFiles = bench.createdFiles.concat([{ name: name, mode: mode }])
        return ""
    }

    function newBlueprintFile(path) {
        return -1
    }

    function deleteFile(path) {
        bench.deletedFiles = bench.deletedFiles.concat([path])
        return ""
    }

    function revealFile(path) {
        bench.revealedFiles = bench.revealedFiles.concat([path])
        return bench.revealFileProblem
    }

    function openFolder() {
        return bench.openFolderProblem
    }

    function openExternal() {
        return bench.openExternalProblem
    }

    function toggleFolder(path) {
    }

    function open(path) {
        bench.currentPath = path
        return 0
    }

    function notify(message, tone) {
        bench.notices = bench.notices.concat([{ message: message, tone: tone }])
    }

    function clearConsole() {
        bench.consoleLines.clear()
    }

    function cancelCheck() {
        bench.cancelChecks += 1
    }
}
