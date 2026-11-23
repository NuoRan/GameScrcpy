import QtQuick
import QtQuick.Dialogs
import GameScrcpy.App

FileDialog {
    id: picker

    title: qsTr("Choose a recording")
    fileMode: FileDialog.OpenFile
    nameFilters: [qsTr("Recordings (*.media session.json)")]

    signal recordingChosen(url file)

    function ask(folder: url) {
        if (folder.toString() !== "")
            currentFolder = folder
        DialogFolders.open(picker, "recordings")
    }

    onAccepted: {
        DialogFolders.remember(picker, "recordings")
        picker.recordingChosen(picker.selectedFile)
    }
}
