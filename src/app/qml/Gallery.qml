pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Effects
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons
import GameScrcpy.App

Window {
    id: root

    property string screenId: "SY1.1"
    readonly property var screens: [
        { id: "SY1.1", height: 620, desk: true },
        { id: "SY1.2", height: 600 },
        { id: "SY2.1", height: 470 },
        { id: "SY2.2", height: 540 },
        { id: "SY2.3", height: 470 },
        { id: "SY2.4", height: 560 },
        { id: "SY3.1", height: 640 },
        { id: "SY3.2", height: 640 },
        { id: "SY3.3", height: 640 },
        { id: "SY3.4", height: 600 },
        { id: "SY3.5", height: 600 },
        { id: "SY3.6", height: 520 },
        { id: "SY3.7", height: 560 },
        { id: "SY4.1", height: 600 },
        { id: "A1.3", height: 840, desk: true },
        { id: "A1.8", height: 840, desk: true }
    ]
    readonly property int index: Math.max(0, screens.findIndex(entry => entry.id === root.screenId))
    readonly property var current: screens[root.index]
    readonly property var railModel: [
        { text: qsTr("Devices"), icon: "phone" },
        { text: qsTr("Profiles"), icon: "layers" },
        { text: qsTr("Tasks"), icon: "bot" },
        { text: qsTr("Extensions"), icon: "puzzle" },
        { text: qsTr("Help"), icon: "help", bottom: true },
        { text: qsTr("Settings"), icon: "gear", bottom: true }
    ]

    width: Theme.size.galleryWidth
    height: root.current.height
    visible: true
    title: "GameScrcpy component gallery"
    color: root.current.desk ? Theme.glass.desk : Theme.glass.docBg

    Binding {
        target: Theme
        property: "dark"
        value: AppSettings.theme === "system" ? Application.styleHints.colorScheme !== Qt.ColorScheme.Light
                                              : AppSettings.theme !== "light"
    }
    Binding {
        target: Theme
        property: "style"
        value: AppSettings.style
    }
    Binding {
        target: Theme
        property: "reducedMotion"
        value: AppSettings.reducedMotion
    }
    Binding {
        target: Theme
        property: "reducedTransparency"
        value: AppSettings.reducedTransparency
    }

    Shortcut {
        sequences: [StandardKey.MoveToNextPage]
        onActivated: root.screenId = root.screens[(root.index + 1) % root.screens.length].id
    }
    Shortcut {
        sequences: [StandardKey.MoveToPreviousPage]
        onActivated: root.screenId = root.screens[(root.index + root.screens.length - 1) % root.screens.length].id
    }

    component Lbl: Text {
        property real gapAbove: 0
        property real gapBelow: Theme.space.sm

        height: gapAbove + Theme.type.docLabel.lineHeight + gapBelow
        topPadding: gapAbove + Theme.type.docLabel.above
        textFormat: Text.PlainText
        color: Theme.colors.textTertiary
        font: Theme.type.docLabel.font
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.type.docLabel.lineHeight
    }

    component Cap: Text {
        topPadding: Theme.type.cap.above
        bottomPadding: Theme.type.cap.below
        textFormat: Text.PlainText
        color: Theme.colors.textTertiary
        font: Theme.type.cap.font
        lineHeightMode: Text.FixedHeight
        lineHeight: Theme.type.cap.lineHeight
    }

    component Styled: Text {
        property TextStyle look: Theme.type.body

        topPadding: look.above
        bottomPadding: look.below
        textFormat: Text.PlainText
        color: Theme.colors.textPrimary
        font: look.font
        lineHeightMode: Text.FixedHeight
        lineHeight: look.lineHeight
    }

    component Placeholder: Item {
        id: placeholder

        property string text
        property bool chosen: false

        GlassPanel {
            anchors.fill: parent
            level: GlassPanel.Card
            radius: Theme.radius.thumb
            glinted: false
            selected: placeholder.chosen
        }

        Cap {
            anchors.centerIn: parent
            text: placeholder.text
        }
    }

    component Template: GlassPanel {
        level: GlassPanel.Island
        radius: Theme.radius.xl
        clipped: true
    }

    component StaticItem: MenuItem {
        property string keyText

        width: parent ? parent.width : implicitWidth
        enabled: true
        shortcut: keyText
    }

    component MockWindow: Item {
        id: mock

        property bool solid: false
        property int nav: 0
        property bool compact: false
        property bool searchShown: true
        property bool aiShown: true
        property string backdropStyle: Theme.style
        property real seed: 1
        property real pinnedTime: 0
        property bool island: true
        default property alias body: islandBody.data
        property alias over: overLayer.data

        Shadows {
            anchors.fill: parent
            radius: Theme.radius.window
            specs: Theme.glass.windowShadow
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: -Theme.size.stroke
            radius: Theme.radius.window + Theme.size.stroke
            color: Theme.glass.winEdge
        }

        Item {
            id: face

            anchors.fill: parent
            layer.enabled: true
            layer.effect: MultiEffect {
                maskEnabled: true
                maskSource: shape
            }

            Rectangle {
                anchors.fill: parent
                color: Theme.glass.base
            }

            AmbientBackdrop {
                anchors.fill: parent
                solid: mock.solid
                style: mock.backdropStyle
                seed: mock.seed
                pinnedTime: mock.pinnedTime
                frostSource: true
            }

            TitleBar {
                width: parent.width
                window: root
                caption: "GameScrcpy"
                searchShown: mock.searchShown && !mock.compact

                GlobalSearchField {
                    anchors.fill: parent
                }
            }

            NavRail {
                y: Theme.size.titleBar
                height: parent.height - Theme.size.titleBar
                visible: mock.island
                compact: mock.compact
                model: root.railModel
                currentIndex: mock.nav
            }

            GlassPanel {
                visible: mock.island
                x: mock.compact ? Theme.size.railCompact : Theme.size.rail
                y: Theme.size.titleBar
                width: parent.width - x - Theme.size.islandGap
                height: parent.height - y - Theme.size.islandGap
                level: GlassPanel.Island
                solid: mock.solid
                clipped: true

                Item {
                    id: islandBody

                    anchors.fill: parent
                }
            }

            Item {
                id: overLayer

                anchors.fill: parent
            }

            Item {
                visible: mock.aiShown
                x: parent.width - Theme.size.aiBubbleInset - width
                y: parent.height - Theme.size.aiBubbleInset - height
                width: Theme.size.aiBubble
                height: Theme.size.aiBubble

                Shadows {
                    anchors.fill: parent
                    radius: width / 2
                    specs: Theme.glass.floatShadow.concat(Theme.glass.aiBubbleGlow)
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: -Theme.size.stroke
                    radius: width / 2
                    color: Theme.colors.strokeDefault
                }

                Rectangle {
                    anchors.fill: parent
                    radius: width / 2
                    color: mock.solid ? Theme.glass.thickSolid : Theme.glass.thickClear
                }

                Icon {
                    anchors.centerIn: parent
                    name: "sparkles"
                    size: Theme.size.iconLarge
                    color: Theme.colors.accentText
                }
            }
        }

        Rectangle {
            id: shape

            anchors.fill: parent
            radius: Theme.radius.window
            visible: false
            layer.enabled: true
        }
    }

    component Cell: Column {
        spacing: Theme.space.xs + Theme.space.xxs
    }

    component StillToast: Item {
        id: still

        property string iconName
        property string message
        property string action
        property bool closable: false

        width: toastRow.implicitWidth + Theme.size.toastLeft
               + (closable || action !== "" ? Theme.size.toastRight : Theme.size.toastLeft)
        height: Theme.size.toast

        PopupSurface {
            anchors.fill: parent
            radius: height / 2
        }

        Row {
            id: toastRow

            x: Theme.size.toastLeft
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.space.md - Theme.space.xxs

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: still.iconName
                color: Theme.colors.textPrimary
            }
            Styled {
                anchors.verticalCenter: parent.verticalCenter
                look: Theme.type.text13
                text: still.message
            }
            Styled {
                anchors.verticalCenter: parent.verticalCenter
                leftPadding: Theme.space.sm
                rightPadding: Theme.space.sm
                look: Theme.type.strong13
                color: Theme.colors.accentText
                text: still.action
            }
            Button {
                anchors.verticalCenter: parent.verticalCenter
                visible: still.closable
                tone: "ghost"
                tiny: true
                iconName: "x"
            }
        }
    }

    component StillDialog: Item {
        id: still

        property string iconName
        property string tone
        property string title
        property string subtitle
        property string body
        property string secondary
        property string secondaryIcon
        property string reject
        property string accept
        property bool danger: false

        height: dialogBody.implicitHeight

        PopupSurface {
            anchors.fill: parent
            radius: Theme.radius.xxl
            blur: Theme.glass.dialogBlur
        }

        Column {
            id: dialogBody

            width: parent.width

            Item {
                width: 1
                height: Theme.size.dialogHeadTop
            }
            RowLayout {
                x: Theme.size.dialogPadding
                width: parent.width - 2 * Theme.size.dialogPadding
                spacing: Theme.space.md

                Tile {
                    large: true
                    iconName: still.iconName
                    tone: still.tone
                }
                Column {
                    Layout.fillWidth: true
                    spacing: Theme.space.xxs

                    Styled {
                        look: Theme.type.dialogTitle
                        text: still.title
                    }
                    Styled {
                        look: Theme.type.smallLine
                        color: Theme.colors.textTertiary
                        text: still.subtitle
                    }
                }
                Button {
                    small: true
                    tone: "ghost"
                    iconName: "x"
                }
            }
            Item {
                width: 1
                height: Theme.size.dialogHeadBottom + Theme.size.dialogBodyTop
            }
            Styled {
                x: Theme.size.dialogPadding
                width: parent.width - 2 * Theme.size.dialogPadding
                color: Theme.colors.textSecondary
                wrapMode: Text.Wrap
                text: still.body
            }
            Item {
                x: Theme.size.dialogPadding
                width: parent.width - 2 * Theme.size.dialogPadding
                height: Theme.size.dialogBodyBottom + Theme.size.dialogFootTop + Theme.size.buttonSmall
                        + Theme.size.dialogFootBottom

                Button {
                    y: Theme.size.dialogBodyBottom + Theme.size.dialogFootTop
                    visible: still.secondary !== ""
                    small: true
                    tone: "ghost"
                    iconName: still.secondaryIcon
                    text: still.secondary
                }
                Row {
                    anchors.right: parent.right
                    y: Theme.size.dialogBodyBottom + Theme.size.dialogFootTop
                    spacing: Theme.space.sm

                    Button {
                        small: true
                        text: still.reject
                    }
                    Button {
                        small: true
                        tone: "primary"
                        danger: still.danger
                        text: still.accept
                    }
                }
            }
        }
    }

    component FlowWindow: MockWindow {
        id: flowWin

        property string label

        width: 600
        height: 380
        aiShown: false
        searchShown: false

        over: Cap {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.rightMargin: Theme.space.lg
            anchors.bottomMargin: Theme.space.md
            color: Theme.colors.textSecondary
            text: flowWin.label
        }
    }

    Loader {
        anchors.fill: parent
        sourceComponent: {
            switch (root.current.id) {
            case "SY1.2":
                return type
            case "SY2.1":
                return buttons
            case "SY2.2":
                return inputs
            case "SY2.3":
                return choices
            case "SY2.4":
                return feedback
            case "SY3.1":
                return bento
            case "SY3.2":
                return collection
            case "SY3.3":
                return settingsTemplate
            case "SY3.4":
                return documentTemplate
            case "SY3.5":
                return workbenchTemplate
            case "SY3.6":
                return dialogTemplate
            case "SY3.7":
                return stateSheet
            case "SY4.1":
                return motion
            case "A1.3":
                return flow
            case "A1.8":
                return seeds
            }
            return materials
        }
    }

    Component {
        id: materials

        Item {
            Repeater {
                model: [false, true]

                delegate: MockWindow {
                    id: win

                    required property bool modelData
                    required property int index

                    x: index === 0 ? 24 : 656
                    y: 24
                    width: 600
                    height: 572
                    solid: modelData
                    aiShown: false

                    Column {
                        x: Theme.space.xl
                        y: Theme.space.xl
                        width: parent.width - 2 * Theme.space.xl

                        Lbl {
                            text: win.modelData ? qsTr("Content island (solid)") : qsTr("Content island")
                        }

                        Card {
                            width: parent.width
                            height: 150
                            solid: win.modelData

                            Column {
                                Lbl {
                                    text: win.modelData ? qsTr("Card (solid)") : qsTr("Card")
                                }

                                Row {
                                    spacing: Theme.space.sm

                                    Button {
                                        text: qsTr("Plain button")
                                    }
                                    Button {
                                        tone: "primary"
                                        text: qsTr("Main button")
                                    }
                                    Button {
                                        tone: "ghost"
                                        text: qsTr("Ghost")
                                    }
                                }
                            }
                        }

                        Item {
                            width: 1
                            height: Theme.space.lg + Theme.space.xxs
                        }

                        Item {
                            width: 300
                            height: menuColumn.implicitHeight + 2 * Theme.size.menuPadding

                            PopupSurface {
                                anchors.fill: parent
                                solid: win.modelData
                            }

                            Column {
                                id: menuColumn

                                x: Theme.size.menuPadding
                                y: Theme.size.menuPadding
                                width: parent.width - 2 * Theme.size.menuPadding

                                Lbl {
                                    leftPadding: Theme.space.sm
                                    gapAbove: Theme.space.xs
                                    gapBelow: Theme.space.xs
                                    text: win.modelData ? qsTr("Menu (solid)") : qsTr("Thick glass (menu)")
                                }
                                StaticItem {
                                    iconName: "monitor"
                                    text: qsTr("Open")
                                    highlighted: true
                                }
                                StaticItem {
                                    iconName: "copy"
                                    text: qsTr("Copy")
                                    keyText: "Ctrl D"
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Component {
        id: type

        Item {
            Column {
                x: 32
                y: 28
                width: 616
                spacing: Theme.space.md + Theme.space.xxs

                Lbl {
                    text: qsTr("Type scale (Theme.type)")
                }
                Styled {
                    look: Theme.type.display
                    text: qsTr("Devices · display 28/34")
                }
                Styled {
                    look: Theme.type.title
                    text: qsTr("Mirroring and quality · title 20/26")
                }
                Styled {
                    look: Theme.type.sub
                    text: qsTr("No phone yet · subtitle 16/22")
                }
                Styled {
                    look: Theme.type.head
                    text: qsTr("Pixel 8 Pro · heading 15/20")
                }
                Styled {
                    text: qsTr("Body 14/20: phones on the same Wi-Fi as the computer can mirror without a cable.")
                }
                Styled {
                    look: Theme.type.label
                    text: qsTr("Label 13/18 · buttons, row titles")
                }
                Styled {
                    look: Theme.type.cap
                    color: Theme.colors.textSecondary
                    text: qsTr("Caption 12/16 · Android 15 · 2400 × 1080")
                }
                Styled {
                    look: Theme.type.micro
                    color: Theme.colors.textTertiary
                    text: qsTr("GROUP MICRO 11/14")
                }
                Row {
                    topPadding: Theme.space.xs + Theme.space.xxs
                    spacing: Theme.space.xl

                    Repeater {
                        model: ["119 fps", "28 ms", "8.2 Mb/s"]

                        delegate: Styled {
                            required property string modelData

                            anchors.verticalCenter: parent.verticalCenter
                            look: Theme.type.title
                            font: Theme.type.title.figures
                            text: modelData
                        }
                    }

                    Styled {
                        anchors.verticalCenter: parent.verticalCenter
                        look: Theme.type.monoLine
                        color: Theme.colors.textSecondary
                        text: qsTr("F Fire.gsbp")
                    }
                }
            }

            Column {
                x: 32 + 616 + 40
                y: 28
                width: 560
                spacing: Theme.space.md - Theme.space.xxs

                Lbl {
                    text: qsTr("Measured contrast (on the brightest background)")
                }

                Column {
                    width: parent.width

                    Repeater {
                        model: [
                            [qsTr("Background"), "", qsTr("Primary t1"), qsTr("Secondary t2"), qsTr("Tertiary t3")],
                            [qsTr("Dark · blue"), "#29323D", "11.31", "6.39", "5.20"],
                            [qsTr("Dark · neutral"), "#312E37", "11.52", "6.51", "5.30"],
                            [qsTr("Light · blue"), "#CFD0DD", "12.15", "6.81", "5.05"],
                            [qsTr("Light · neutral"), "#F4EEED", "16.21", "9.08", "6.74"]
                        ]

                        delegate: Item {
                            id: tableRow

                            required property var modelData
                            required property int index
                            readonly property bool head: index === 0
                            readonly property var columns: [325.2, 71.4, 67.6, 95.8]

                            width: parent.width
                            height: head ? 32.5 : 35

                            Rectangle {
                                visible: !tableRow.head
                                width: parent.width
                                height: Theme.size.stroke
                                color: Theme.glass.divider
                            }

                            Row {
                                x: Theme.space.sm
                                y: tableRow.head ? 6 : 7.5
                                spacing: Theme.space.sm

                                Rectangle {
                                    anchors.verticalCenter: parent.verticalCenter
                                    visible: !tableRow.head
                                    width: 14
                                    height: 14
                                    radius: Theme.radius.xs
                                    color: tableRow.modelData[1] === "" ? "transparent" : tableRow.modelData[1]
                                    border.width: Theme.size.stroke
                                    border.color: Theme.colors.strokeDefault
                                }

                                Styled {
                                    look: tableRow.head ? Theme.type.smallBold : Theme.type.smallLine
                                    color: tableRow.head ? Theme.colors.textTertiary : Theme.colors.textPrimary
                                    text: tableRow.modelData[0]
                                }

                                Styled {
                                    visible: !tableRow.head
                                    look: Theme.type.monoLine
                                    color: Theme.colors.textTertiary
                                    text: tableRow.modelData[1]
                                }
                            }

                            Repeater {
                                model: 3

                                delegate: Styled {
                                    required property int index

                                    x: tableRow.columns.slice(0, index + 1).reduce((sum, width) => sum + width, 0)
                                    y: tableRow.head ? 6 : 7.5
                                    width: tableRow.columns[index + 1]
                                    horizontalAlignment: Text.AlignHCenter
                                    look: tableRow.head ? Theme.type.smallBold : Theme.type.smallLine
                                    font: tableRow.head ? Theme.type.smallBold.font : Theme.type.smallLine.figures
                                    color: tableRow.head ? Theme.colors.textTertiary : Theme.colors.textPrimary
                                    text: tableRow.modelData[index + 2]
                                }
                            }
                        }
                    }
                }

                Cap {
                    topPadding: Theme.space.xs + Theme.space.xxs + Theme.type.cap.above
                    width: parent.width
                    wrapMode: Text.Wrap
                    text: qsTr("Text colors: dark t1 #EDEFF3 · t2 #B0B6C2 · t3 #9EA4B0; light t1 #111318 · t2 #39404E · t3 #4C5361.")
                }
            }
        }
    }

    Component {
        id: buttons

        Item {
            id: grid

            readonly property real column: (1216 - 140 - 6 * 22) / 6
            readonly property var stateNames: [qsTr("Default"), qsTr("Hover"), qsTr("Pressed"), qsTr("Keyboard focus"),
                                               qsTr("Unavailable"), qsTr("Busy")]
            readonly property var kinds: [[qsTr("Main button"), "primary", "play", qsTr("Mirror")],
                                          [qsTr("Plain"), "secondary", "copy", qsTr("Copy")],
                                          [qsTr("Ghost"), "ghost", "folder", qsTr("Open folder")],
                                          [qsTr("Danger"), "danger", "trash", qsTr("Delete…")]]

            Repeater {
                model: grid.stateNames

                delegate: Lbl {
                    required property string modelData
                    required property int index

                    x: 32 + 140 + 22 + index * (grid.column + 22)
                    y: 28
                    text: modelData
                }
            }

            Repeater {
                model: grid.kinds

                delegate: Item {
                    id: kindRow

                    required property var modelData
                    required property int index

                    y: 28 + 22 + 18 + index * (32 + 18)
                    width: grid.width
                    height: 32

                    Styled {
                        x: 32
                        look: Theme.type.label
                        color: Theme.colors.textSecondary
                        text: kindRow.modelData[0]
                    }

                    Repeater {
                        model: 6

                        delegate: Button {
                            required property int index

                            x: 32 + 140 + 22 + index * (grid.column + 22)
                            width: grid.column
                            tone: kindRow.modelData[1] === "danger" ? "secondary" : kindRow.modelData[1]
                            danger: kindRow.modelData[1] === "danger"
                            iconName: kindRow.modelData[2]
                            text: kindRow.modelData[3]
                            showHover: index === 1
                            down: index === 2
                            showFocus: index === 3
                            enabled: index !== 4
                            busy: index === 5
                        }
                    }
                }
            }

            Item {
                y: 28 + 22 + 18 + 4 * (32 + 18)
                width: grid.width
                height: 32

                Styled {
                    x: 32
                    look: Theme.type.label
                    color: Theme.colors.textSecondary
                    text: qsTr("Sizes")
                }

                Button {
                    x: 32 + 140 + 22
                    width: grid.column
                    small: true
                    tone: "primary"
                    iconName: "plus"
                    text: qsTr("Small")
                }
                Button {
                    x: 32 + 140 + 22 + (grid.column + 22)
                    width: grid.column
                    tiny: true
                    iconName: "gear"
                    text: qsTr("Smallest")
                }
                Button {
                    x: 32 + 140 + 22 + 2 * (grid.column + 22)
                    iconName: "dots"
                }
                Button {
                    x: 32 + 140 + 22 + 3 * (grid.column + 22)
                    small: true
                    iconName: "x"
                }
                ToolbarButton {
                    x: 32 + 140 + 22 + 4 * (grid.column + 22)
                    width: grid.column
                    selected: true
                    showText: true
                    iconName: "flask"
                    text: qsTr("Test play")
                }
                ToolbarButton {
                    x: 32 + 140 + 22 + 5 * (grid.column + 22)
                    width: grid.column
                    iconName: "undo"
                }
            }
        }
    }

    Component {
        id: inputs

        Item {
            id: cells

            readonly property real column: (1216 - 3 * 22) / 4

            Cell {
                x: 32
                y: 28

                Lbl {
                    text: qsTr("Text")
                }
                TextField {
                    width: 240
                    placeholderText: qsTr("Not filled in")
                }
                Cap {
                    text: qsTr("Default")
                }
                TextField {
                    width: 240
                    value: qsTr("Shooter · on foot")
                    showFocus: true
                }
                Cap {
                    text: qsTr("Focused")
                }
                TextField {
                    width: 240
                    value: "192.168.1.300:5555"
                    errorText: qsTr("The address is wrong: each part goes from 0 to 255")
                    showsMessage: false
                }
                Cap {
                    color: Theme.colors.dangerText
                    text: qsTr("The address is wrong: each part goes from 0 to 255")
                }
            }

            Cell {
                x: 32 + cells.column + 22
                y: 28

                Lbl {
                    text: qsTr("Numbers (unit, slider + number field)")
                }
                NumberField {
                    width: 140
                    value: 1920
                    unit: "px"
                }
                RowLayout {
                    width: 260
                    spacing: Theme.space.md

                    Slider {
                        Layout.fillWidth: true
                        value: 0.62
                    }
                    NumberField {
                        Layout.preferredWidth: 96
                        numbers: NumberScale {
                            decimals: 1
                            step: 0.1
                        }
                        value: 8
                        unit: "Mb/s"
                    }
                }
            }

            Cell {
                x: 32 + 2 * (cells.column + 22)
                y: 28

                Lbl {
                    text: qsTr("Drop-down (open)")
                }
                Select {
                    width: 240
                    model: ["H.265（HEVC）"]
                    showFocus: true
                }
                Item {
                    width: 240
                    height: 148

                    PopupSurface {
                        anchors.fill: parent
                    }

                    Column {
                        x: Theme.size.menuPadding
                        y: Theme.size.menuPadding
                        width: parent.width - 2 * Theme.size.menuPadding
                        clip: true
                        height: parent.height - Theme.size.menuPadding

                        Repeater {
                            model: [qsTr("Automatic"), "H.264（AVC）", "H.265（HEVC）", "AV1", "VP9"]

                            delegate: StaticItem {
                                required property string modelData
                                required property int index

                                choice: true
                                chosen: index === 2
                                highlighted: index === 2
                                text: modelData
                            }
                        }
                    }

                    Rectangle {
                        x: parent.width - Theme.size.scrollBarInset - width
                        y: 10
                        width: Theme.size.scrollBar
                        height: 56
                        radius: width / 2
                        color: Theme.colors.strokeStrong
                    }
                }
            }

            Cell {
                x: 32 + 3 * (cells.column + 22)
                y: 28

                Lbl {
                    text: qsTr("Search")
                }
                SearchField {
                    width: 240
                    placeholderText: qsTr("Search settings")
                    shortcut: "Ctrl+F"
                }
                SearchField {
                    width: 240
                    text: qsTr("Frame rate")
                    showFocus: true
                }
                Cap {
                    text: qsTr("Matching letters are marked while searching")
                }
            }

            Cell {
                x: 32
                y: 28 + 232

                Lbl {
                    text: qsTr("Key capture")
                }
                KeyCaptureField {
                    keys: [{ text: "Ctrl" }, { text: "Shift" }, { text: "F" }]
                }
                KeyCaptureField {
                    width: 240
                    showCapturing: true
                }
            }

            Cell {
                x: 32 + cells.column + 22
                y: 28 + 232

                Lbl {
                    text: qsTr("Mouse buttons")
                }
                KeyCaptureField {
                    keys: [{ text: qsTr("Mouse side button 2"), mouse: true }]
                }
                KeyCaptureField {
                    keys: [{ text: "Ctrl" }, { text: qsTr("Wheel ↑"), mouse: true }]
                }
            }

            Cell {
                x: 32 + 2 * (cells.column + 22)
                y: 28 + 232

                Lbl {
                    text: qsTr("Conflict")
                }
                Row {
                    spacing: Theme.space.sm

                    Row {
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Theme.size.kbdRowGap

                        Keycap {
                            text: "Ctrl"
                        }
                        Keycap {
                            text: "K"
                        }
                    }
                    Chip {
                        anchors.verticalCenter: parent.verticalCenter
                        tone: "warn"
                        iconName: "alert"
                        text: qsTr("Already used by “Global search”")
                    }
                }
                Row {
                    spacing: Theme.space.sm

                    Button {
                        tiny: true
                        text: qsTr("Use it for this command")
                    }
                    Button {
                        tiny: true
                        tone: "ghost"
                        text: qsTr("Cancel")
                    }
                }
            }

            Cell {
                x: 32 + 3 * (cells.column + 22)
                y: 28 + 232

                Lbl {
                    text: qsTr("Unavailable (the reason shows on hover)")
                }
                Item {
                    width: 240
                    height: 84

                    NumberField {
                        width: 240
                        enabled: false
                        value: 1920
                        unit: "px"
                    }

                    Item {
                        x: 40
                        y: 44
                        width: 120
                        height: tipText.implicitHeight + 2 * Theme.size.tipPaddingV

                        PopupSurface {
                            anchors.fill: parent
                            radius: Theme.radius.tip
                        }

                        Text {
                            id: tipText

                            x: Theme.size.tipPaddingH
                            y: Theme.size.tipPaddingV
                            width: parent.width - 2 * Theme.size.tipPaddingH
                            textFormat: Text.PlainText
                            text: qsTr("No phone connected")
                            color: Theme.colors.textSecondary
                            font: Theme.type.small.font
                            wrapMode: Text.Wrap
                        }
                    }
                }
            }
        }
    }

    Component {
        id: choices

        Item {
            id: cells

            readonly property real column: (1216 - 2 * 22) / 3

            Cell {
                x: 32
                y: 28

                Lbl {
                    text: qsTr("Segments")
                }
                SegmentedControl {
                    model: [qsTr("adb tunnel"), qsTr("Direct Wi-Fi"), qsTr("Automatic")]
                    currentIndex: 1
                }
                SegmentedControl {
                    model: [{ text: qsTr("Picture"), icon: "image" }, { text: qsTr("Logic"), icon: "workflow" },
                            { text: qsTr("Vision"), icon: "scan" }]
                    currentIndex: 0
                }
                SegmentedControl {
                    small: true
                    model: [qsTr("Normal"), "UHID", { text: "AOA", enabled: false }, "ESP32"]
                    currentIndex: 0
                }
                Cap {
                    text: qsTr("An option that cannot be chosen says why on hover")
                }
            }

            Cell {
                x: 32 + cells.column + 22
                y: 28

                Lbl {
                    text: qsTr("Switch · check · radio")
                }
                Row {
                    spacing: Theme.space.lg

                    Switch {
                        checked: true
                    }
                    Switch {
                        checked: false
                    }
                    Switch {
                        checked: true
                        enabled: false
                    }
                }
                Row {
                    spacing: Theme.space.lg

                    Checkbox {
                        checkState: Qt.Checked
                        text: qsTr("Remember my choice")
                    }
                    Checkbox {
                        checkState: Qt.Unchecked
                        text: qsTr("Start with Windows")
                    }
                }
                Row {
                    spacing: Theme.space.lg

                    RadioButton {
                        checked: true
                        text: qsTr("Stop")
                    }
                    RadioButton {
                        checked: false
                        text: qsTr("Try once more")
                    }
                }
            }

            Cell {
                x: 32 + 2 * (cells.column + 22)
                y: 28
                width: cells.column

                Lbl {
                    text: qsTr("Slider (with marks)")
                }
                Slider {
                    width: parent.width
                    value: 0.5
                    ticks: [{ position: 0, text: "30" }, { position: 0.33, text: "60" },
                            { position: 0.66, text: "90" }, { position: 1, text: "120" }]
                }
            }

            Cell {
                x: 32
                y: 28 + 171

                Lbl {
                    text: qsTr("Filter chips")
                }
                Flow {
                    width: cells.column
                    spacing: Theme.space.sm

                    FilterChip {
                        selected: true
                        text: qsTr("All")
                        count: 12
                    }
                    FilterChip {
                        iconName: "gamepad"
                        text: qsTr("This game")
                        count: 3
                    }
                    FilterChip {
                        text: qsTr("Mine")
                        count: 9
                    }
                    FilterChip {
                        iconName: "puzzle"
                        text: qsTr("From extensions")
                        count: 3
                    }
                    FilterChip {
                        iconName: "trash"
                        text: qsTr("Recently deleted")
                        count: 2
                    }
                }
            }

            Cell {
                x: 32 + cells.column + 22
                y: 28 + 171

                Lbl {
                    text: qsTr("Tabs (glass slider)")
                }
                Tabs {
                    model: [{ text: qsTr("Installed"), count: 8 }, { text: qsTr("Browse") },
                            { text: qsTr("Updates"), badge: 2 }]
                    currentIndex: 0
                }
            }

            Cell {
                x: 32 + 2 * (cells.column + 22)
                y: 28 + 171

                Lbl {
                    text: qsTr("Underlined tabs (in panels)")
                }
                Tabs {
                    width: 300
                    underline: true
                    model: [{ text: qsTr("Log") }, { text: qsTr("Problems"), count: 2 }, { text: qsTr("References") }]
                    currentIndex: 0
                }
            }
        }
    }

    Component {
        id: feedback

        Item {
            id: cells

            readonly property real column: (1216 - 2 * 28) / 3

            Column {
                x: 32
                y: 28
                width: cells.column
                spacing: Theme.space.md

                Lbl {
                    text: qsTr("Status")
                }
                Flow {
                    width: parent.width
                    spacing: Theme.space.sm

                    StatusPill {
                        tone: "live"
                        text: qsTr("Mirroring")
                    }
                    StatusPill {
                        tone: "ok"
                        text: qsTr("Online")
                    }
                    StatusPill {
                        tone: "warn"
                        text: qsTr("Waiting for permission")
                    }
                    StatusPill {
                        tone: "bad"
                        text: qsTr("Cannot connect")
                    }
                    StatusPill {
                        tone: "off"
                        text: qsTr("Offline")
                    }
                }
                Flow {
                    width: parent.width
                    spacing: Theme.space.sm

                    Chip {
                        iconName: "usb"
                        text: "USB"
                    }
                    Chip {
                        tone: "warn"
                        text: qsTr("2 warnings")
                    }
                    Chip {
                        tone: "ok"
                        iconName: "okc"
                        text: qsTr("Compiled")
                    }
                    Chip {
                        tone: "bad"
                        iconName: "xc"
                        text: qsTr("3 errors")
                    }
                }
                Row {
                    spacing: Theme.space.md

                    Badge {
                        anchors.verticalCenter: parent.verticalCenter
                        text: "2"
                    }
                    Badge {
                        anchors.verticalCenter: parent.verticalCenter
                        neutral: true
                        text: "14"
                    }
                    Spinner {
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    ProgressBar {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 120
                        value: 0.62
                    }
                }
                Column {
                    width: parent.width
                    spacing: Theme.space.xs + Theme.space.xxs

                    Skeleton {
                        width: parent.width * 0.8
                        height: 12
                    }
                    Skeleton {
                        width: parent.width * 0.56
                        height: 12
                    }
                }
                InlineAlert {
                    width: parent.width
                    tone: "warn"
                    title: qsTr("USB debugging is off, so the phone cannot be mirrored")
                    actionText: qsTr("Use AOA · no picture")
                }
                InlineAlert {
                    width: parent.width
                    tone: "bad"
                    title: qsTr("No picture came")
                    detail: qsTr("The phone's encoder cannot do 1440p.")
                    actionText: qsTr("Use 1080p")
                }
            }

            Column {
                x: 32 + cells.column + 28
                y: 28
                width: cells.column
                spacing: Theme.space.md

                Lbl {
                    text: qsTr("Toasts and undo")
                }

                StillToast {
                    iconName: "trash"
                    message: qsTr("Deleted “Shooter · Driving”")
                    action: qsTr("Undo")
                }
                StillToast {
                    iconName: "reset"
                    message: qsTr("“Mirrored picture” is back to its defaults")
                    action: qsTr("Undo")
                    closable: true
                }
                Lbl {
                    gapAbove: Theme.space.sm
                    text: qsTr("ⓘ card (pinned)")
                }
                Item {
                    width: parent.width
                    height: 150

                    Row {
                        spacing: Theme.space.xs + Theme.space.xxs

                        Styled {
                            look: Theme.type.label
                            text: qsTr("Frame rate limit")
                        }
                        InfoButton {
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }

                    Item {
                        y: 28
                        width: Theme.size.tipWidth
                        height: pinnedBody.implicitHeight + 2 * Theme.size.tipPaddingV

                        PopupSurface {
                            anchors.fill: parent
                            radius: Theme.radius.tip
                        }

                        Column {
                            id: pinnedBody

                            x: Theme.size.tipPaddingH
                            y: Theme.size.tipPaddingV
                            width: parent.width - 2 * Theme.size.tipPaddingH
                            spacing: Theme.space.xxs + Theme.size.stroke

                            Styled {
                                look: Theme.type.strong13
                                text: qsTr("Frame rate limit")
                            }
                            Styled {
                                width: parent.width
                                look: Theme.type.small
                                color: Theme.colors.textSecondary
                                wrapMode: Text.Wrap
                                text: qsTr("When the phone refreshes faster than this, the picture is sent at this rate. “Follow the phone” uses the phone's current refresh rate.")
                            }
                            Item {
                                width: 1
                                height: Theme.space.xxs
                            }
                            Row {
                                spacing: Theme.space.xs + Theme.space.xxs

                                Keycap {
                                    text: "Esc"
                                }
                                Cap {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: qsTr("Close")
                                }
                            }
                        }
                    }
                }
            }

            Column {
                x: 32 + 2 * (cells.column + 28)
                y: 28
                width: cells.column
                spacing: Theme.space.md

                Lbl {
                    text: qsTr("Menu")
                }
                Item {
                    width: 280
                    height: menuBody.implicitHeight + 2 * Theme.size.menuPadding

                    PopupSurface {
                        anchors.fill: parent
                    }

                    Column {
                        id: menuBody

                        x: Theme.size.menuPadding
                        y: Theme.size.menuPadding
                        width: parent.width - 2 * Theme.size.menuPadding

                        MenuLabel {
                            width: parent.width
                            text: "Pixel 8 Pro"
                        }
                        StaticItem {
                            iconName: "link"
                            text: qsTr("Connect without mirroring")
                        }
                        StaticItem {
                            iconName: "activity"
                            text: qsTr("Diagnostics overlay")
                        }
                        StaticItem {
                            iconName: "terminal"
                            text: qsTr("ADB console")
                        }
                        StaticItem {
                            iconName: "power"
                            text: qsTr("Restart")
                            highlighted: true
                            opensMenu: true
                        }
                        MenuSeparator {
                            width: parent.width
                        }
                        StaticItem {
                            iconName: "copy"
                            text: qsTr("Copy serial number")
                        }
                        MenuSeparator {
                            width: parent.width
                        }
                        StaticItem {
                            iconName: "trash"
                            danger: true
                            text: qsTr("Forget this phone")
                        }
                    }
                }
                Lbl {
                    gapAbove: Theme.space.xs + Theme.space.xxs
                    text: qsTr("Hover card (0.5 seconds)")
                }
                Item {
                    width: 280
                    height: hoverBody.implicitHeight + 2 * Theme.size.tipPaddingV

                    PopupSurface {
                        anchors.fill: parent
                        radius: Theme.radius.tip
                    }

                    Column {
                        id: hoverBody

                        x: Theme.size.tipPaddingH
                        y: Theme.size.tipPaddingV
                        width: parent.width - 2 * Theme.size.tipPaddingH
                        spacing: Theme.space.xxs + Theme.size.stroke

                        Styled {
                            look: Theme.type.strong13
                            text: qsTr("Hold")
                        }
                        Styled {
                            width: parent.width
                            look: Theme.type.small
                            color: Theme.colors.textSecondary
                            wrapMode: Text.Wrap
                            text: qsTr("Holds the screen for as long as the key is down; for fire, scope, crouch and similar buttons.")
                        }
                    }
                }
            }
        }
    }

    Component {
        id: bento

        Item {
            Template {
                x: 32
                y: 24
                width: 1216
                height: 592

                PageHeader {
                    id: templateHead

                    x: Theme.size.pagePaddingH
                    y: Theme.size.pagePaddingV
                    width: parent.width - 2 * Theme.size.pagePaddingH
                    tabular: false
                    title: qsTr("Page title")
                    summary: qsTr("A line of status · tabular figures 3 / 12")

                    Button {
                        small: true
                        tone: "ghost"
                        iconName: "grid"
                        text: qsTr("Secondary")
                    }
                    Button {
                        small: true
                        tone: "primary"
                        iconName: "plus"
                        text: qsTr("The only main action")
                    }
                }

                Grid {
                    id: tiles

                    readonly property real cell: (1216 - 2 * Theme.size.pagePaddingH - 3 * Theme.space.md) / 4

                    x: Theme.size.pagePaddingH
                    y: templateHead.y + templateHead.height + 18
                    columns: 4
                    spacing: Theme.space.md

                    Placeholder {
                        width: 2 * tiles.cell + Theme.space.md
                        height: 2 * 200 + Theme.space.md
                        text: qsTr("The lead 2 × 2 (the phone being mirrored)")
                    }
                }

                Repeater {
                    model: 4

                    delegate: Placeholder {
                        required property int index

                        x: Theme.size.pagePaddingH + (2 + index % 2) * (tiles.cell + Theme.space.md)
                        y: tiles.y + Math.floor(index / 2) * (200 + Theme.space.md)
                        width: tiles.cell
                        height: 200
                        text: qsTr("Card of the same height")
                    }
                }

                Placeholder {
                    x: Theme.size.pagePaddingH
                    y: tiles.y + 2 * 200 + Theme.space.md + Theme.space.md
                    width: 1216 - 2 * Theme.size.pagePaddingH
                    height: 46
                    text: qsTr("Folded rows (other video devices, phones nearby)")
                }
            }
        }
    }

    Component {
        id: collection

        Item {
            Template {
                x: 32
                y: 24
                width: 1216
                height: 592

                Item {
                    id: leftColumn

                    x: Theme.size.pagePaddingH
                    y: Theme.size.pagePaddingV
                    width: parent.width - 2 * Theme.size.pagePaddingH - 360 - Theme.space.lg
                    height: parent.height - 2 * Theme.size.pagePaddingV

                    PageHeader {
                        id: head

                        width: parent.width
                        tabular: false
                        title: qsTr("Collection")
                        summary: qsTr("12 items · 1 chosen")

                        Button {
                            small: true
                            tone: "primary"
                            iconName: "plus"
                            text: qsTr("New")
                        }
                    }

                    Row {
                        id: filters

                        y: head.height + Theme.space.md + Theme.space.xxs
                        spacing: Theme.space.sm

                        SearchField {
                            width: 240
                            placeholderText: qsTr("Search")
                        }
                        FilterChip {
                            anchors.verticalCenter: parent.verticalCenter
                            selected: true
                            text: qsTr("All")
                            count: 12
                        }
                        FilterChip {
                            anchors.verticalCenter: parent.verticalCenter
                            text: qsTr("Filter")
                            count: 3
                        }
                    }

                    Grid {
                        id: cards

                        readonly property real cell: (leftColumn.width - 2 * Theme.space.md) / 3
                        readonly property real rowHeight: (leftColumn.height - y - Theme.space.md) / 2

                        y: filters.y + filters.height + Theme.space.md + Theme.space.xxs
                        columns: 3
                        spacing: Theme.space.md

                        Repeater {
                            model: 6

                            delegate: Placeholder {
                                required property int index

                                width: cards.cell
                                height: cards.rowHeight
                                chosen: index === 1
                                text: index === 1 ? qsTr("The chosen card") : qsTr("Card")
                            }
                        }
                    }
                }

                Item {
                    x: parent.width - Theme.size.pagePaddingH - 360
                    y: Theme.size.pagePaddingV
                    width: 360
                    height: parent.height - 2 * Theme.size.pagePaddingV

                    GlassPanel {
                        anchors.fill: parent
                        level: GlassPanel.Card
                        radius: Theme.radius.thumb
                        glinted: false
                    }

                    Column {
                        x: Theme.space.lg + Theme.space.xxs
                        y: Theme.space.lg + Theme.space.xxs
                        spacing: Theme.space.md - Theme.space.xxs

                        Styled {
                            look: Theme.type.capBoldLine
                            text: qsTr("Detail island")
                        }
                        Styled {
                            look: Theme.type.capLine
                            color: Theme.colors.textTertiary
                            text: qsTr("Large preview · name · status")
                        }
                        Styled {
                            look: Theme.type.capLine
                            color: Theme.colors.textTertiary
                            text: qsTr("Settings changed in place")
                        }
                        Styled {
                            look: Theme.type.capLine
                            color: Theme.colors.textTertiary
                            text: qsTr("Actions: main button + plain + ⋯")
                        }
                    }
                }
            }
        }
    }

    Component {
        id: settingsTemplate

        Item {
            Template {
                id: settingsBox

                readonly property real squeezedNav: 191.7

                x: 32
                y: 24
                width: 740
                height: 592

                Column {
                    x: Theme.space.md - Theme.space.xxs
                    y: Theme.space.lg + Theme.space.xxs
                    width: settingsBox.squeezedNav - 2 * (Theme.space.md - Theme.space.xxs)

                    SearchField {
                        width: parent.width
                        dense: true
                        placeholderText: qsTr("Search settings")
                    }
                    Item {
                        width: 1
                        height: Theme.space.md - Theme.space.xxs
                    }
                    ListRow {
                        width: parent.width
                        sideNav: true
                        current: true
                        iconName: "monitor"
                        text: qsTr("Category one")
                    }
                    ListRow {
                        width: parent.width
                        sideNav: true
                        iconName: "vol"
                        text: qsTr("Category two")
                    }
                    ListRow {
                        width: parent.width
                        sideNav: true
                        iconName: "keyboard"
                        text: qsTr("Category three")
                    }
                }

                Column {
                    x: settingsBox.squeezedNav + Theme.space.xs + Theme.space.xxs
                    y: Theme.space.xl + Theme.space.xxs
                    width: 740 - x - (Theme.space.xl + Theme.space.xxs)
                    spacing: Theme.space.md

                    Styled {
                        look: Theme.type.title
                        text: qsTr("Category title")
                    }

                    SettingsGroup {
                        width: parent.width
                        title: qsTr("Group")
                        iconName: "monitor"
                        tone: "orange"
                        actions: Button {
                            tone: "ghost"
                            tiny: true
                            iconName: "reset"
                            text: qsTr("Restore defaults")
                        }

                        SettingsRow {
                            width: parent.width
                            title: qsTr("A row with a switch")
                            description: qsTr("Explains the row.")

                            Switch {
                                checked: true
                            }
                        }
                        SettingsRow {
                            width: parent.width
                            title: qsTr("A row with a drop-down")
                            description: qsTr("Explains the row.")
                            phoneMarks: [{ text: qsTr("2 phones set their own") }]

                            Select {
                                Layout.preferredWidth: 180
                                model: [qsTr("Option")]
                            }
                        }
                        SettingsRow {
                            width: parent.width
                            title: qsTr("A row with a number")
                            note: qsTr("The phone runs at 120 Hz now")

                            RowLayout {
                                Layout.preferredWidth: Theme.size.settingControl
                                spacing: Theme.space.md - Theme.space.xxs

                                Slider {
                                    Layout.fillWidth: true
                                    value: 0.55
                                }
                                NumberField {
                                    Layout.preferredWidth: 86
                                    value: 60
                                    unit: "fps"
                                }
                            }
                        }
                    }
                }
            }

            Item {
                x: 800
                y: 60
                width: 448
                height: sheetBody.implicitHeight

                PopupSurface {
                    anchors.fill: parent
                    radius: Theme.radius.xxl
                    blur: Theme.glass.dialogBlur
                }

                Column {
                    id: sheetBody

                    width: parent.width

                    RowLayout {
                        x: Theme.size.dialogPadding
                        width: parent.width - 2 * Theme.size.dialogPadding
                        spacing: Theme.space.md

                        Item {
                            Layout.preferredHeight: Theme.size.dialogHeadTop
                        }
                    }
                    RowLayout {
                        x: Theme.size.dialogPadding
                        width: parent.width - 2 * Theme.size.dialogPadding
                        spacing: Theme.space.md

                        Tile {
                            large: true
                            iconName: "phone"
                            tone: "azure"
                        }
                        Column {
                            Layout.fillWidth: true
                            spacing: Theme.space.xxs

                            Styled {
                                look: Theme.type.dialogTitle
                                text: qsTr("Name of the thing")
                            }
                            Styled {
                                look: Theme.type.smallLine
                                color: Theme.colors.textTertiary
                                text: qsTr("Kind · model or state")
                            }
                        }
                    }
                    Item {
                        width: 1
                        height: Theme.size.dialogHeadBottom + Theme.space.md - Theme.space.xxs
                    }
                    SettingsRow {
                        width: parent.width
                        title: qsTr("A row")
                        divider: false

                        SegmentedControl {
                            small: true
                            model: [qsTr("One"), qsTr("Two"), qsTr("Three")]
                        }
                    }
                    SettingsRow {
                        width: parent.width
                        title: qsTr("Another row")
                        description: qsTr("Explains the row.")
                        divider: true

                        Switch {
                            checked: false
                        }
                    }
                    Item {
                        x: Theme.size.dialogPadding
                        width: parent.width - 2 * Theme.size.dialogPadding
                        height: Theme.size.dialogFootTop + Theme.size.buttonSmall + Theme.size.dialogFootBottom

                        Button {
                            y: Theme.size.dialogFootTop
                            small: true
                            tone: "ghost"
                            text: qsTr("Restore defaults")
                        }
                        Button {
                            anchors.right: parent.right
                            y: Theme.size.dialogFootTop
                            small: true
                            tone: "primary"
                            text: qsTr("Done")
                        }
                    }
                }
            }
        }
    }

    Component {
        id: documentTemplate

        Item {
            Template {
                x: 32
                y: 24
                width: 1216
                height: 552

                Column {
                    x: Theme.space.md
                    y: Theme.space.lg + Theme.space.xxs
                    width: 240 - 2 * Theme.space.md

                    SearchField {
                        width: parent.width
                        dense: true
                        placeholderText: qsTr("Search help")
                    }
                    SectionLabel {
                        leftPadding: Theme.space.md - Theme.space.xxs
                        topPadding: Theme.space.md + Theme.space.xxs
                        bottomPadding: Theme.space.xs
                        text: qsTr("Guides")
                    }
                    ListRow {
                        width: parent.width
                        sideNav: true
                        current: true
                        iconName: "phone"
                        tileTone: "azure"
                        text: qsTr("Connect a phone")
                    }
                    Item {
                        x: 22
                        width: parent.width - 22
                        height: sections.implicitHeight

                        Rectangle {
                            width: Theme.size.stroke
                            height: parent.height
                            color: Theme.glass.divider
                        }

                        Column {
                            id: sections

                            x: Theme.space.md - Theme.space.xxs

                            Repeater {
                                model: [qsTr("Turn on USB debugging"), qsTr("Allow this computer"), qsTr("Wireless debugging")]

                                delegate: Styled {
                                    required property string modelData
                                    required property int index

                                    topPadding: Theme.space.xs + Theme.size.stroke
                                    bottomPadding: Theme.space.xs + Theme.size.stroke
                                    look: Theme.type.cap
                                    color: index === 0 ? Theme.colors.accentText : Theme.colors.textSecondary
                                    text: modelData
                                }
                            }
                        }
                    }
                }

                Column {
                    x: 240 + 60
                    y: 28
                    width: 1216 - 240 - 120

                    Cap {
                        text: qsTr("Help › Guides")
                    }
                    Styled {
                        topPadding: Theme.space.xs + Theme.space.xxs
                        look: Theme.type.display
                        text: qsTr("Connect a phone")
                    }
                    Styled {
                        topPadding: Theme.space.lg
                        bottomPadding: Theme.space.lg
                        width: parent.width
                        wrapMode: Text.Wrap
                        look: Theme.type.lead
                        color: Theme.colors.textSecondary
                        text: qsTr("Connect the phone to the computer with a cable or over the same Wi-Fi.")
                    }
                    Placeholder {
                        width: parent.width
                        height: 180
                        text: qsTr("Illustration panel")
                    }
                    Row {
                        topPadding: Theme.space.md + Theme.space.xxs
                        spacing: Theme.space.md - Theme.space.xxs

                        Rectangle {
                            width: 22
                            height: 22
                            radius: width / 2
                            color: Theme.colors.accent

                            Text {
                                anchors.centerIn: parent
                                textFormat: Text.PlainText
                                text: "1"
                                color: Theme.colors.knob
                                font: Theme.type.badge.font
                            }
                        }
                        Styled {
                            anchors.verticalCenter: parent.verticalCenter
                            look: Theme.type.groupTitle
                            text: qsTr("Turn on the developer options")
                        }
                    }
                }
            }
        }
    }

    Component {
        id: workbenchTemplate

        Item {
            Item {
                x: 32
                y: 24
                width: 1216
                height: 552
                layer.enabled: true
                layer.effect: MultiEffect {
                    maskEnabled: true
                    maskSource: deskShape
                }

                Rectangle {
                    anchors.fill: parent
                    color: Theme.glass.desk
                }

                Workbench {
                    anchors.fill: parent
                    leftOpen: true
                    leftSize: 236
                    barContent: RowLayout {
                        anchors.fill: parent
                        spacing: Theme.space.sm

                        Tile {
                            small: true
                            iconName: "layers"
                        }
                        Styled {
                            look: Theme.type.bodyBold
                            text: qsTr("Profile name")
                        }
                        Cap {
                            text: qsTr("Saved")
                        }
                        Item {
                            Layout.fillWidth: true
                        }
                        SegmentedControl {
                            small: true
                            model: [{ text: qsTr("Picture"), icon: "image" }, { text: qsTr("Logic"), icon: "workflow" },
                                    { text: qsTr("Vision"), icon: "scan" }]
                        }
                        Item {
                            Layout.fillWidth: true
                        }
                        ToolbarButton {
                            iconName: "undo"
                        }
                        ToolbarButton {
                            iconName: "redo"
                        }
                        ToolbarButton {
                            iconName: "flask"
                            showText: true
                            text: qsTr("Test play")
                        }
                        Button {
                            small: true
                            text: qsTr("Save")
                        }
                        Button {
                            small: true
                            tone: "primary"
                            text: qsTr("Done")
                        }
                    }
                    leftContent: SectionLabel {
                        leftPadding: Theme.space.md + Theme.space.xxs
                        topPadding: Theme.space.md
                        text: qsTr("Left island")
                    }
                    centerContent: SectionLabel {
                        leftPadding: Theme.space.md + Theme.space.xxs
                        topPadding: Theme.space.md
                        text: qsTr("Center island: picture or canvas")
                    }
                    sidebarContent: SectionLabel {
                        leftPadding: Theme.space.md + Theme.space.xxs
                        topPadding: Theme.space.md
                        text: qsTr("Right island")
                    }
                }
            }

            Rectangle {
                id: deskShape

                x: 32
                y: 24
                width: 1216
                height: 552
                radius: Theme.radius.lg
                visible: false
                layer.enabled: true
            }
        }
    }

    Component {
        id: dialogTemplate

        Item {
            StillDialog {
                x: 80
                y: 50
                width: 480
                iconName: "layers"
                tone: "orange"
                title: qsTr("The title says what will happen")
                subtitle: qsTr("The subtitle only names the thing: Pixel 8 Pro · 2400 × 1080")
                body: qsTr("A sentence or two with only what you need to decide.")
                secondary: qsTr("Secondary, bottom left")
                secondaryIcon: "folder"
                reject: qsTr("Cancel")
                accept: qsTr("Main action")
            }

            StillDialog {
                x: 640
                y: 50
                width: 520
                iconName: "alert"
                tone: "danger"
                title: qsTr("Overwrite F Pick up.gsbp?")
                subtitle: qsTr("F Pick up.gsbp · changed in an outside editor")
                body: qsTr("The changes made outside will be lost.")
                reject: qsTr("Cancel")
                accept: qsTr("Overwrite")
                danger: true
            }
        }
    }

    Component {
        id: stateSheet

        Item {
            id: quarters

            readonly property real cell: (1216 - 3 * 18) / 4

            Template {
                x: 32
                y: 28
                width: quarters.cell
                height: 480

                Column {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 150
                    spacing: Theme.space.md

                    Tile {
                        anchors.horizontalCenter: parent.horizontalCenter
                        huge: true
                        iconName: "phone"
                    }
                    Styled {
                        anchors.horizontalCenter: parent.horizontalCenter
                        look: Theme.type.sub
                        text: qsTr("No phone yet")
                    }
                    Button {
                        anchors.horizontalCenter: parent.horizontalCenter
                        small: true
                        tone: "primary"
                        iconName: "plus"
                        text: qsTr("Add a device")
                    }
                }
            }

            Template {
                x: 32 + quarters.cell + 18
                y: 28
                width: quarters.cell
                height: 480

                Column {
                    x: 18
                    y: 18
                    width: parent.width - 36
                    spacing: Theme.space.md

                    Repeater {
                        model: 3

                        delegate: Card {
                            width: parent.width
                            padding: 14

                            Column {
                                width: parent.width

                                Skeleton {
                                    width: parent.width
                                    height: 72
                                }
                                Item {
                                    width: 1
                                    height: Theme.space.md
                                }
                                Skeleton {
                                    width: parent.width * 0.7
                                    height: 12
                                }
                                Item {
                                    width: 1
                                    height: Theme.space.sm
                                }
                                Skeleton {
                                    width: parent.width * 0.4
                                    height: 12
                                }
                            }
                        }
                    }
                }
            }

            Template {
                x: 32 + 2 * (quarters.cell + 18)
                y: 28
                width: quarters.cell
                height: 480

                InlineAlert {
                    x: 18
                    y: 18
                    width: parent.width - 36
                    tone: "bad"
                    title: qsTr("This profile cannot be read")
                    detail: qsTr("Line 12 has a comma too many.")
                    actionText: qsTr("Show in folder")
                }
            }

            Template {
                x: 32 + 3 * (quarters.cell + 18)
                y: 28
                width: quarters.cell
                height: 480

                Column {
                    width: 56
                    topPadding: Theme.space.md
                    spacing: Theme.space.sm

                    Repeater {
                        model: ["phone", "layers", "bot", "puzzle"]

                        delegate: ToolbarButton {
                            required property string modelData
                            required property int index

                            anchors.horizontalCenter: parent.horizontalCenter
                            iconName: modelData
                            selected: index === 0
                        }
                    }
                }

                Column {
                    x: 56
                    y: 14
                    width: parent.width - 56 - Theme.space.md
                    spacing: Theme.space.md - Theme.space.xxs

                    Placeholder {
                        width: parent.width
                        height: 180
                        text: qsTr("The lead fills a row")
                    }
                    Placeholder {
                        width: parent.width
                        height: 110
                        text: qsTr("Card")
                    }
                    Placeholder {
                        width: parent.width
                        height: 110
                        text: qsTr("Card")
                    }
                }
            }
        }
    }

    Component {
        id: motion

        Column {
            x: 32
            y: 28
            width: 1216

            Lbl {
                text: qsTr("Every motion (time runs left to right)")
            }

            Repeater {
                model: [
                    [qsTr("Rail selection"), qsTr("Slides to the new item, spring smooth 340"), [0, 25, 60, 85, 100]],
                    [qsTr("Segment and tab slider"), qsTr("Spring smooth 340, overshoot 1.25"), [0, 40, 80, 108, 100]],
                    [qsTr("A dialog appears"), qsTr("0.94 → 1, bouncy 420; leaves at base 200"), [0, 50, 90, 104, 100]],
                    [qsTr("Assistant bubble → card"), qsTr("Grows out of the bubble, bouncy 420; folds back in 240"), [0, 30, 70, 102, 100]],
                    [qsTr("Toast"), qsTr("Slides in from below at snappy 240, stays 6 seconds"), [0, 55, 90, 100, 100]],
                    [qsTr("Card hover"), qsTr("Only the fill and the shadow change, fast 120"), [0, 100, 100, 100, 100]],
                    [qsTr("Press"), qsTr("Shrinks to 0.96 and springs back, fast 120"), [100, 96, 98, 100, 100]]
                ]

                delegate: Item {
                    id: motionRow

                    required property var modelData
                    readonly property real frame: (1216 - 160 - 5 * 10) / 5

                    width: 1216
                    height: 64 + 2 * 10 + Theme.size.stroke

                    Rectangle {
                        width: parent.width
                        height: Theme.size.stroke
                        color: Theme.glass.divider
                    }

                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        width: 160

                        Styled {
                            look: Theme.type.label
                            text: motionRow.modelData[0]
                        }
                        Cap {
                            width: parent.width
                            wrapMode: Text.Wrap
                            text: motionRow.modelData[1]
                        }
                    }

                    Repeater {
                        model: motionRow.modelData[2]

                        delegate: Rectangle {
                            id: frameCell

                            required property real modelData
                            required property int index

                            x: 160 + 10 + index * (motionRow.frame + 10)
                            y: Theme.size.stroke + 10
                            width: motionRow.frame
                            height: 64
                            radius: Theme.radius.thumb
                            color: Theme.glass.well
                            clip: true

                            Rectangle {
                                x: Theme.space.md
                                y: 22
                                width: Math.max(0.06, frameCell.modelData / 100 * 0.8) * frameCell.width
                                height: 20
                                radius: height / 2
                                gradient: Gradient {
                                    orientation: Gradient.Horizontal

                                    GradientStop {
                                        position: 0
                                        color: Theme.alpha(Theme.colors.accent, 0.25)
                                    }
                                    GradientStop {
                                        position: 1
                                        color: Theme.alpha(Theme.colors.accent, 0.75)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Component {
        id: flow

        Item {
            Repeater {
                model: [[24, 24, 0], [656, 24, 5], [24, 436, 10], [656, 436, 15]]

                delegate: FlowWindow {
                    required property var modelData

                    x: modelData[0]
                    y: modelData[1]
                    seed: 1
                    pinnedTime: modelData[2]
                    label: qsTr("%1 s").arg(modelData[2])
                }
            }
        }
    }

    Component {
        id: seeds

        Item {
            Repeater {
                model: [[24, 24, 1], [656, 24, 2], [24, 436, 3], [656, 436, 4]]

                delegate: FlowWindow {
                    required property var modelData

                    x: modelData[0]
                    y: modelData[1]
                    seed: modelData[2]
                    pinnedTime: 0
                    label: qsTr("Seed %1").arg(modelData[2])
                }
            }
        }
    }
}
