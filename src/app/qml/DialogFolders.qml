pragma Singleton

import QtQuick
import GameScrcpy.App

QtObject {
    function apply(dialog: var, purpose: string) {
        const saved = AppSettings.dialogFolder(purpose)
        if (saved.toString() !== "")
            dialog.currentFolder = saved
    }

    function open(dialog: var, purpose: string) {
        apply(dialog, purpose)
        dialog.open()
    }

    function remember(dialog: var, purpose: string) {
        AppSettings.rememberDialogFolder(purpose, dialog.currentFolder)
    }
}
