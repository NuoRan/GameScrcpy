# Guided tours

The first time GameScrcpy starts, a tour of the whole program plays by itself: 14 steps in five chapters (Getting started, Keys, Logic, More, Done). Everything dims except the place it is talking about, the card has a picture, and under it are the chapter and the dots, **Back**, **Later** and **Skip this step**. The step about connecting a phone moves on only when you click it (it can be skipped too). The last step opens the **Tour contents**, which starts any chapter again.

- Keyboard: <kbd>←</kbd> and <kbd>→</kbd> step through, <kbd>Esc</kbd> leaves, <kbd>T</kbd> opens the tour contents.
- **Later** does not count as seen: the next start asks again, and after the second **Later** it stops asking, still openable from here.
- A step about something that is not there, such as a phone when none is connected, turns into a card in the middle instead of waiting.
- With Reduce motion on in Settings, the lit place and the card no longer slide; they only fade.

After that, the first time you open a part of GameScrcpy, a shorter tour of that page plays: everything dims except the place it is talking about, and a card next to it says what it is and how to use it, with the shortcut when there is one. While the whole tour is running, page tours do not start.

- The card has **Back**, **Next** and **Skip** at the bottom, and the dots show how far you are. Press **Next** when you have read a step; where a step asks you to do something (such as dragging a component onto the picture), doing it moves on too.
- Esc skips as well. A tour you finished or skipped does not come back by itself.
- Each part has its own tour, remembered on its own: finishing or skipping one does not touch the others.
- A step about something that is not there, such as no phone connected, an empty list, or a toolbar so narrow that the button went into More, is left out.

## Replay a tour

The whole tour starts again at any chapter:

- [Getting started](action:tour:welcome:0)
- [Keys](action:tour:welcome:1)
- [Logic](action:tour:welcome:2)
- [More](action:tour:welcome:3)
- [Done](action:tour:welcome:4)

The tours of each page:

- [Devices](action:tour:devices)
- [The mirror window](action:tour:mirror)
- [The key mapping editor](action:tour:keymap)
- [The logic view](action:tour:logic)
- [Profiles](action:tour:profiles)
- [Tasks](action:tour:tasks)
- [Extensions](action:tour:extensions)
- [Settings](action:tour:settings)
- [The AI assistant](action:tour:assistant)

The devices, profiles, tasks, extensions and settings tours start right away. A mirror window, the key mapping editor and the logic view need a phone first, and the AI assistant needs its card open, so their tours play the next time you open one of them.

Or bring them all back at once: [Replay every tour](action:tour:all).

> [!TIP]
> While a tour is showing, clicks outside the lit place go nowhere on purpose. Press **Skip**, or Esc, to get rid of it.

## Tours from extensions {#extension-tours}

Extensions can bring tours too, about what they add to the interface. Some play once by themselves after you turn the extension on; to watch one again, open the extension's **Details** on the **Extensions** page and choose "Tour: …". While the extension is off, its tours cannot play.
