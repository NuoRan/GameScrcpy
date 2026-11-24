# Serial board (serial-board)

[简体中文](README.md) · English

A Serial board page in the main window's left bar: choose a serial port and its baud rate, then read what the board sends line by line, send a line back, and turn the DTR and RTS lines on and off (`hardware.request` / `open` / `onData` / `write` / `setSignals`).

## Files

| File | Contents |
|:--|:--|
| `manifest.json` | An app script and a main window page; the permission `hardware` |
| `src/main.ts` | Choosing the port, opening and closing it, reading and writing, DTR and RTS, and drawing the page |
| `tsconfig.json` | For `gs check` and your editor |

## Try it

1. `gs validate examples\extensions\serial-board`, `gs check examples\extensions\serial-board`.
2. `gs pack examples\extensions\serial-board -o serial-board.gsext`, then "Install from file…" on the Extensions page; turn it on and allow the permission `hardware`.
3. Plug an Arduino, or a USB-to-serial board such as CH340 or CP2102, into the computer; Device Manager shows it on a COM port.
4. The left bar has a Serial board page. Choose "Choose serial ports…" and tick the board in the dialog: an extension can open only the devices the user ticked, and the ticks are kept for the whole extension.
5. Pick the speed the board's program uses under "Baud rate" (115200 below; pick 9600 when the program says 9600) and choose "Open". The page says "Open … at … baud".
6. What the board sends appears line by line under "Received", the last 100 lines only. Type a line under "Send" and choose "Send" (with "End the line" on, a `\r\n`, a carriage return and a line feed, is added at the end) and the board receives it. "Clear" empties what was received.
7. "DTR" and "RTS" change those two control lines at any time; while the port is closed, the values are used when it next opens.
8. When the board is unplugged, fails, or the permission is taken back, the top of the page says "Disconnected: …"; "Close" brings it back to "Not open".

A board can run an echo program that sends every line it receives straight back:

```cpp
void setup() {
  Serial.begin(115200);
  Serial.println("serial-board ready");
}

void loop() {
  if (Serial.available() > 0) {
    String line = Serial.readStringUntil('\n');
    Serial.print("echo: ");
    Serial.println(line);
  }
}
```

For another baud rate, change `Serial.begin` and "Baud rate" on the page alike. Without a board, a USB-to-serial board with TX and RX tied together sends a line back to itself (with "End the line" on, so that a whole line goes out).

## How it works

- "Choose serial ports…" calls `hardware.request({ kind: "serial" })`; GameScrcpy lists the connected serial ports for the user to tick. `hardware.list()` gives the allowed ones, which is what the "Port" choice shows; one that is not connected is written as "… (not connected)". A device that was not ticked cannot be opened (`GS-API-081`).
- "Open" uses `hardware.open(id, { baudRate, dtr, rts, scope: "logic" })`. An event handler is a task, and a device opened without `scope` closes when that task ends, which would drop the port right after the click; with `"logic"` it stays open until `close()`, the device goes away, or the logic stops or reloads. A serial port is exclusive: one port can be open only once in GameScrcpy, and while another program holds it, opening fails (`GS-API-083`) with the reason at the top of the page.
- On data, `onData` decodes the bytes as UTF-8 and splits them into lines: `\n`, `\r\n` and a lone `\r` all end a line, and a line that is too long is cut. Incomplete UTF-8 bytes at the end of one piece are kept for the next one, so a character split between two pieces does not turn into garbage.
- "Send" writes the line of text with `write` (with "End the line" on, a `\r\n` is added); "DTR" and "RTS" call `setSignals({ dtr, rts })`.
- When the device closes by itself, `onClose` gives the `reason` (unplugged, failed, or the permission was taken back), and the page says "Disconnected: …".
- The click handler of "Open" returns as soon as the port is open; "Close" calls `device.close()`. When the logic stops or the script reloads, GameScrcpy runs the task-scope cleanup first and then the logic-scope one, so this port closes then too and does not stay in the program.
- The baud rate and the port last chosen are kept in `store` across restarts; DTR and RTS start on again every time.

## Problems

- **"GS-API-083" when opening**: another program holds the serial port. A serial monitor, a vendor's flashing tool or another extension with the same port open does that, and the top of the page shows the reason Windows gave. Close that program and choose "Open" again.
- **Garbage instead of text**: the two sides use different baud rates. Set "Baud rate" to the one in the board's `Serial.begin` (9600 and 115200 are the common ones), close and open again.
- **The board is not in the list**: it is not plugged in well, its driver is missing (old chips need the vendor's driver), or it was not connected when "Choose serial ports…" was opened. Plug it in until Device Manager shows a name such as "USB-SERIAL CH340 (COMx)", then try again.
- **"Disconnected" right after opening**: the board was unplugged, reset, or does not get enough power; plug it in and choose "Open" again.
- **Nothing comes back**: TX and RX are crossed the wrong way (the board's TX goes to the adapter's RX and the other way round), or the board's program does not read the port.
