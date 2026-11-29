pragma Singleton

import QtQuick

QtObject {
    id: files

    property string serial: ""
    property string phoneName: ""
    property string storageText: ""
    property bool online: false
    property bool loading: false
    property bool busy: false
    property string folder: ""
    property var crumbs: []
    property var places: []
    property string problem: ""
    property string problemDetail: ""
    property int selectedCount: 0
    property bool selectionHasFolders: false
    property string selectedName: ""
    property int transferCount: 0
    property int activeTransfers: 0
    property int dragPhase: 0
    property double dragDone: 0
    property double dragTotal: 0
    property int dragCount: 0
    property var dragUrls: []
    property url downloadsFolder: ""
    property ListModel entries: ListModel {}
    property ListModel transfers: ListModel {}

    signal notice(string text, string tone)

    function sizeText(bytes: real): string {
        if (bytes < 1024)
            return Math.round(bytes) + " B"
        if (bytes < 1024 * 1024)
            return (bytes / 1024).toFixed(1) + " KB"
        if (bytes < 1024 * 1024 * 1024)
            return (bytes / (1024 * 1024)).toFixed(1) + " MB"
        return (bytes / (1024 * 1024 * 1024)).toFixed(1) + " GB"
    }

    function open(serial: string) {
        files.serial = serial
    }

    function close() {
        files.serial = ""
    }

    function openFolder(path: string) {
        files.folder = path
    }

    function enter(row: int) {
    }

    function up() {
    }

    function refresh() {
    }

    function select(row: int, modifiers: int) {
    }

    function selectAll() {
    }

    function clearSelection() {
        files.selectedCount = 0
        files.selectionHasFolders = false
        files.selectedName = ""
    }

    function isSelected(row: int): bool {
        return false
    }

    function nameProblem(name: string, current: string): string {
        return ""
    }

    function makeFolder(name: string): bool {
        return false
    }

    function rename(from: string, to: string): bool {
        return false
    }

    function removeSelected(): bool {
        return false
    }

    function upload(urls: var): int {
        return 0
    }

    function downloadSelected(folder: url): int {
        return 0
    }

    function prepareDrag(): string {
        return ""
    }

    function cancelDrag() {
    }

    function finishDrag() {
    }

    function cancelTransfer(id: real) {
    }

    function clearTransfers() {
    }
}
