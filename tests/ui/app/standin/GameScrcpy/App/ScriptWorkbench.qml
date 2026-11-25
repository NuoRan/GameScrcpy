import QtQuick

QtObject {
    id: bench

    property var files: []
    property string currentPath: ""
    property int dirtyCount: 0
    property var problems: []
    property var references: ({ name: "", count: 0, places: [], more: 0 })
    property bool checking: false
    property string checkNotice: ""
    property int cancelChecks: 0
    property bool hasLogic: true
    property string phone: ""
    property var migration: ({ needed: false, done: false, partial: false, notice: false, backup: "", problem: "",
                               written: [], removed: [], skipped: [], problems: [] })
    property var folderEntries: []
    property var keymapItems: []
    property int locateCalls: 0
    property var restoredFiles: []
    property int libraryFiles: 0
    property var migrationUndone: 0
    property var renameCalls: []
    property var createdFiles: []
    property var deletedFiles: []
    property var notices: []
    property ListModel consoleLines: ListModel {}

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
    }

    function openExternal() {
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

    function folderFiles() {
        return bench.folderEntries
    }

    function openKeyFile(control) {
        bench.currentPath = "按键/" + control + ".gsbp"
        return 0
    }

    function newLibraryFile() {
        bench.libraryFiles += 1
        return -1
    }

    function locateKeyInKeymap() {
        bench.locateCalls += 1
    }

    function keymapHints() {
        return bench.keymapItems
    }

    function restoreKeyDefault(path) {
        bench.restoredFiles = bench.restoredFiles.concat([path])
        return true
    }

    function migrate() {
        return bench.migration
    }

    function undoMigration() {
        bench.migrationUndone += 1
        return bench.migration
    }

    function dismissMigrationNotice() {
        bench.migration = Object.assign({}, bench.migration, { notice: false })
    }
}
