import QtQuick
import GameScrcpy.App

Window {
    id: menu

    property bool armed: false

    function popup() {
        panel.reset(DeviceManager.trayEntries())
        const place = DeviceManager.placeTrayMenu(menu, Qt.size(panel.cardWidth, panel.cardHeight), panel.lane)
        if (place.x === undefined)
            return
        panel.submenuLeft = place.submenuLeft
        menu.x = place.x - panel.inset - (place.submenuLeft ? panel.lane : 0)
        menu.y = place.y - panel.inset
        menu.armed = false
        DeviceManager.presentTrayMenu(menu)
        if (menu.active)
            menu.armed = true
        panel.forceActiveFocus()
    }

    function dismiss() {
        menu.armed = false
        panel.closeSubmenu()
        menu.visible = false
    }

    width: panel.implicitWidth
    height: panel.implicitHeight
    flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.NoDropShadowWindowHint
    color: "transparent"
    transientParent: null
    title: "GameScrcpy"

    onActiveChanged: {
        if (menu.active)
            menu.armed = true
        else if (menu.armed)
            menu.dismiss()
    }

    TrayMenuPanel {
        id: panel

        anchors.fill: parent
        onDismissed: menu.dismiss()
        onChosen: entry => {
            menu.dismiss()
            DeviceManager.chooseTrayEntry(entry)
        }
    }
}
