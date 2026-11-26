import QtQuick
import GameScrcpy.Theme
import GameScrcpy.Controls
import GameScrcpy.Icons

Item {
    id: card

    property var progress: ({})

    readonly property bool shown: progress.running !== undefined
    readonly property bool running: progress.running === true
    readonly property bool measured: progress.medianMs !== undefined
    readonly property bool overRange: progress.overRange === true
    readonly property real slowAfterSeconds: Math.round((progress.slowAfterMs ?? 0) / 100) / 10
    readonly property string tone: running ? "azure" : overRange ? "amber" : measured ? "teal" : "amber"
    readonly property string headline: {
        if (running)
            return qsTr("Measuring the real latency: press keys or tap the picture as usual")
        if (overRange)
            return qsTr("Real latency over %1 s").arg(card.slowAfterSeconds)
        if (measured)
            return qsTr("Real latency %1 ms").arg(Math.round(progress.medianMs))
        if (progress.refused === true)
            return qsTr("This phone does not allow touch dots, so the real latency cannot be measured")
        if ((progress.missed ?? 0) > (progress.measured ?? 0) + (progress.slow ?? 0))
            return qsTr("The touch dots could not be seen; try keys over darker parts of the picture")
        return qsTr("Too few presses to measure")
    }
    readonly property string detail: {
        if (running)
            return qsTr("%1 of %2").arg((progress.measured ?? 0) + (progress.slow ?? 0)).arg(progress.target ?? 0)
        if (overRange)
            return qsTr("%1 of %2 presses were slower than %3 s").arg(progress.slow ?? 0)
                .arg((progress.slow ?? 0) + (progress.measured ?? 0)).arg(card.slowAfterSeconds)
        if (measured)
            return (progress.slow ?? 0) > 0
                    ? qsTr("Median of %1 · %2–%3 ms · %4 slower than %5 s").arg(progress.samples)
                      .arg(Math.round(progress.lowMs)).arg(Math.round(progress.highMs)).arg(progress.slow)
                      .arg(card.slowAfterSeconds)
                    : qsTr("Median of %1 · %2–%3 ms").arg(progress.samples)
                      .arg(Math.round(progress.lowMs)).arg(Math.round(progress.highMs))
        if ((progress.slow ?? 0) > 0)
            return qsTr("%1 of %2 presses were slower than %3 s").arg(progress.slow ?? 0)
                .arg((progress.slow ?? 0) + (progress.measured ?? 0)).arg(card.slowAfterSeconds)
        return ""
    }
    readonly property real widest: parent ? Math.min(Theme.size.latencyCard, parent.width - 2 * Theme.space.sm)
                                          : Theme.size.latencyCard

    signal stopRequested()
    signal againRequested()
    signal dismissed()

    visible: shown
    implicitWidth: widest
    implicitHeight: Math.max(Theme.size.latencyCardHeight, texts.implicitHeight + 2 * (Theme.space.sm + Theme.space.xxs))
    width: implicitWidth
    height: implicitHeight

    Accessible.role: Accessible.AlertMessage
    Accessible.name: [headline, detail].filter(part => part !== "").join(" · ")

    PopupSurface {
        anchors.fill: parent
        radius: Theme.radius.lg
    }

    Tile {
        id: badge

        x: Theme.space.md
        anchors.verticalCenter: parent.verticalCenter
        small: true
        iconName: card.running ? "gauge" : card.measured && !card.overRange ? "okc" : "alert"
        tone: card.tone
    }

    Column {
        id: texts

        anchors.left: badge.right
        anchors.leftMargin: Theme.space.sm + Theme.space.xxs
        anchors.right: actions.left
        anchors.rightMargin: Theme.space.sm
        anchors.verticalCenter: parent.verticalCenter

        Text {
            objectName: "headline"
            width: parent.width
            textFormat: Text.PlainText
            text: card.headline
            color: Theme.colors.textPrimary
            font: Theme.type.label.figures
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }

        Text {
            objectName: "detail"
            width: parent.width
            visible: text !== ""
            textFormat: Text.PlainText
            text: card.detail
            elide: Text.ElideRight
            color: Theme.colors.textTertiary
            font: Theme.type.cap.figures
        }
    }

    Row {
        id: actions

        anchors.right: parent.right
        anchors.rightMargin: Theme.space.md
        anchors.verticalCenter: parent.verticalCenter
        spacing: Theme.space.xxs

        Button {
            objectName: "action"
            anchors.verticalCenter: parent.verticalCenter
            tone: "ghost"
            tiny: true
            text: card.running ? qsTr("Stop") : qsTr("Measure again")
            focusPolicy: Qt.NoFocus
            onClicked: card.running ? card.stopRequested() : card.againRequested()
        }

        Button {
            objectName: "dismiss"
            anchors.verticalCenter: parent.verticalCenter
            tone: "ghost"
            tiny: true
            iconName: "x"
            description: qsTr("Close")
            focusPolicy: Qt.NoFocus
            onClicked: card.dismissed()
        }
    }
}
