pragma ComponentBehavior: Bound

import QtQuick

QtObject {
    id: script

    readonly property string gettingStarted: qsTr("Getting started")
    readonly property string keysChapter: qsTr("Keys")
    readonly property string logicChapter: qsTr("Logic")
    readonly property string moreChapter: qsTr("More")
    readonly property string doneChapter: qsTr("Done")

    readonly property var steps: [
        {
            chapter: script.gettingStarted,
            chapterKey: "getting-started",
            centered: true,
            art: "welcome",
            title: qsTr("Welcome to GameScrcpy"),
            text: qsTr("In three minutes this tour goes through the main parts: connecting a phone, mirroring it, the "
                       + "keys, blueprint logic, tasks, extensions and the assistant."),
            tip: qsTr("Esc leaves the tour at any time, and Help › Tours starts it again from any chapter."),
            next: qsTr("Start the tour")
        },
        {
            chapter: script.gettingStarted,
            chapterKey: "getting-started",
            page: 0,
            target: "nav-devices",
            title: qsTr("The devices page"),
            text: qsTr("Every phone you connect gets a card here, sorted by state: online, reconnecting and not "
                       + "authorized each look different."),
            tip: qsTr("One computer can drive several phones at once; Grid puts them side by side.")
        },
        {
            chapter: script.gettingStarted,
            chapterKey: "getting-started",
            page: 0,
            target: "devices-pair",
            art: "connect",
            waitForClick: true,
            title: qsTr("Connect a phone"),
            text: qsTr("Plug the phone in with a USB cable and turn on USB debugging on the phone: it shows up here "
                       + "by itself. With no cable at hand, click Wireless pairing and type the code the phone shows."),
            tip: qsTr("The phone asks once whether to allow USB debugging from this computer: tap Allow.")
        },
        {
            chapter: script.gettingStarted,
            chapterKey: "getting-started",
            page: 0,
            target: "devices-card",
            title: qsTr("A phone card"),
            text: qsTr("The card says how the phone is connected, its resolution and frame rate, the delay, and which "
                       + "key mapping profile it uses."),
            tip: qsTr("The menu on the card has apps, files, screenshots, restarting and ending a wireless connection.")
        },
        {
            chapter: script.gettingStarted,
            chapterKey: "getting-started",
            page: 0,
            target: "devices-mirror",
            art: "click",
            title: qsTr("Start mirroring"),
            text: qsTr("Mirroring opens the phone's screen on this computer, and the mouse and the keyboard work the "
                       + "phone as touches."),
            tip: qsTr("Double-clicking a card mirrors too, and F11 makes the mirror window full screen.")
        },
        {
            chapter: script.keysChapter,
            chapterKey: "keys",
            page: 1,
            target: "profiles-list",
            art: "keys",
            title: qsTr("How the keys work"),
            text: qsTr("In the mirror window, W, A, S and D push the walking stick, F fires and Space jumps: a key "
                       + "press becomes a finger on that spot of the phone's screen."),
            tip: qsTr("Tab hides the key hints for a moment while you play.")
        },
        {
            chapter: script.keysChapter,
            chapterKey: "keys",
            page: 1,
            target: "profiles-new",
            title: qsTr("Put the keys where you want them"),
            text: qsTr("F12 in the mirror window opens the key mapping editor: drag a component onto the game's button "
                       + "and press the key that should press it."),
            tip: qsTr("Resting the pointer on a component says what it does.")
        },
        {
            chapter: script.keysChapter,
            chapterKey: "keys",
            page: 1,
            target: "profiles-card",
            title: qsTr("Profiles"),
            text: qsTr("A set of keys with its logic is a profile. Each phone can use a different one, and the profile "
                       + "linked to a game comes on by itself when that game is in front."),
            tip: qsTr("A profile is one file: export it to share it, or import one a friend sent.")
        },
        {
            chapter: script.logicChapter,
            chapterKey: "logic",
            page: 1,
            target: "profiles-more",
            art: "blueprint",
            title: qsTr("Blueprint logic"),
            text: qsTr("When a key should do more, such as look for a picture before it taps, its blueprint says so: "
                       + "every key has one, and it opens with the press and the release already in place."),
            tip: qsTr("TypeScript scripts see the same events, so logic and scripts work together.")
        },
        {
            chapter: script.logicChapter,
            chapterKey: "logic",
            page: 2,
            target: "nav-tasks",
            title: qsTr("Tasks"),
            text: qsTr("A task is automation that runs when you say or on a schedule: checking in every morning at "
                       + "eight, farming a level while you are away."),
            tip: qsTr("A running task shows its progress in the corner of the window and stops when you say so.")
        },
        {
            chapter: script.moreChapter,
            chapterKey: "more",
            page: 3,
            target: "nav-extensions",
            title: qsTr("Extensions"),
            text: qsTr("Extensions bring new components, blueprint blocks, picture models and hardware support; what "
                       + "one may do is listed before you turn it on."),
            tip: qsTr("Extensions that carry local code are checked before they may run.")
        },
        {
            chapter: script.moreChapter,
            chapterKey: "more",
            page: 3,
            target: "corner",
            art: "assistant",
            title: qsTr("The assistant"),
            text: qsTr("Ask it when a part is unclear or broken, or to write logic for you: it thinks, then looks, "
                       + "then acts, shows every step of it and asks before it changes anything."),
            tip: qsTr("Settings › Assistant can open the assistant in a window of its own.")
        },
        {
            chapter: script.moreChapter,
            chapterKey: "more",
            page: 4,
            target: "nav-settings",
            title: qsTr("Settings"),
            text: qsTr("Picture quality, delay, shortcuts, the look and the assistant's model are all in Settings, and "
                       + "a change takes effect at once."),
            tip: qsTr("The search box at the top finds a setting by its name.")
        },
        {
            chapter: script.doneChapter,
            chapterKey: "done",
            centered: true,
            art: "welcome",
            title: qsTr("That's the tour"),
            text: qsTr("You have met the main parts. Contents goes back to any chapter, and the assistant answers the "
                       + "rest."),
            tip: qsTr("The Help page explains each part in words and pictures."),
            next: qsTr("Done"),
            finish: true
        }
    ]
}
