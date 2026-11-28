import QtQuick
import QtQuick.Templates as T
import GameScrcpy.Theme

T.Menu {
    id: control

    property string iconName
    property bool keyboardOpened: false
    readonly property bool cascaded: (control.parent as T.MenuItem)?.subMenu === control
    readonly property PopupFollower follower: PopupFollower {
        target: control
        dismissible: true
        pressOutside: control.cascaded ? PopupFollower.ClosesOutsideParent : PopupFollower.Closes
    }
    readonly property int firstEnabledIndex: {
        for (let index = 0; index < control.count; ++index) {
            const item = control.itemAt(index)
            if (item !== null && item.visible && item.enabled && item.activeFocusOnTab)
                return index
        }
        return -1
    }

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             contentHeight + topPadding + bottomPadding)
    modal: !control.cascaded && !control.follower.passesInput
    dim: false
    closePolicy: T.Popup.CloseOnEscape
    padding: Theme.size.menuPadding
    margins: Theme.space.sm
    overlap: Theme.size.menuPadding

    delegate: MenuItem {}

    contentItem: ListView {
        id: list

        implicitWidth: {
            let widest = 0
            for (let i = 0; i < control.count; ++i) {
                const item = control.itemAt(i)
                if (item !== null && (item.visible || item.parent === null || !item.parent.visible))
                    widest = Math.max(widest, item.implicitWidth)
            }
            return widest
        }
        implicitHeight: Math.min(contentHeight, Window.window
                                 ? Math.max(Theme.size.menuItem,
                                            Window.window.height - control.topPadding - control.bottomPadding)
                                 : contentHeight)
        model: control.contentModel
        interactive: contentHeight > height
        clip: true
        currentIndex: control.currentIndex
        boundsBehavior: Flickable.StopAtBounds

        T.ScrollBar.vertical: ScrollBar {
            objectName: "menuScroll"
        }
    }

    background: PopupSurface {
        implicitWidth: Theme.size.menuWidth - 2 * Theme.size.menuPadding
        implicitHeight: Theme.size.menuItem
    }

    enter: Transition {
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: Theme.motion.fadeIn
        }
    }

    exit: Transition {
        NumberAnimation {
            property: "opacity"
            to: 0
            duration: Theme.motion.fast
        }
    }

    onAboutToShow: {
        const focused = control.parent?.Window.activeFocusItem as T.Control
        control.keyboardOpened = focused !== null && focused.visualFocus
    }

    onOpened: {
        if (!control.activeFocus)
            control.forceActiveFocus(Qt.PopupFocusReason)
        control.currentIndex = control.firstEnabledIndex
        const first = control.itemAt(control.currentIndex)
        if (control.keyboardOpened && first !== null)
            first.forceActiveFocus(Qt.TabFocusReason)
    }
}
