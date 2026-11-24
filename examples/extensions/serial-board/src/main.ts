type Decoded = { readonly text: string; readonly rest: number[] };

const page = ui.panel("board");
const rates = [9600, 115200];
const mostLines = 100;
const mostLine = 400;
const mostText = 3800;

const savedBaud = store.get("baud");
const savedPort = store.get("port");

let baudRate = typeof savedBaud === "number" && rates.includes(savedBaud) ? savedBaud : 115200;
let chosen = typeof savedPort === "string" ? savedPort : "";
let allowed: HardwareInfo[] = [];
let port: SerialDevice | null = null;
let opening = false;
let problem = "";
let ended = "";
let notice = "";
let lines: string[] = [];
let pendingLine = "";
let pendingBytes: number[] = [];
let swallowLineFeed = false;
let draft = "";
let appendNewline = store.get("newline") !== false;
let dtr = true;
let rts = true;

function errorText(error: unknown): string {
    return error instanceof Error ? error.message : String(error);
}

function serialPorts(): HardwareInfo[] {
    try {
        return hardware.list().filter((each) => each.kind === "serial");
    } catch (error) {
        problem = errorText(error);
        return [];
    }
}

function refreshAllowed(): void {
    allowed = serialPorts();
    if (!allowed.some((each) => each.id === chosen)) {
        const first = allowed.find((each) => each.present !== false) ?? allowed[0];
        chosen = first === undefined ? "" : first.id;
    }
}

function shownName(): string {
    if (port !== null) {
        return port.name;
    }
    const listed = allowed.find((each) => each.id === chosen);
    return listed === undefined ? "" : listed.name;
}

function decodeUtf8(bytes: readonly number[]): Decoded {
    let text = "";
    let at = 0;
    while (at < bytes.length) {
        const first = bytes[at];
        const size = first < 0x80 ? 1
            : (first & 0xe0) === 0xc0 ? 2
            : (first & 0xf0) === 0xe0 ? 3
            : (first & 0xf8) === 0xf0 ? 4 : 0;
        if (size === 0) {
            text += "\ufffd";
            at += 1;
            continue;
        }
        if (at + size > bytes.length) {
            break;
        }
        let code = size === 1 ? first : first & (0xff >> (size + 1));
        let good = true;
        for (let index = 1; index < size; index += 1) {
            const next = bytes[at + index];
            good = good && (next & 0xc0) === 0x80;
            code = (code << 6) | (next & 0x3f);
        }
        if (!good || code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff)) {
            text += "\ufffd";
            at += 1;
            continue;
        }
        text += String.fromCodePoint(code);
        at += size;
    }
    return { text, rest: bytes.slice(at) };
}

function keep(line: string): void {
    lines.push(line.length > mostLine ? `${line.slice(0, mostLine)}…` : line);
    if (lines.length > mostLines) {
        lines.splice(0, lines.length - mostLines);
    }
}

function fed(text: string): void {
    for (const character of text) {
        if (character === "\n" && swallowLineFeed) {
            swallowLineFeed = false;
            continue;
        }
        swallowLineFeed = false;
        if (character === "\n" || character === "\r") {
            keep(pendingLine);
            pendingLine = "";
            swallowLineFeed = character === "\r";
        } else {
            pendingLine += character;
            if (pendingLine.length >= mostLine) {
                keep(pendingLine);
                pendingLine = "";
            }
        }
    }
}

function received(data: Uint8Array): void {
    const { text, rest } = decodeUtf8(pendingBytes.concat(Array.from(data)));
    pendingBytes = rest;
    fed(text);
    draw();
}

function transcript(): string {
    const rows = pendingLine === "" ? lines : [...lines, pendingLine];
    const shown: string[] = [];
    let size = 0;
    for (let at = rows.length - 1; at >= 0; at -= 1) {
        const added = rows[at].length + (shown.length === 0 ? 0 : 1);
        if (size + added > mostText) {
            break;
        }
        shown.unshift(rows[at]);
        size += added;
    }
    const text = shown.join("\n");
    return text.length > mostText ? text.slice(text.length - mostText) : text;
}

async function requestPorts(): Promise<void> {
    try {
        await hardware.request({ kind: "serial" });
        problem = "";
        notice = "";
        refreshAllowed();
        if (chosen !== "") {
            store.set("port", chosen);
        }
    } catch (error) {
        problem = errorText(error);
    }
    draw();
}

function disconnected(reason: string, message: string): void {
    ended = reason === "removed" ? "the device was unplugged"
        : reason === "forgotten" ? "the permission to use it was taken back"
        : "Windows reported an error";
    problem = message;
    port = null;
    draw();
}

async function openPort(): Promise<void> {
    if (port !== null || opening) {
        return;
    }
    if (chosen === "") {
        notice = "Choose a serial port first.";
        draw();
        return;
    }
    opening = true;
    problem = "";
    ended = "";
    notice = "";
    draw();
    try {
        const made = await hardware.open(chosen, { baudRate, dtr, rts, scope: "logic" });
        if (made.kind !== "serial") {
            await made.close();
            throw new Error("the device is not a serial port");
        }
        port = made;
        lines = [];
        pendingLine = "";
        pendingBytes = [];
        swallowLineFeed = false;
        made.onData(({ data }) => received(data));
        made.onClose(({ reason, message }) => disconnected(reason, message));
    } catch (error) {
        problem = errorText(error);
    }
    opening = false;
    draw();
}

async function closePort(): Promise<void> {
    const device = port;
    port = null;
    draw();
    try {
        if (device !== null) {
            await device.close();
        }
        problem = "";
    } catch (error) {
        problem = errorText(error);
    }
    draw();
}

async function send(): Promise<void> {
    const device = port;
    if (device === null) {
        return;
    }
    if (draft === "") {
        notice = "Type something to send.";
        draw();
        return;
    }
    try {
        await device.write(appendNewline ? `${draft}\r\n` : draft);
        problem = "";
        notice = "";
    } catch (error) {
        problem = errorText(error);
    }
    draw();
}

async function signals(): Promise<void> {
    const device = port;
    if (device === null) {
        return;
    }
    try {
        await device.setSignals({ dtr, rts });
        problem = "";
    } catch (error) {
        problem = errorText(error);
    }
    draw();
}

function clearReceived(): void {
    lines = [];
    pendingLine = "";
    pendingBytes = [];
    swallowLineFeed = false;
    draw();
}

function draw(): void {
    const open = port !== null;
    const status = open
        ? `Open ${shownName()} at ${baudRate} baud`
        : ended !== ""
            ? `Disconnected: ${ended}`
            : chosen === "" ? "No serial port chosen" : "Not open";
    const message = problem !== "" ? problem : notice;
    const options = allowed.map((each) => ({
        id: each.id,
        title: each.present === false ? `${each.name} (not connected)` : each.name,
    }));
    const rows = transcript();
    const children: UiNode[] = [
        {
            type: "text",
            style: "heading",
            tone: open ? "good" : ended !== "" || problem !== "" ? "bad" : "muted",
            text: status,
        },
    ];
    if (message !== "") {
        children.push({ type: "text", style: "caption", tone: problem !== "" ? "bad" : "warn", text: message });
    }
    const ports: UiNode[] = [
        { type: "button", id: "choose", title: "Choose serial ports…", icon: "usb" },
    ];
    if (options.length === 0) {
        ports.push({ type: "text", style: "caption", tone: "muted", text: "No serial port is allowed yet." });
    } else {
        ports.push({ type: "choice", id: "port", title: "Port", options, value: chosen, enabled: !open });
    }
    children.push({ type: "row", children: ports });
    children.push({
        type: "row",
        children: [
            {
                type: "choice",
                id: "baud",
                title: "Baud rate",
                options: rates.map((rate) => ({ id: String(rate), title: String(rate) })),
                value: String(baudRate),
                enabled: !open,
            },
            {
                type: "button",
                id: "open",
                title: opening ? "Opening…" : "Open",
                style: "primary",
                enabled: !open && !opening && chosen !== "",
            },
            { type: "button", id: "close", title: "Close", enabled: open },
        ],
    });
    children.push({
        type: "row",
        children: [
            { type: "toggle", id: "dtr", title: "DTR", value: dtr },
            { type: "toggle", id: "rts", title: "RTS", value: rts },
        ],
    });
    children.push({
        type: "group",
        title: "Send",
        children: [
            { type: "field", id: "draft", title: "Text", value: draft, placeholder: "AT" },
            { type: "toggle", id: "newline", title: "End the line", value: appendNewline },
            { type: "button", id: "send", title: "Send", style: "primary", enabled: open },
        ],
    });
    children.push({
        type: "group",
        title: "Received",
        children: [
            rows === ""
                ? { type: "text", style: "caption", tone: "muted", text: "Nothing received yet." }
                : { type: "text", format: "plain", text: rows },
            { type: "button", id: "clear", title: "Clear", enabled: rows !== "" },
        ],
    });
    page.render({ type: "column", children });
}

page.on("change", async ({ id, value }) => {
    if (id === "port" && typeof value === "string") {
        chosen = value;
        store.set("port", chosen);
        draw();
    } else if (id === "baud" && typeof value === "string" && rates.includes(Number(value))) {
        baudRate = Number(value);
        store.set("baud", baudRate);
        draw();
    } else if (id === "newline" && typeof value === "boolean") {
        appendNewline = value;
        store.set("newline", appendNewline);
        draw();
    } else if (id === "dtr" && typeof value === "boolean") {
        dtr = value;
        await signals();
    } else if (id === "rts" && typeof value === "boolean") {
        rts = value;
        await signals();
    } else if (id === "draft" && typeof value === "string") {
        draft = value;
    }
}, { again: "queue" });

page.on("click", async ({ id }) => {
    if (id === "choose") {
        await requestPorts();
    } else if (id === "open") {
        await openPort();
    } else if (id === "close") {
        await closePort();
    } else if (id === "send") {
        await send();
    } else if (id === "clear") {
        clearReceived();
    }
}, { again: "queue" });

page.on("submit", async ({ id }) => {
    if (id === "draft") {
        await send();
    }
}, { again: "queue" });

page.on("open", () => {
    refreshAllowed();
    if (chosen !== "") {
        store.set("port", chosen);
    }
    draw();
});

refreshAllowed();
if (chosen !== "") {
    store.set("port", chosen);
}
draw();
