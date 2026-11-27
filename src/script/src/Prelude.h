#pragma once

#include <array>
#include <string>
#include <string_view>

namespace gs::script::detail {

inline constexpr std::string_view kPreludeName = "<gs>";

inline constexpr auto kPreludeParts = std::to_array<std::string_view>({
    R"js(((host) => {
    "use strict";
    const defineProperty = Object.defineProperty;
    const freeze = Object.freeze;
    const refuse = () => {
        throw new EvalError("Code generation from strings is disabled");
    };
    const samples = [function () {}, async function () {}, function* () {}, async function* () {}];
    for (const sample of samples) {
        const prototype = Object.getPrototypeOf(sample);
        const original = prototype.constructor;
        const tamed = function () {
            refuse();
        };
        defineProperty(tamed, "name", { value: original.name });
        defineProperty(tamed, "length", { value: 1 });
        defineProperty(tamed, "prototype", { value: prototype, writable: false });
        defineProperty(prototype, "constructor", { value: tamed });
        if (original === globalThis.Function) {
            defineProperty(globalThis, "Function", { value: tamed });
        }
    }
    delete globalThis.eval;
    const locked = { writable: false, configurable: false };
    defineProperty(Error, "prepareStackTrace", { ...locked, value: undefined });
    defineProperty(Error, "stackTraceLimit", { ...locked, value: 10 });
    const replaceable = { writable: true, configurable: true };

    const RealDate = Date;
    const wallNow = host.wallNow;
    const HostDate = function Date(...parts) {
        if (new.target === undefined) {
            return new RealDate(wallNow()).toString();
        }
        return Reflect.construct(RealDate, parts.length === 0 ? [wallNow()] : parts, new.target);
    };
    defineProperty(HostDate, "length", { value: 7 });
    defineProperty(HostDate, "prototype", { value: RealDate.prototype });
    defineProperty(HostDate, "now", { ...replaceable, value: function now() { return wallNow(); } });
    defineProperty(HostDate, "parse", { ...replaceable, value: RealDate.parse });
    defineProperty(HostDate, "UTC", { ...replaceable, value: RealDate.UTC });
    defineProperty(RealDate.prototype, "constructor", { ...replaceable, value: HostDate });
    defineProperty(globalThis, "Date", { ...replaceable, value: HostDate });
    defineProperty(Math, "random", { ...replaceable, value: host.random });

    const secret = Symbol("AbortSignal");
    const states = new WeakMap();
    const stateOf = (signal) => {
        const state = states.get(signal);
        if (state === undefined) {
            throw new TypeError("Illegal invocation");
        }
        return state;
    };
    class AbortSignal {
        constructor(key) {
            if (key !== secret) {
                throw new TypeError("Illegal constructor");
            }
            states.set(this, { aborted: false, reason: undefined, listeners: [] });
            this.onabort = null;
        }
        get aborted() {
            return stateOf(this).aborted;
        }
        get reason() {
            return stateOf(this).reason;
        }
        throwIfAborted() {
            const state = stateOf(this);
            if (state.aborted) {
                throw state.reason;
            }
        }
        addEventListener(type, listener) {
            const state = stateOf(this);
            if (type !== "abort" || listener === null || listener === undefined || state.aborted) {
                return;
            }
            if (!state.listeners.includes(listener)) {
                state.listeners.push(listener);
            }
        }
        removeEventListener(type, listener) {
            const state = stateOf(this);
            if (type === "abort") {
                state.listeners = state.listeners.filter((entry) => entry !== listener);
            }
        }
    }
    defineProperty(AbortSignal.prototype, Symbol.toStringTag, { value: "AbortSignal" });
    defineProperty(globalThis, "AbortSignal", { ...replaceable, value: AbortSignal });

    const fire = (signal, reason) => {
        const state = stateOf(signal);
        if (state.aborted) {
            return state.reason;
        }
        state.aborted = true;
        state.reason = reason;
        const handlers = state.listeners;
        state.listeners = [];
        if (typeof signal.onabort === "function") {
            handlers.push(signal.onabort);
        }
        const event = freeze({ type: "abort", target: signal });
        for (const handler of handlers) {
            try {
                if (typeof handler === "function") {
                    handler.call(signal, event);
                } else if (typeof handler.handleEvent === "function") {
                    handler.handleEvent(event);
                }
            } catch (error) {
                Promise.reject(error);
            }
        }
        return reason;
    };
    const cancelled = () => new DOMException("The task was cancelled", "AbortError");
    const now = host.now;
    const nextFrame = host.nextFrame;

    const rules = ["ignore", "restart", "stop", "queue", "parallel"];
    const lists = new Map();
    const ownedByTask = new Map();
    const ownedByScript = new Set();
    const pendingByTask = new Map();
    const listenerOfTask = new Map();
    const disposeKey = typeof Symbol.dispose === "symbol" ? Symbol.dispose : undefined;
    let forcedScope = null;
    let shutDown = false;
    let stopping = false;
    const runDispose = (dispose) => {
        try {
            dispose();
        } catch (error) {
            Promise.reject(error);
        }
    };
    const ownTask = (dispose, owner) => {
        let owned = ownedByTask.get(owner);
        if (owned === undefined) {
            owned = new Set();
            ownedByTask.set(owner, owned);
        }
        owned.add(dispose);
    };
    const ownScript = (dispose) => {
        if (shutDown) {
            runDispose(dispose);
            return;
        }
        ownedByScript.add(dispose);
    };
    const ownAs = (dispose, scope) => {
        const owner = host.currentTask();
        if (scope === "logic" || owner === 0 || stopping) {
            ownScript(dispose);
            return;
        }
        if (!host.taskAlive(owner)) {
            runDispose(dispose);
            return;
        }
        ownTask(dispose, owner);
    };
    const own = (dispose) => ownAs(dispose, forcedScope ?? "task");
    const scopeOf = (options, fallback) => {
        const scope = options?.scope ?? forcedScope ?? fallback;
        if (scope !== "task" && scope !== "logic") {
            throw new RangeError("GS-API-021 the scope must be \"task\" or \"logic\"");
        }
        return scope;
    };
    const inScope = (scope, run) => {
        const outer = forcedScope;
        forcedScope = scope;
        try {
            return run();
        } finally {
            forcedScope = outer;
        }
    };
    const adopt = (scope, owner) => {
        const byTask = scope === "task" && owner !== 0;
        const slot = { closed: byTask && (stopping || !host.taskAlive(owner)) };
        if (byTask && !slot.closed) {
            let pending = pendingByTask.get(owner);
            if (pending === undefined) {
                pending = new Set();
                pendingByTask.set(owner, pending);
            }
            pending.add(slot);
        }
        const forget = () => {
            if (!byTask) {
                return;
            }
            const pending = pendingByTask.get(owner);
            if (pending !== undefined) {
                pending.delete(slot);
            }
        };
        return {
            take(dispose) {
                if (!byTask) {
                    ownScript(dispose);
                    return !shutDown;
                }
                forget();
                if (slot.closed || !host.taskAlive(owner)) {
                    runDispose(dispose);
                    return false;
                }
                ownTask(dispose, owner);
                return true;
            },
            abandon: forget,
        };
    };
    const disposable = (dispose) => {
        const handle = { dispose };
        if (disposeKey !== undefined) {
            handle[disposeKey] = dispose;
        }
        return freeze(handle);
    };
    const launch = (listener, extra) => {
        const task = host.spawn(listener.handler, listener.label, extra);
        if (task !== 0) {
            listener.running.add(task);
            listenerOfTask.set(task, listener);
        }
    };
    const stopAll = (listener) => {
        listener.queued.length = 0;
        for (const task of [...listener.running]) {
            host.cancel(task);
        }
    };
    const react = (listener, extra) => {
        if (!listener.active) {
            return;
        }
        if (listener.again === "parallel" || listener.running.size === 0) {
            launch(listener, extra);
        } else if (listener.again === "restart") {
            stopAll(listener);
            launch(listener, extra);
        } else if (listener.again === "stop") {
            stopAll(listener);
        } else if (listener.again === "queue") {
            listener.queued.push(extra);
        }
    };
)js",
    R"js(    const reactAll = (key, extra) => {
        const list = lists.get(key);
        if (list !== undefined) {
            for (const listener of [...list]) {
                react(listener, extra);
            }
        }
    };
    const listen = (kind, id, handler, options, label, released) => {
        if (typeof handler !== "function") {
            throw new TypeError("GS-API-008 the handler must be a function");
        }
        const again = options?.again ?? "ignore";
        if (!rules.includes(again)) {
            throw new RangeError("GS-API-009 again must be one of ignore, restart, stop, queue, parallel");
        }
        const scope = scopeOf(options, "task");
        const key = kind + ":" + id;
        let list = lists.get(key);
        if (list === undefined) {
            list = new Set();
            lists.set(key, list);
        }
        const listener = { handler, again, label, running: new Set(), queued: [], active: true };
        list.add(listener);
        const dispose = () => {
            if (!listener.active) {
                return;
            }
            listener.active = false;
            list.delete(listener);
            if (kind === "held") {
                stopAll(listener);
            }
            listener.queued.length = 0;
            released?.();
        };
        ownAs(dispose, scope);
        return disposable(dispose);
    };
    const handedOver = new Map();
    const handOver = (id, on) => {
        const count = (handedOver.get(id) ?? 0) + (on ? 1 : -1);
        if (count > 0) {
            handedOver.set(id, count);
        } else {
            handedOver.delete(id);
        }
        if (count === (on ? 1 : 0)) {
            host.handOver(id, on);
        }
    };
    const ended = (task) => {
        const pending = pendingByTask.get(task);
        if (pending !== undefined) {
            pendingByTask.delete(task);
            for (const slot of pending) {
                slot.closed = true;
            }
        }
        const owned = ownedByTask.get(task);
        if (owned !== undefined) {
            ownedByTask.delete(task);
            for (const dispose of owned) {
                runDispose(dispose);
            }
        }
        const listener = listenerOfTask.get(task);
        if (listener !== undefined) {
            listenerOfTask.delete(task);
            listener.running.delete(task);
            if (stopping) {
                listener.queued.length = 0;
            } else if (listener.active && listener.running.size === 0 && listener.queued.length > 0) {
                launch(listener, listener.queued.shift());
            }
        }
    };
    const releasing = () => {
        stopping = true;
    };
    const released = () => {
        stopping = true;
        shutDown = true;
        const owned = [...ownedByScript];
        ownedByScript.clear();
        for (const dispose of owned) {
            runDispose(dispose);
        }
    };

    const bindings = new Map();
    let reading = null;
    const thenable = (value) =>
        value !== null && (typeof value === "object" || typeof value === "function") && typeof value.then === "function";
    const asyncCompute = () =>
        new TypeError("GS-API-032 a binding's compute must return its value at once, not a Promise");
    const enabledOf = (id) => {
        const found = host.controls().find((control) => control.id === id);
        return found !== undefined && found.enabled;
    };
    const evaluate = (binding) => {
        const outer = reading;
        const reads = new Map();
        reading = reads;
        binding.busy = true;
        try {
            const value = binding.compute();
            binding.reads = reads;
            return value;
        } catch (error) {
            for (const [id, value] of reads) {
                binding.reads.set(id, value);
            }
            throw error;
        } finally {
            reading = outer;
            binding.busy = false;
        }
    };
    const apply = (binding, value) => {
        const on = Boolean(value);
        if (on !== binding.applied) {
            host.setEnabled(binding.id, on);
            binding.applied = on;
        }
    };
    const unbind = (binding, restore) => {
        if (!binding.active) {
            return;
        }
        binding.active = false;
        bindings.delete(binding.id);
        if (restore && binding.applied !== binding.before) {
            binding.applied = binding.before;
            host.setEnabled(binding.id, binding.before);
        }
    };
    const refresh = (binding) => {
        if (!binding.active || binding.busy) {
            return;
        }
        try {
            const value = evaluate(binding);
            if (thenable(value)) {
                Promise.reject(asyncCompute());
                unbind(binding, true);
                return;
            }
            apply(binding, value);
        } catch (error) {
            Promise.reject(error);
        }
    };
    const changed = (id, value) => {
        for (const binding of [...bindings.values()]) {
            if (binding.reads.has(id) && binding.reads.get(id) !== value) {
                refresh(binding);
            }
        }
    };
    const bindProperty = (id, property, compute, scope) => {
        if (property !== "enabled") {
            throw new RangeError("GS-API-031 only the property \"enabled\" can be bound");
        }
        if (typeof compute !== "function") {
            throw new TypeError("GS-API-008 the compute must be a function");
        }
        const previous = bindings.get(id);
        const binding = {
            id,
            compute,
            reads: new Map(),
            before: previous !== undefined ? previous.before : enabledOf(id),
            applied: false,
            active: true,
            busy: false,
        };
        const value = evaluate(binding);
        if (thenable(value)) {
            throw asyncCompute();
        }
        binding.applied = previous !== undefined ? previous.applied : binding.before;
        apply(binding, value);
        if (previous !== undefined) {
            previous.active = false;
        }
        bindings.set(id, binding);
        const dispose = () => unbind(binding, true);
        ownAs(dispose, scope ?? "task");
        return disposable(dispose);
    };
    const untilOptions = (options) => {
        const { least, most, usual } = host.ranges.timeoutMs;
        if (options === undefined) {
            return { timeoutMs: usual, retry: 0 };
        }
        if (options === null || typeof options !== "object") {
            throw new TypeError("GS-API-011 the options must be an object");
        }
        const timeoutMs = options.timeoutMs === undefined ? usual : Number(options.timeoutMs);
        if (!(timeoutMs >= least && timeoutMs <= most)) {
            throw new RangeError("GS-API-003 timeoutMs must be from " + least + " to " + most + " milliseconds");
        }
        const retry = options.retry === undefined ? 0 : Number(options.retry);
        if (!Number.isInteger(retry) || retry < host.ranges.retryTimes.least || retry > host.ranges.retryTimes.most) {
            throw new RangeError("GS-API-017 retry must be a whole number from " + host.ranges.retryTimes.least
                                 + " to " + host.ranges.retryTimes.most);
        }
        return { timeoutMs, retry };
    };
    const confirm = async (action, run, condition, { timeoutMs, retry }, site) => {
        let pending = action;
        for (let tries = 1; ; tries += 1) {
            await pending;
            const deadline = now() + timeoutMs;
            for (;;) {
                const value = await condition();
                if (value) {
                    return value;
                }
                if (now() >= deadline) {
                    break;
                }
                await nextFrame();
            }
            if (tries > retry) {
                const error = new DOMException("GS-API-030 the condition did not come true within " + timeoutMs
                    + " ms of the action (tried " + (tries === 1 ? "once" : tries + " times") + ")", "TimeoutError");
                error.stack = site;
                throw error;
            }
            pending = run();
        }
    };
    const act = (run) => {
        const start = () => (host.connected() ? run() : host.awaitConnection().then(run));
        const action = start();
        defineProperty(action, "until", {
)js",
    R"js(            value: function until(condition, options) {
                if (typeof condition !== "function") {
                    throw new TypeError("GS-API-008 the condition must be a function");
                }
                return confirm(action, start, condition, untilOptions(options), new Error().stack);
            },
        });
        return action;
    };
    const actionOf = (native) => {
        const wrapped = {
            [native.name](...parts) {
                return act(() => native(...parts));
            },
        }[native.name];
        defineProperty(wrapped, "length", { value: native.length });
        return wrapped;
    };

    const makeListener = (handler, options, label) => {
        if (typeof handler !== "function") {
            throw new TypeError("GS-API-008 the handler must be a function");
        }
        const again = options?.again ?? "ignore";
        if (!rules.includes(again)) {
            throw new RangeError("GS-API-009 again must be one of ignore, restart, stop, queue, parallel");
        }
        return { handler, again, label, running: new Set(), queued: [], active: true };
    };
    const lastStatus = new Map();
    const pressedSince = new Map();
    const idle = freeze({ touching: false, stick: freeze({ x: 0, y: 0 }), aiming: false, walking: false, cancelled: false,
        cell: -1 });
    const statusOf = (id) => host.status(id) ?? idle;
    const moving = (stick) => stick.x !== 0 || stick.y !== 0;
    const degreesOf = (stick) => {
        if (!moving(stick)) {
            return null;
        }
        const angle = (Math.atan2(stick.x, -stick.y) * 180) / Math.PI;
        return Math.round(((angle % 360) + 360) % 360);
    };
    const keyState = new Map();
    const keyEntry = (name) => {
        let entry = keyState.get(name);
        if (entry === undefined) {
            entry = { down: false, pressedAt: null, releasedAt: null, tapAt: null, serial: 0, timers: new Set(), longs: [] };
            keyState.set(name, entry);
        }
        return entry;
    };
    const tapLimitMs = 250;
    const doubleGapMs = 300;
    const onStatus = (id, status) => {
        const before = lastStatus.get(id) ?? idle;
        lastStatus.set(id, status);
        const extra = { control: id };
        const edge = (was, is, start, end) => {
            if (!was && is) {
                reactAll(start + ":" + id, extra);
            } else if (was && !is) {
                reactAll(end + ":" + id, extra);
            }
        };
        edge(before.touching, status.touching, "touchStart", "touchEnd");
        edge(before.walking, status.walking, "walkStart", "walkEnd");
        if (before.touching && !status.touching && (before.cell ?? -1) >= 0) {
            reactAll("choose:" + id, { ...extra, cell: before.cell });
        }
        edge(moving(before.stick), moving(status.stick), "moveStart", "moveEnd");
        if (!before.aiming && status.aiming) {
            reactAll("aimStart:" + id, extra);
        } else if (before.aiming && !status.aiming) {
            reactAll((status.cancelled ? "cancel:" : "cast:") + id, extra);
        }
        const direction = degreesOf(status.stick);
        if (direction !== null && direction !== degreesOf(before.stick)) {
            reactAll("direction:" + id, { ...extra, direction });
        }
    };
    const onKey = (name, down) => {
        const entry = keyEntry(name);
        if (entry.down === down) {
            return;
        }
        const at = now();
        const extra = { key: name };
        entry.down = down;
        if (down) {
            entry.serial += 1;
            const doubled = entry.tapAt !== null && at - entry.tapAt <= doubleGapMs;
            entry.pressedAt = at;
            reactAll("keyPress:" + name, extra);
            reactAll("keyHeld:" + name, extra);
            if (doubled) {
                entry.tapAt = null;
                reactAll("keyDouble:" + name, extra);
            }
            const serial = entry.serial;
            for (const long of entry.longs) {
                if (!long.listener.active) {
                    continue;
                }
                const timer = host.spawn(async () => {
                    await host.sleep(long.ms);
                    if (entry.down && entry.serial === serial) {
                        react(long.listener, extra);
                    }
                }, name + ".onLongPress", {});
                if (timer !== 0) {
                    entry.timers.add(timer);
                }
            }
            return;
        }
        for (const timer of entry.timers) {
            host.cancel(timer);
        }
        entry.timers.clear();
        const held = lists.get("keyHeld:" + name);
        if (held !== undefined) {
            for (const listener of [...held]) {
                stopAll(listener);
            }
        }
        const heldFor = entry.pressedAt === null ? 0 : at - entry.pressedAt;
        entry.releasedAt = at;
        entry.pressedAt = null;
        reactAll("keyRelease:" + name, { ...extra, heldMs: heldFor });
        if (heldFor <= tapLimitMs) {
            entry.tapAt = at;
            reactAll("keyTap:" + name, extra);
        }
    };
    const profileTables = { rebuild: () => {} };
    const extensionTables = { rebuild: () => {} };
    const serviceEvents = new Map();
    const dispatch = (kind, id, value) => {
        if (kind === "control") {
            const extra = { control: id };
            if (value) {
                pressedSince.set(id, now());
                reactAll("press:" + id, extra);
                reactAll("held:" + id, extra);
                return;
            }
            pressedSince.delete(id);
            const held = lists.get("held:" + id);
            if (held !== undefined) {
                for (const listener of [...held]) {
                    stopAll(listener);
                }
            }
            reactAll("release:" + id, extra);
        } else if (kind === "state") {
            changed(id, value);
            reactAll("state:" + id, { id, value });
        } else if (kind === "enabled") {
            reactAll((value ? "enabled:" : "disabled:") + id, { control: id });
        } else if (kind === "status") {
            onStatus(id, value ?? idle);
        } else if (kind === "key") {
            onKey(id, Boolean(value));
        } else if (kind === "lock") {
            reactAll(value ? "lock:" : "unlock:", {});
        } else if (kind === "global") {
            reactAll("global:" + id, { name: id, value });
        } else if (kind === "app") {
            reactAll("app:" + id, { ...(value !== null && typeof value === "object" ? value : {}) });
        } else if (kind === "profile") {
            profileTables.rebuild();
        } else if (kind === "nodes") {
            extensionTables.rebuild();
        } else {
            serviceEvents.get(kind)?.(id, value);
        }
    };
    const world = Symbol("world");
    const placed = Symbol("placed");
    const positionOf = (at) =>
        Array.isArray(at) && at.length === 2 && at.every((value) => typeof value === "number" && Number.isFinite(value))
            ? Object.freeze({ x: at[0], y: at[1] })
            : null;
    const inputText = (binding) => (typeof binding === "string" ? binding : (binding?.input ?? null));
    const primarySlots = ["press", "hold", "walkTo", "look", "stick", "up", "zoomIn"];
    const deepFreeze = (value) => {
        if (value !== null && typeof value === "object") {
            for (const key of Object.keys(value)) {
                deepFreeze(value[key]);
            }
            freeze(value);
        }
        return value;
    };
    const ratioOf = (value, what) => {
        const number = typeof value === "number" ? value : NaN;
        if (!(number >= 0 && number <= 1)) {
            throw new RangeError("GS-API-002 " + what + " must be a picture ratio from 0 to 1");
        }
        return number;
    };
    const pointOf = (first, second) => {
        if (first !== null && typeof first === "object") {
            return [ratioOf(first.x, "x"), ratioOf(first.y, "y")];
        }
        return [ratioOf(first, "x"), ratioOf(second, "y")];
    };
    const numberOf = (value, what) => {
        if (typeof value !== "number" || !Number.isFinite(value)) {
            throw new RangeError("GS-API-017 " + what + " must be a finite number");
        }
        return value;
    };
    const amountOf = (value) => {
        const number = value === undefined ? 1 : value;
        if (!(typeof number === "number" && number >= 0 && number <= 1)) {
            throw new RangeError("GS-API-017 the amount must be from 0 to 1");
        }
        return number;
    };
    const tuneMark = Symbol("tune");
    const tunedNumber = (value, low, high, what) => {
        if (!(typeof value === "number" && value >= low && value <= high)) {
            throw new RangeError("GS-API-017 " + what + " must be from " + low + " to " + high);
        }
        return value;
    };
    const durationOf = (value, fallback, most = 60000) => {
        const number = value === undefined ? fallback : value;
        if (!(typeof number === "number" && number > 0 && number <= most)) {
            throw new RangeError("GS-API-003 the duration must be more than 0 and at most " + most + " milliseconds");
        }
        return number;
    };
    const countOf = (value, least, most) => {
        if (!Number.isInteger(value) || value < least || value > most) {
            throw new RangeError("GS-API-017 the count must be a whole number from " + least + " to " + most);
        }
        return value;
    };
    const nameOf = (value) => {
        if (typeof value !== "string" || value === "") {
            throw new TypeError("GS-API-011 the name must be a string that is not empty");
        }
        return value;
    };
    const parsedSettings = (text, what) => {
        try {
            const parsed = JSON.parse(text || "{}");
            return parsed !== null && typeof parsed === "object" ? parsed : {};
        } catch (error) {
            const shown = typeof text === "string" ? text : String(text);
            globalThis.log.warn((what === undefined ? "a component" : String(what)) + ": its settings cannot be read (" +
                (shown.length > 80 ? shown.slice(0, 79) + "\u2026" : shown) + "): " + String(error));
            return {};
        }
    };
    const builtInSettings = new WeakMap();
    const settingsOf = (component) => builtInSettings.get(component) ?? {};
    const childIds = new Map();
    const interfaces = new Map();
    class Interface {
        #name;
        constructor(token, name) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
            this.#name = name;
        }
        get name() {
            return this.#name;
        }
        all() {
            return Object.values(controlsTable).filter((control) => implementing(control, this));
        }
    }
    const interfacesOf = (Kind) => {
        const found = new Set();
        for (let kind = Kind; typeof kind === "function" && kind !== Component; kind = Object.getPrototypeOf(kind)) {
            if (Object.hasOwn(kind, "implements") && Array.isArray(kind.implements)) {
                for (const each of kind.implements) {
                    found.add(each);
                }
            }
        }
        return found;
    };
    const implementing = (control, iface) =>
        control !== null && typeof control === "object" && interfacesOf(control.constructor).has(iface);
    const defineInterface = function defineInterface(name) {
        const key = nameOf(name);
        let made = interfaces.get(key);
        if (made === undefined) {
            made = freeze(new Interface(world, key));
            interfaces.set(key, made);
        }
        return made;
    };
    const fits = (control, of) =>
        control !== null && control !== undefined &&
        (of === undefined || of === null || (of instanceof Interface ? implementing(control, of) : control instanceof of));
    const builtInOf = (Kind) => {
        const all = Object.values(kinds);
        for (let kind = Kind; typeof kind === "function" && kind !== Component; kind = Object.getPrototypeOf(kind)) {
            if (all.includes(kind)) {
                return kind;
            }
        }
        return undefined;
    };
    const declaredProps = (Kind) => {
        const chain = [];
        const all = Object.values(kinds);
        for (let kind = Kind; typeof kind === "function" && kind !== Component && !all.includes(kind);
            kind = Object.getPrototypeOf(kind)) {
            chain.unshift(kind);
        }
        const merged = {};
        for (const kind of chain) {
            const own = Object.hasOwn(kind, "props") ? kind.props : null;
            if (own !== null && typeof own === "object") {
                Object.assign(merged, own);
            }
        }
        return merged;
    };
    class Hint {
        #id;
        constructor(token, id) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
            this.#id = id;
        }
        show() {
            host.app("hint", JSON.stringify({ id: this.#id, visible: true }));
        }
        hide() {
            host.app("hint", JSON.stringify({ id: this.#id, visible: false }));
        }
        setText(text) {
            if (typeof text !== "string") {
                throw new TypeError("GS-API-011 the text must be a string");
            }
            host.app("hint", JSON.stringify({ id: this.#id, text: [...text].slice(0, 16).join("") }));
        }
        moveTo(first, second) {
            const [x, y] = pointOf(first, second);
            host.app("hint", JSON.stringify({ id: this.#id, x, y }));
        }
        flash() {
            host.app("hint", JSON.stringify({ id: this.#id, flash: true }));
        }
        reset() {
            host.app("hint", JSON.stringify({ id: this.#id, reset: true }));
        }
    }
    let lastScriptComponent = 0;
    const propKinds = ["key", "position", "number", "text", "toggle", "component"];
)js",
    R"js(    const resolveProp = (spec, given) => {
        const declared = spec !== null && typeof spec === "object" && propKinds.includes(spec.kind)
            ? spec
            : { kind: "value", value: spec };
        const raw = given === undefined ? declared.value : given;
        if (raw === null || raw === undefined) {
            return null;
        }
        switch (declared.kind) {
        case "key":
            return raw instanceof Key ? raw : keysTable[String(raw)];
        case "position": {
            const [x, y] = Array.isArray(raw) ? pointOf(raw[0], raw[1]) : pointOf(raw);
            return freeze({ x, y });
        }
        case "component": {
            const of = declared.of;
            if (raw instanceof Component) {
                return () => (fits(raw, of) ? raw : null);
            }
            const id = String(raw);
            return () => {
                const found = Object.hasOwn(controlsTable, id) ? controlsTable[id] : null;
                return fits(found, of) ? found : null;
            };
        }
        case "number":
            return typeof raw === "number" && Number.isFinite(raw) ? raw : declared.value ?? null;
        case "text":
            return String(raw);
        case "toggle":
            return Boolean(raw);
        default:
            return raw;
        }
    };
    const resolveProps = (declared, given) => {
        const result = {};
        for (const [name, spec] of Object.entries(declared)) {
            const value = resolveProp(spec, given[name]);
            if (spec?.kind === "component" && typeof value === "function") {
                defineProperty(result, name, { enumerable: true, get: value });
            } else {
                result[name] = value;
            }
        }
        return freeze(result);
    };
    const noScreenAction = (component) =>
        new TypeError("GS-API-036 " + component.type + " has no screen action of its own; write one in its class");
    const handable = ["tap", "hold", "longPress", "turbo", "swipe", "multiPress"];

    class Component {
        #id;
        #name;
        #type;
        #props;
        #hint;
        #script = false;
        #plain = false;
        #enabled = true;
        #finger = null;
        #position = null;
        #children = [];
        #childAt = 0;
        constructor(token, info) {
            if (token === world) {
                this.#id = info.id;
                this.#name = info.name;
                this.#type = info.type;
                const { at, points, ...settings } = parsedSettings(info.props, info.id);
                this.#position = positionOf(at);
                builtInSettings.set(this, deepFreeze(Array.isArray(points) ? { ...settings, points } : settings));
                this.#plain = info.given === undefined;
                this.#props = this.#plain ? settingsOf(this) : resolveProps(declaredProps(new.target), info.given);
                this.#hint = freeze(new Hint(world, info.id));
                this.#children = Array.isArray(info.children) ? info.children : [];
                return;
            }
            const Kind = new.target;
            if (Kind === Component) {
                throw new TypeError("Illegal constructor");
            }
            for (let kind = Kind; kind !== Component && kind !== null; kind = Object.getPrototypeOf(kind)) {
                if (Object.values(kinds).includes(kind)) {
                    throw new TypeError("GS-API-036 built-in components come from the profile; extend Component to make your own");
                }
            }
            if (token === placed) {
                this.#script = true;
                this.#type = Kind.name || "Component";
                this.#id = info.id;
                this.#name = typeof info.name === "string" && info.name !== "" ? info.name : this.#type;
                this.#props = resolveProps(declaredProps(Kind), info.given);
                this.#hint = freeze(new Hint(world, info.id));
                this.#enabled = info.enabled !== false;
                this.#position = positionOf(info.at);
                this.#children = Array.isArray(info.children) ? info.children : [];
                Promise.resolve().then(() => this.setup());
                return;
            }
            const given = token !== null && typeof token === "object" ? token : {};
            const about = Kind.info;
            this.#script = true;
            this.#type = Kind.name || "Component";
            this.#id = typeof given.id === "string" && given.id !== "" ? given.id : this.#type + "-" + ++lastScriptComponent;
            this.#name = about !== null && typeof about === "object" && typeof about.name === "string" ? about.name : this.#type;
            this.#props = resolveProps(declaredProps(Kind), given);
            this.#hint = freeze(new Hint(world, this.#id));
            this.#enabled = given.enabled !== false;
            Promise.resolve().then(() => this.setup());
        }
        #firstKey() {
            return Object.values(this.#props).find((value) => value instanceof Key) ?? null;
        }
        #keyed(kind, handler, options) {
            const key = this.#firstKey();
            if (key === null) {
                throw new TypeError("GS-API-036 " + this.#type + " has no key property");
            }
            return key[kind](handler, options);
        }
        setup() {}
        child(kind) {
            if (typeof kind !== "function") {
                throw new TypeError("GS-API-008 the kind must be a component class such as Tap");
            }
            const name = this.#children[this.#childAt];
            this.#childAt += 1;
            const id = name === undefined ? undefined : childIds.get(this.#id + "\n" + name);
            const found = id === undefined || !Object.hasOwn(controlsTable, id) ? null : controlsTable[id];
            return found instanceof kind ? found : null;
        }
        event() {
            const listeners = new Set();
            const label = this.#id + ".event";
            return freeze({
                emit: (value) => {
                    for (const listener of [...listeners]) {
                        react(listener, freeze({ value }));
                    }
                },
                on: (handler, options) => {
                    const scope = scopeOf(options, "task");
                    const listener = makeListener(handler, options, label);
                    listeners.add(listener);
                    const dispose = () => {
                        if (!listener.active) {
                            return;
                        }
                        listener.active = false;
                        listeners.delete(listener);
                        stopAll(listener);
                    };
                    ownAs(dispose, scope);
                    return disposable(dispose);
                },
            });
        }
        get finger() {
            if (!this.#script) {
                throw new TypeError("GS-API-036 only components made in logic have a finger of their own");
            }
            if (this.#finger === null) {
                this.#finger = freeze(new ComponentFinger(world));
            }
            return this.#finger;
        }
        get id() {
            return this.#id;
        }
        get position() {
            return this.#position;
        }
        get name() {
            return this.#name;
        }
        get type() {
            return this.#type;
        }
        get props() {
            return this.#props;
        }
        get key() {
            if (this.#script) {
                return this.#firstKey()?.name ?? null;
            }
            const inputs = settingsOf(this).inputs ?? {};
            for (const slot of primarySlots) {
                const text = inputText(inputs[slot]);
                if (text) {
                    return text;
                }
            }
            return null;
        }
        get inputs() {
            const result = {};
            if (this.#script) {
                for (const [name, value] of Object.entries(this.#props)) {
                    if (value instanceof Key) {
                        result[name] = value.name;
                    }
                }
                return freeze(result);
            }
            for (const [slot, binding] of Object.entries(settingsOf(this).inputs ?? {})) {
                const text = inputText(binding);
                if (text) {
                    result[slot] = text;
                }
            }
            return freeze(result);
        }
        get hint() {
            return this.#hint;
        }
        get enabled() {
            return this.#script ? this.#enabled : enabledOf(this.#id);
        }
        set enabled(on) {
            if (this.#script) {
                const value = Boolean(on);
                if (value !== this.#enabled) {
                    this.#enabled = value;
                    reactAll((value ? "enabled:" : "disabled:") + this.#id, { control: this.#id });
                }
                return;
            }
            const binding = bindings.get(this.#id);
            if (binding !== undefined) {
                unbind(binding, false);
            }
            host.setEnabled(this.#id, Boolean(on));
        }
        enable() {
            this.enabled = true;
        }
        disable() {
            this.enabled = false;
        }
        toggle() {
            this.enabled = !this.enabled;
        }
        get active() {
            return pressedSince.has(this.#id);
        }
        get pressedAt() {
            return pressedSince.get(this.#id) ?? null;
        }
        get heldMs() {
            const at = pressedSince.get(this.#id);
            return at === undefined ? 0 : now() - at;
        }
        get touching() {
            return statusOf(this.#id).touching;
        }
        trigger() {
            if (this.#script) {
                throw noScreenAction(this);
            }
            const id = this.#id;
            return act(() => host.trigger(id));
        }
        hold(durationMs) {
            if (this.#script) {
                throw noScreenAction(this);
            }
            const id = this.#id;
            return act(() => host.hold(id, durationMs));
        }
        press() {
            if (this.#script) {
                throw noScreenAction(this);
            }
            host.press(this.#id, true);
        }
        release() {
            if (this.#script) {
                throw noScreenAction(this);
            }
            host.press(this.#id, false);
        }
        reset() {
            if (this.#script) {
                throw noScreenAction(this);
            }
            host.act(this.#id, "reset", 0, 0);
        }
        [tuneMark](change) {
            if (this.#script) {
                throw noScreenAction(this);
            }
            const { at, points, ...settings } = parsedSettings(host.tune(this.#id, JSON.stringify(change)), this.#id);
            this.#position = positionOf(at);
            builtInSettings.set(this, deepFreeze(Array.isArray(points) ? { ...settings, points } : settings));
            if (this.#plain) {
                this.#props = settingsOf(this);
            }
            const moved = change.at !== undefined || change.reset === "position" || change.reset === "all";
            if (moved && this.#position !== null) {
                host.app("hint", JSON.stringify({ id: this.#id, x: this.#position.x, y: this.#position.y }));
            }
        }
        moveTo(first, second) {
            if (this.#script) {
                throw noScreenAction(this);
            }
            this[tuneMark]({ at: pointOf(first, second) });
        }
        moveBy(dx, dy) {
            if (this.#script || this.#position === null) {
                throw noScreenAction(this);
            }
            this[tuneMark]({ at: pointOf(this.#position.x + numberOf(dx, "dx"), this.#position.y + numberOf(dy, "dy")) });
        }
        resetPosition() {
            this[tuneMark]({ reset: "position" });
        }
        resetProps() {
            this[tuneMark]({ reset: "all" });
        }
        bind(property, compute) {
            if (this.#script) {
                throw noScreenAction(this);
            }
            return bindProperty(this.#id, property, compute, forcedScope ?? "task");
        }
        onPress(handler, options) {
            if (this.#script) {
                return this.#keyed("onPress", handler, options);
            }
            return this.#keyEvent("press", handler, options, ".onPress");
        }
        onRelease(handler, options) {
            if (this.#script) {
                return this.#keyed("onRelease", handler, options);
            }
            return this.#keyEvent("release", handler, options, ".onRelease");
        }
        whileHeld(handler, options) {
            if (this.#script) {
                return this.#keyed("whileHeld", handler, options);
            }
            return this.#keyEvent("held", handler, options, ".whileHeld");
        }
        #keyEvent(kind, handler, options, suffix) {
            const consume = options?.consume ?? true;
            if (typeof consume !== "boolean") {
                throw new TypeError("GS-API-011 consume must be true or false");
            }
            const id = this.#id;
            if (!consume || !handable.includes(this.#type)) {
                return listen(kind, id, handler, options, id + suffix);
            }
            const subscription = listen(kind, id, handler, options, id + suffix, () => handOver(id, false));
            handOver(id, true);
            return subscription;
        }
        onEnabled(handler, options) {
            return listen("enabled", this.#id, handler, options, this.#id + ".onEnabled");
        }
        onDisabled(handler, options) {
            return listen("disabled", this.#id, handler, options, this.#id + ".onDisabled");
        }
        onTouchStart(handler, options) {
            return listen("touchStart", this.#id, handler, options, this.#id + ".onTouchStart");
        }
        onTouchEnd(handler, options) {
            return listen("touchEnd", this.#id, handler, options, this.#id + ".onTouchEnd");
        }
    }
    const pressFor = (rateHz, tapMs) => Math.max(1, Math.min(tapMs > 0 ? tapMs : 34, 500 / rateHz));
    const tapSlot = (id, slot) => {
        host.act(id, "down:" + slot, 0, 0);
        host.act(id, "up:" + slot, 0, 0);
    };
    class Tap extends Component {
        get tapMs() {
)js",
    R"js(            return settingsOf(this).tapMs ?? 0;
        }
        setDuration(durationMs) {
            this[tuneMark]({ tapMs: Math.round(tunedNumber(durationMs, 0, 1000, "the tap length in milliseconds")) });
        }
        resetDuration() {
            this[tuneMark]({ reset: "duration" });
        }
        tap() {
            const ms = this.tapMs;
            return ms > 0 ? this.hold(ms) : this.trigger();
        }
        tapTimes(count, gapMs) {
            const times = countOf(count, 1, 100);
            const gap = durationOf(gapMs, 100);
            const id = this.id;
            const ms = this.tapMs;
            return act(async () => {
                for (let index = 0; index < times; index += 1) {
                    if (index > 0) {
                        await host.sleep(gap);
                    }
                    await (ms > 0 ? host.hold(id, ms) : host.trigger(id));
                }
            });
        }
    }
    class Hold extends Component {
        get holding() {
            return this.touching;
        }
        holdFor(durationMs) {
            return this.hold(durationMs);
        }
        toggleHold() {
            if (this.touching) {
                this.release();
            } else {
                this.press();
            }
        }
        onPressed(handler, options) {
            return this.onTouchStart(handler, options);
        }
        onReleased(handler, options) {
            return this.onTouchEnd(handler, options);
        }
    }
    class LongPress extends Component {
        get holdMs() {
            return settingsOf(this).holdMs ?? 1000;
        }
        get holding() {
            return this.touching;
        }
        longPress(durationMs) {
            return this.hold(durationMs === undefined ? this.holdMs : durationMs);
        }
        setDuration(durationMs) {
            this[tuneMark]({ holdMs: Math.round(tunedNumber(durationMs, 100, 10000, "the long press length in milliseconds")) });
        }
        resetDuration() {
            this[tuneMark]({ reset: "duration" });
        }
        onStart(handler, options) {
            return this.onTouchStart(handler, options);
        }
        onEnd(handler, options) {
            return this.onTouchEnd(handler, options);
        }
    }
    class Turbo extends Component {
        #task = 0;
        get rateHz() {
            return settingsOf(this).rateHz ?? 10;
        }
        get tapMs() {
            return settingsOf(this).tapMs ?? 0;
        }
        get firing() {
            return this.#task !== 0;
        }
        start(rateHz) {
            const rate = rateHz === undefined ? this.rateHz : rateHz;
            if (!(typeof rate === "number" && rate >= 1 && rate <= 30)) {
                throw new RangeError("GS-API-017 the rate must be from 1 to 30 presses a second");
            }
            if (this.#task !== 0) {
                return;
            }
            const id = this.id;
            const period = 1000 / rate;
            const down = pressFor(rate, this.tapMs);
            const holder = { task: 0 };
            holder.task = host.spawn(async ({ signal }) => {
                try {
                    while (!signal.aborted) {
                        const started = now();
                        await host.hold(id, down);
                        const left = period - (now() - started);
                        if (left > 0) {
                            await host.sleep(left);
                        }
                    }
                } finally {
                    if (this.#task === holder.task) {
                        this.#task = 0;
                    }
                }
            }, id + ".start", {});
            this.#task = holder.task;
        }
        stop() {
            const task = this.#task;
            this.#task = 0;
            if (task !== 0) {
                host.cancel(task);
            }
        }
        burst(count) {
            const times = countOf(count, 1, 100);
            const id = this.id;
            const period = 1000 / this.rateHz;
            const down = pressFor(this.rateHz, this.tapMs);
            return act(async () => {
                for (let index = 0; index < times; index += 1) {
                    const started = now();
                    await host.hold(id, down);
                    const left = period - (now() - started);
                    if (left > 0 && index + 1 < times) {
                        await host.sleep(left);
                    }
                }
            });
        }
        setRate(rateHz) {
            this[tuneMark]({ rateHz: Math.round(tunedNumber(rateHz, 1, 30, "the rate in presses a second")) });
        }
        resetRate() {
            this[tuneMark]({ reset: "rate" });
        }
    }
    class Swipe extends Component {
        get durationMs() {
            return settingsOf(this).durationMs ?? 200;
        }
        get swiping() {
            return this.touching;
        }
        swipe() {
            return this.trigger();
        }
        setDuration(durationMs) {
            this[tuneMark]({ durationMs: Math.round(tunedNumber(durationMs, 10, 10000, "the swipe length in milliseconds")) });
        }
        resetDuration() {
            this[tuneMark]({ reset: "duration" });
        }
        onStart(handler, options) {
            return this.onTouchStart(handler, options);
        }
        onEnd(handler, options) {
            return this.onTouchEnd(handler, options);
        }
    }
    class Pinch extends Component {
        get pinching() {
            return this.touching;
        }
        zoomIn() {
            tapSlot(this.id, "zoomIn");
        }
        zoomOut() {
            tapSlot(this.id, "zoomOut");
        }
    }
    const pushOf = (direction, amount) => {
        const radians = (numberOf(direction, "the direction") * Math.PI) / 180;
        const length = amountOf(amount);
        const clean = (value) => Math.round(value * 1e6) / 1e6 + 0;
        return [clean(Math.sin(radians) * length), clean(-Math.cos(radians) * length)];
    };
    const radiusChange = (radius) => ({ radius: tunedNumber(radius, 0.01, 1, "the radius") });
    const sensitivityChange = (x, y) => ({
        sensitivity: [tunedNumber(x, 0.01, 100, "the sensitivity"),
            tunedNumber(y === undefined ? x : y, 0.01, 100, "the sensitivity")],
    });
    class Stick extends Component {
        get radius() {
            return settingsOf(this).radius ?? 0.12;
        }
        setRadius(radius) {
            this[tuneMark](radiusChange(radius));
        }
        resetRadius() {
            this[tuneMark]({ reset: "radius" });
        }
        get moving() {
            return moving(statusOf(this.id).stick);
        }
        get direction() {
            return degreesOf(statusOf(this.id).stick);
        }
        get amount() {
            const stick = statusOf(this.id).stick;
            return Math.min(1, Math.hypot(stick.x, stick.y));
        }
        push(direction, amount) {
            const [x, y] = pushOf(direction, amount);
            host.act(this.id, "push", x, y);
        }
        release() {
            host.act(this.id, "push", 0, 0);
        }
        walkFor(direction, durationMs, amount) {
            const [x, y] = pushOf(direction, amount);
            const ms = durationOf(durationMs, 1000);
            const id = this.id;
            return act(async () => {
                host.act(id, "push", x, y);
                try {
                    await host.sleep(ms);
                } finally {
                    host.act(id, "push", 0, 0);
                }
            });
        }
        onMoveStart(handler, options) {
            return listen("moveStart", this.id, handler, options, this.id + ".onMoveStart");
        }
        onStop(handler, options) {
            return listen("moveEnd", this.id, handler, options, this.id + ".onStop");
        }
        onDirectionChange(handler, options) {
            return listen("direction", this.id, handler, options, this.id + ".onDirectionChange");
        }
    }
    class Wasd extends Stick {
        get walkScale() {
            return settingsOf(this).walkScale ?? 0.5;
        }
        get sprintScale() {
            return settingsOf(this).sprintScale ?? 1.6;
        }
    }
    class PadStick extends Stick {}
    class RightWalk extends Component {
        get walking() {
            return statusOf(this.id).walking;
        }
        get walkMsPerUnit() {
            return settingsOf(this).walkMsPerUnit ?? 600;
        }
        get stopOnRelease() {
            return settingsOf(this).stopOnRelease ?? true;
        }
        walkTo(first, second) {
            const [x, y] = pointOf(first, second);
            host.act(this.id, "walkTo", x, y);
        }
        stop() {
            tapSlot(this.id, "stop");
        }
        setRadius(radius) {
            this[tuneMark](radiusChange(radius));
        }
        resetRadius() {
            this[tuneMark]({ reset: "radius" });
        }
        onWalkStart(handler, options) {
            return listen("walkStart", this.id, handler, options, this.id + ".onWalkStart");
        }
        onStop(handler, options) {
            return listen("walkEnd", this.id, handler, options, this.id + ".onStop");
        }
    }
    const turnBy = (id, dx, dy) => host.act(id, "turn", numberOf(dx, "dx"), numberOf(dy, "dy"));
    class Look extends Component {
        get turning() {
            return this.touching;
        }
        recenter() {
            this.reset();
        }
        turn(dx, dy) {
            turnBy(this.id, dx, dy);
        }
        setSensitivity(x, y) {
            this[tuneMark](sensitivityChange(x, y));
        }
        resetSensitivity() {
            this[tuneMark]({ reset: "sensitivity" });
        }
        onTurnStart(handler, options) {
            return this.onTouchStart(handler, options);
        }
        onTurnEnd(handler, options) {
            return this.onTouchEnd(handler, options);
        }
    }
    class Camera extends Look {
        get locked() {
            return host.locked();
        }
        lock() {
            host.act("", "lock", 0, 0);
        }
        unlock() {
            host.act("", "unlock", 0, 0);
        }
        toggleLock() {
            host.act("", "toggleLock", 0, 0);
        }
        onLock(handler, options) {
            return listen("lock", "", handler, options, this.id + ".onLock");
        }
        onUnlock(handler, options) {
            return listen("unlock", "", handler, options, this.id + ".onUnlock");
        }
    }
    class PadCamera extends Look {}
    class FreeLook extends Component {
        get looking() {
            return this.touching;
        }
        begin() {
            this.press();
        }
        end() {
            this.release();
        }
        turn(dx, dy) {
            turnBy(this.id, dx, dy);
        }
        setSensitivity(x, y) {
            this[tuneMark](sensitivityChange(x, y));
        }
        resetSensitivity() {
            this[tuneMark]({ reset: "sensitivity" });
        }
        onStart(handler, options) {
            return this.onTouchStart(handler, options);
        }
        onEnd(handler, options) {
            return this.onTouchEnd(handler, options);
        }
    }
    class Skill extends Component {
        get aiming() {
            return statusOf(this.id).aiming;
        }
        aim() {
            this.press();
        }
        cast() {
            if (settingsOf(this).cast === "manual") {
                tapSlot(this.id, "cast");
            } else {
                this.release();
            }
        }
        cancel() {
            tapSlot(this.id, "cancel");
        }
        turn(dx, dy) {
            turnBy(this.id, dx, dy);
        }
        setRadius(radius) {
            this[tuneMark](radiusChange(radius));
        }
        resetRadius() {
            this[tuneMark]({ reset: "radius" });
        }
        setSensitivity(x, y) {
            this[tuneMark](sensitivityChange(x, y));
        }
        resetSensitivity() {
            this[tuneMark]({ reset: "sensitivity" });
        }
        onAimStart(handler, options) {
            return listen("aimStart", this.id, handler, options, this.id + ".onAimStart");
        }
        onCast(handler, options) {
            return listen("cast", this.id, handler, options, this.id + ".onCast");
        }
        onCancel(handler, options) {
            return listen("cancel", this.id, handler, options, this.id + ".onCancel");
        }
    }
    class Dial extends Component {
        get open() {
            return this.touching;
        }
        get cell() {
            return statusOf(this.id).cell ?? -1;
        }
        get cells() {
            return settingsOf(this).cells ?? 8;
        }
        choose(cell) {
            const cells = this.cells;
            if (!(Number.isInteger(cell) && cell >= 0 && cell < cells)) {
                throw new RangeError("GS-API-017 the cell must be a whole number from 0 to " + (cells - 1));
            }
            const radians = (((settingsOf(this).firstDeg ?? 0) + (cell * 360) / cells) * Math.PI) / 180;
            const id = this.id;
            return act(async () => {
                host.press(id, true);
                try {
                    await host.sleep(50);
                    host.act(id, "turn", 100 * Math.sin(radians), -100 * Math.cos(radians));
                    await host.sleep(50);
                } finally {
                    host.press(id, false);
                }
            });
        }
        onOpen(handler, options) {
            return this.onTouchStart(handler, options);
        }
        onChoose(handler, options) {
            return listen("choose", this.id, handler, options, this.id + ".onChoose");
        }
    }
    class MultiPress extends Component {
        get places() {
            const points = settingsOf(this).points;
            return (Array.isArray(points) ? points.length : 1) + 1;
)js",
    R"js(        }
        get holding() {
            return this.touching;
        }
        holdFor(durationMs) {
            return this.hold(durationMs);
        }
        toggleHold() {
            if (this.touching) {
                this.release();
            } else {
                this.press();
            }
        }
        onPressed(handler, options) {
            return this.onTouchStart(handler, options);
        }
        onReleased(handler, options) {
            return this.onTouchEnd(handler, options);
        }
    }
    class TempCursor extends Component {
        get showing() {
            return this.touching;
        }
        onShow(handler, options) {
            return this.onTouchStart(handler, options);
        }
        onHide(handler, options) {
            return this.onTouchEnd(handler, options);
        }
    }
    class ActionWheel extends Component {
        get open() {
            return this.touching;
        }
        get cell() {
            return statusOf(this.id).cell ?? -1;
        }
        get cells() {
            const cells = settingsOf(this).cells;
            return Array.isArray(cells) ? cells.length : 8;
        }
        get names() {
            const cells = settingsOf(this).cells;
            return Array.isArray(cells) ? cells.map((cell) => (typeof cell?.name === "string" ? cell.name : ""))
                : Array.from({ length: 8 }, () => "");
        }
        choose(cell) {
            const cells = this.cells;
            if (!(Number.isInteger(cell) && cell >= 0 && cell < cells)) {
                throw new RangeError("GS-API-017 the cell must be a whole number from 0 to " + (cells - 1));
            }
            const radians = (cell * 2 * Math.PI) / cells;
            const id = this.id;
            return act(async () => {
                host.press(id, true);
                try {
                    await host.sleep(50);
                    host.act(id, "turn", 100 * Math.sin(radians), -100 * Math.cos(radians));
                    await host.sleep(50);
                } finally {
                    host.press(id, false);
                }
            });
        }
        onOpen(handler, options) {
            return this.onTouchStart(handler, options);
        }
        onChoose(handler, options) {
            const names = () => this.names;
            const named = typeof handler === "function"
                ? (event) => handler(freeze({ ...event, name: names()[event?.cell] ?? "" }))
                : handler;
            return listen("choose", this.id, named, options, this.id + ".onChoose");
        }
    }
    const kinds = { tap: Tap, hold: Hold, longPress: LongPress, turbo: Turbo, swipe: Swipe, pinch: Pinch, wasd: Wasd,
        rightWalk: RightWalk, padStick: PadStick, camera: Camera, padCamera: PadCamera, freeLook: FreeLook, skill: Skill,
        dial: Dial, multiPress: MultiPress, tempCursor: TempCursor, actionWheel: ActionWheel };
    const slotsOf = { tap: ["press"], hold: ["press"], longPress: ["press"], turbo: ["press"], swipe: ["press"],
        pinch: ["zoomIn", "zoomOut"], wasd: ["up", "down", "left", "right", "walk", "sprint"], rightWalk: ["walkTo", "stop"],
        padStick: ["stick"], camera: ["look"], padCamera: ["look"], freeLook: ["hold", "look"],
        skill: ["press", "look", "cancel", "cast"], dial: ["press", "look"], multiPress: ["press"], tempCursor: ["press"],
        actionWheel: ["press", "look"] };
    class Variable {
        #id;
        #name;
        constructor(token, info) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
            this.#id = info.id;
            this.#name = info.name;
        }
        get id() {
            return this.#id;
        }
        get name() {
            return this.#name;
        }
        get value() {
            const value = host.stateValue(this.#id);
            if (reading !== null) {
                reading.set(this.#id, value);
            }
            return value;
        }
        set value(next) {
            if (typeof next !== "boolean" && typeof next !== "string" &&
                !(typeof next === "number" && Number.isFinite(next))) {
                throw new TypeError("GS-API-010 a variable holds true or false, a finite number or a string");
            }
            host.setState(this.#id, next);
            changed(this.#id, next);
        }
        toggle() {
            this.value = !this.value;
        }
        onChange(handler, options) {
            return listen("state", this.#id, handler, options, this.#id + ".onChange");
        }
    }
    const keyAliases = { Esc: "Escape", Ctrl: "ControlLeft", Control: "ControlLeft", Shift: "ShiftLeft", Alt: "AltLeft",
        Up: "ArrowUp", Down: "ArrowDown", Left: "ArrowLeft", Right: "ArrowRight", Return: "Enter" };
    const canonicalKey = (name) => {
        if (/^[A-Za-z]$/.test(name)) {
            return "Key" + name.toUpperCase();
        }
        if (/^[0-9]$/.test(name)) {
            return "Digit" + name;
        }
        if (Object.hasOwn(keyAliases, name)) {
            return keyAliases[name];
        }
        if (/^Wheel(Up|Down|Left|Right)$/.test(name)) {
            return "Mouse." + name;
        }
        if (/^Mouse[A-Z0-9]/.test(name)) {
            return "Mouse." + name.slice(5);
        }
        if (/^Gamepad[A-Z]/.test(name)) {
            return "Gamepad." + name.slice(7);
        }
        return name;
    };
    const claimed = new Set();
    const claim = (name) => {
        if (claimed.has(name)) {
            return;
        }
        if (!host.claimKey(name)) {
            throw new RangeError("GS-API-013 \"" + name + "\" is not the name of a key, mouse button or gamepad button");
        }
        claimed.add(name);
    };
    class Key {
        #name;
        constructor(token, name) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
            this.#name = name;
        }
        get name() {
            return this.#name;
        }
        get isDown() {
            return keyEntry(this.#name).down;
        }
        get pressedAt() {
            return keyEntry(this.#name).pressedAt;
        }
        get heldMs() {
            const entry = keyEntry(this.#name);
            return entry.down && entry.pressedAt !== null ? now() - entry.pressedAt : 0;
        }
        #on(kind, handler, options, label) {
            claim(this.#name);
            return listen(kind, this.#name, handler, options, this.#name + "." + label);
        }
        onPress(handler, options) {
            return this.#on("keyPress", handler, options, "onPress");
        }
        onRelease(handler, options) {
            return this.#on("keyRelease", handler, options, "onRelease");
        }
        whileHeld(handler, options) {
            return this.#on("keyHeld", handler, options, "whileHeld");
        }
        onTap(handler, options) {
            return this.#on("keyTap", handler, options, "onTap");
        }
        onDoubleTap(handler, options) {
            return this.#on("keyDouble", handler, options, "onDoubleTap");
        }
        onLongPress(durationMs, handler, options) {
            const scope = scopeOf(options, "task");
            const ms = durationOf(durationMs, 500);
            const listener = makeListener(handler, options, this.#name + ".onLongPress");
            claim(this.#name);
            const entry = keyEntry(this.#name);
            const long = { ms, listener };
            entry.longs.push(long);
            const dispose = () => {
                if (!listener.active) {
                    return;
                }
                listener.active = false;
                entry.longs = entry.longs.filter((each) => each !== long);
                stopAll(listener);
            };
            ownAs(dispose, scope);
            return disposable(dispose);
        }
    }
    const keyObjects = new Map();
    const keysTable = new Proxy(Object.create(null), {
        get(target, property) {
            if (typeof property !== "string" || property === "then" || property === "toJSON") {
                return undefined;
            }
            const name = canonicalKey(property);
            let key = keyObjects.get(name);
            if (key === undefined) {
                key = freeze(new Key(world, name));
                keyObjects.set(name, key);
            }
            return key;
        },
        set() {
            return false;
        },
        defineProperty() {
            return false;
        },
        deleteProperty() {
            return false;
        },
    });
    class Gate {
        #open;
        constructor(token, open) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
            this.#open = open;
        }
        get isOpen() {
            return this.#open;
        }
        open() {
            this.#open = true;
        }
        close() {
            this.#open = false;
        }
        toggle() {
            this.#open = !this.#open;
        }
        run(action) {
            if (typeof action !== "function") {
                throw new TypeError("GS-API-008 the action must be a function");
            }
            return this.#open ? action() : undefined;
        }
    }
    class Stopwatch {
        #start;
        #lap;
        constructor(token) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
            this.#start = now();
            this.#lap = this.#start;
        }
        get elapsedMs() {
            return now() - this.#start;
        }
        reset() {
            this.#start = now();
            this.#lap = this.#start;
        }
        lap() {
            const at = now();
            const length = at - this.#lap;
            this.#lap = at;
            return length;
        }
    }
    class Finger {
        #id;
        #down = true;
        constructor(token, id) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
            this.#id = id;
        }
        get down() {
            return this.#down;
        }
        move(first, second, third) {
            const [x, y] = pointOf(first, second);
            const given = first !== null && typeof first === "object" ? second ?? third : third;
            const ms = given === undefined ? 0 : durationOf(given, 0);
            if (!this.#down) {
                throw new RangeError("GS-API-033 the finger was already lifted");
            }
            const id = this.#id;
            return act(async () => {
                host.fingerMove(id, x, y, ms);
                if (ms > 0) {
                    await host.sleep(ms);
                }
            });
        }
        up() {
            if (this.#down) {
                this.#down = false;
                host.fingerUp(this.#id);
            }
        }
    }
    class ComponentFinger {
        #finger = null;
        constructor(token) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
        }
        get isDown() {
            return this.#finger !== null && this.#finger.down;
        }
        down(first, second) {
            if (this.isDown) {
                this.#finger.up();
            }
            const [x, y] = pointOf(first, second);
            this.#finger = freeze(new Finger(world, host.fingerDown(x, y)));
            return this.#finger;
        }
        move(first, second, third) {
            if (!this.isDown) {
                throw new RangeError("GS-API-033 the finger is not down");
            }
            return this.#finger.move(first, second, third);
        }
        up() {
            if (this.#finger !== null) {
                this.#finger.up();
                this.#finger = null;
            }
        }
    }
    const hooked = new WeakMap();
    const eventName = (name) => /^on[A-Z]/.test(name) || name === "whileHeld";
    for (const kind of [Component, Tap, Hold, LongPress, Turbo, Swipe, Pinch, Stick, Wasd, PadStick, RightWalk, Look,
        Camera, PadCamera, FreeLook, Skill, Dial, MultiPress, TempCursor, ActionWheel]) {
        for (const name of Object.getOwnPropertyNames(kind.prototype).filter(eventName)) {
            const listenTo = kind.prototype[name];
            defineProperty(kind.prototype, name, {
                value: {
                    [name](handler, options) {
                        if (handler === undefined || (typeof handler !== "function" && hooked.get(this)?.has(name))) {
                            return undefined;
                        }
                        return listenTo.call(this, handler, options);
                    },
                }[name],
            });
        }
    }
    for (const kind of [Hint, Interface, Component, Tap, Hold, LongPress, Turbo, Swipe, Pinch, Stick, Wasd, PadStick,
        RightWalk, Look, Camera, PadCamera, FreeLook, Skill, Dial, MultiPress, TempCursor, ActionWheel, Variable, Key, Gate, Stopwatch,
        Finger, ComponentFinger]) {
        defineProperty(kind.prototype, Symbol.toStringTag, { value: kind.name });
        freeze(kind.prototype);
    }
    const table = (list, make) => {
        const result = Object.create(null);
        for (const info of list) {
            result[info.id] = freeze(make(info));
        }
        return freeze(result);
    };
    const placedControls = new Map();
    const mountable = [];
    const buildControls = () => {
        const result = Object.create(null);
        mountable.length = 0;
        childIds.clear();
        for (const info of host.controls()) {
            const settings = parsedSettings(info.props, info.id);
            if (typeof settings.parent === "string" && typeof settings.child === "string") {
)js",
    R"js(                childIds.set(settings.parent + "\n" + settings.child, info.id);
            }
            if (info.type === "component") {
                mountable.push(info);
                defineProperty(result, info.id, { enumerable: true, get: () => placedControls.get(info.id) ?? null });
                continue;
            }
            const made = freeze(new (kinds[info.type] ?? Component)(world, info));
            if (typeof settings.component === "string" && settings.component !== "") {
                mountable.push(info);
                defineProperty(result, info.id, { enumerable: true, get: () => placedControls.get(info.id) ?? made });
            } else {
                result[info.id] = made;
            }
        }
        return freeze(result);
    };
    let controlsTable = buildControls();
    const takeOver = (made, Kind, own) => {
        const names = [];
        for (let proto = own.prototype; proto !== null && proto !== Object.prototype; proto = Object.getPrototypeOf(proto)) {
            for (const name of Object.getOwnPropertyNames(proto).filter(eventName)) {
                if (!names.includes(name) && typeof Kind.prototype[name] === "function" &&
                    Kind.prototype[name] !== own.prototype[name]) {
                    names.push(name);
                }
            }
        }
        hooked.set(made, new Set(names));
        for (const name of names) {
            const hook = Kind.prototype[name];
            const builtIn = own.prototype[name];
            defineProperty(made, name, {
                configurable: true,
                writable: true,
                value: (first, options) => (typeof first === "function" ? builtIn.call(made, first, options)
                                                                         : hook.call(made, first)),
            });
        }
        for (const name of names) {
            const hook = Kind.prototype[name];
            own.prototype[name].call(made, (event) => hook.call(made, event), { consume: false });
        }
    };
    const mountComponents = (entries) => {
        const classes = new Map();
        for (const entry of Array.isArray(entries) ? entries : []) {
            if (Array.isArray(entry)) {
                classes.set(entry[0], { Kind: entry[1], children: Array.isArray(entry[2]) ? entry[2] : [] });
            }
        }
        for (const info of mountable) {
            const settings = parsedSettings(info.props, info.id);
            const { Kind, children } = classes.get(settings.component) ?? {};
            if (typeof Kind !== "function" || !(Kind.prototype instanceof Component)) {
                globalThis.log.warn(info.id + ": " + settings.component + " has no default export that extends Component");
                continue;
            }
            const builtIn = builtInOf(Kind);
            const own = info.type === "component" ? undefined : kinds[info.type];
            if (builtIn !== own) {
                globalThis.log.warn(info.id + ": " + settings.component + (builtIn === undefined
                    ? " does not extend " + own.name
                    : " extends " + builtIn.name + "; place it on the picture again"));
                continue;
            }
            const slots = own === undefined ? [] : slotsOf[info.type] ?? [];
            const given = { ...(settings.props ?? {}) };
            for (const [name, binding] of Object.entries(settings.inputs ?? {})) {
                if (!slots.includes(name)) {
                    given[name] = typeof binding === "string" ? binding : binding?.input;
                }
            }
            for (const [name, point] of Object.entries(settings.points ?? {})) {
                given[name] = point;
            }
            for (const [name, spec] of Object.entries(declaredProps(Kind))) {
                if (spec?.kind === "key" && slots.includes(name)) {
                    globalThis.log.warn(info.id + ": the key property " + name + " has the name of a key of " + own.name +
                        " and is left out");
                    given[name] = null;
                }
            }
            try {
                if (own === undefined) {
                    placedControls.set(info.id, new Kind(placed, { id: info.id, name: info.name, enabled: info.enabled,
                        at: settings.at, given, children }));
                    continue;
                }
                const made = new Kind(world, { id: info.id, name: info.name, type: info.type, props: info.props, given,
                    children });
                takeOver(made, Kind, own);
                placedControls.set(info.id, made);
                Promise.resolve().then(() => made.setup());
            } catch (error) {
                globalThis.log.error(info.id + ": " + (error?.message ?? String(error)));
            }
        }
    };
    defineProperty(globalThis, "controls", { ...replaceable, value: controlsTable });
    defineProperty(globalThis, "Component", { ...replaceable, value: Component });
    for (const kind of Object.values(kinds)) {
        defineProperty(globalThis, kind.name, { ...replaceable, value: kind });
    }
    defineProperty(globalThis, "defineInterface", { ...replaceable, value: defineInterface });
    let varsTable = table(host.states(), (info) => new Variable(world, info));
    defineProperty(globalThis, "vars", { ...replaceable, value: varsTable });
    profileTables.rebuild = () => {
        controlsTable = buildControls();
        varsTable = table(host.states(), (info) => new Variable(world, info));
        defineProperty(globalThis, "controls", { ...replaceable, value: controlsTable });
        defineProperty(globalThis, "vars", { ...replaceable, value: varsTable });
    };
    defineProperty(globalThis, "keys", { ...replaceable, value: keysTable });
    defineProperty(globalThis, "globals", {
        ...replaceable,
        value: freeze({
            get(name) {
                return host.global(nameOf(name));
            },
            set(name, value) {
                const json = JSON.stringify(value);
                if (json === undefined) {
                    throw new TypeError("GS-API-006 global values must be JSON values (no functions or undefined)");
                }
                host.setGlobal(nameOf(name), json);
            },
            onChange(name, handler, options) {
                return listen("global", nameOf(name), handler, options, "globals." + name + ".onChange");
            },
        }),
    });
)js",
    R"js(    const jobListeners = new Map();
    const jobOf = (extension, job, args) => {
        const started = host.call("native.jobStart", JSON.stringify({ extension, job, args }));
        const id = String(started.id);
        const listeners = { progress: [], log: [], output: [] };
        jobListeners.set(id, listeners);
        const result = host.request("native.jobResult", JSON.stringify({ id }));
        result.then(() => jobListeners.delete(id), () => jobListeners.delete(id));
        const handle = freeze({
            result,
            onProgress(listener) {
                if (typeof listener === "function") {
                    listeners.progress.push(listener);
                }
                return handle;
            },
            onLog(listener) {
                if (typeof listener === "function") {
                    listeners.log.push(listener);
                }
                return handle;
            },
            onOutput(listener) {
                if (typeof listener === "function") {
                    listeners.output.push(listener);
                }
                return handle;
            },
            async follow(progress, done, failed) {
                if (typeof progress === "function") {
                    listeners.progress.push(progress);
                }
                let value;
                try {
                    value = await result;
                } catch (error) {
                    if (typeof failed !== "function") {
                        throw error;
                    }
                    await failed(error);
                    return;
                }
                if (typeof done === "function") {
                    await done(value);
                }
            },
            cancel() {
                host.call("native.jobCancel", JSON.stringify({ id }));
            },
        });
        return handle;
    };
    const tellJob = (list, first, second) => {
        for (const listener of [...list]) {
            try {
                listener(first, second);
            } catch (error) {
                Promise.reject(error);
            }
        }
    };
    serviceEvents.set("job", (id, value) => {
        const listeners = jobListeners.get(id);
        if (listeners === undefined || value === null || typeof value !== "object") {
            return;
        }
        if (value.kind === "progress") {
            tellJob(listeners.progress, value.fraction, value.text);
        } else if (value.kind === "log") {
            tellJob(listeners.log, value.level, value.text);
        } else if (value.kind === "output") {
            tellJob(listeners.output, value.value);
        }
    });
    serviceEvents.set("extEvent", (topic, value) => reactAll("extEvent:" + topic, { topic, value }));
    const extensionsOf = () => {
        const root = Object.create(null);
        defineProperty(root, "call", { value: serviceCall });
        defineProperty(root, "provide", { value: serviceProvide });
        for (const node of host.nodes()) {
            let level = root;
            let blocked = false;
            for (const part of node.owner) {
                const next = level[part];
                if (next === undefined) {
                    const made = Object.create(null);
                    level[part] = made;
                    level = made;
                } else if (typeof next === "function") {
                    blocked = true;
                    break;
                } else {
                    level = next;
                }
            }
            if (blocked || node.name in level) {
                continue;
            }
            const extension = node.extension;
            const name = node.name;
            const call = node.job
                ? {
                      [name](args = {}) {
                          return jobOf(extension, name, args);
                      },
                  }[name]
                : {
                      [name](...values) {
                          return host.callNode(extension, name, values);
                      },
                  }[name];
            defineProperty(call, "length", { value: node.job ? 1 : node.count });
            level[name] = call;
        }
        const seal = (level) => {
            for (const value of Object.values(level)) {
                if (typeof value !== "function") {
                    seal(value);
                }
            }
            return freeze(level);
        };
        return seal(root);
    };
    defineProperty(globalThis, "ext", { ...replaceable, value: extensionsOf() });
    extensionTables.rebuild = () => {
        defineProperty(globalThis, "ext", { ...replaceable, value: extensionsOf() });
    };
    const base64Letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const base64Values = new Map(Array.from(base64Letters, (letter, index) => [letter, index]));
    const toBase64 = (bytes) => {
        let text = "";
        for (let at = 0; at < bytes.length; at += 3) {
            const rest = bytes.length - at;
            const triple = (bytes[at] << 16) | ((rest > 1 ? bytes[at + 1] : 0) << 8) | (rest > 2 ? bytes[at + 2] : 0);
            text += base64Letters[(triple >> 18) & 63] + base64Letters[(triple >> 12) & 63] +
                (rest > 1 ? base64Letters[(triple >> 6) & 63] : "=") + (rest > 2 ? base64Letters[triple & 63] : "=");
        }
        return text;
    };
    const fromBase64 = (text) => {
        const letters = typeof text === "string" ? text : "";
        const bytes = new Uint8Array(Math.floor((letters.replace(/=+$/, "").length * 3) / 4));
        let buffer = 0;
        let bits = 0;
        let at = 0;
        for (const letter of letters) {
            const value = base64Values.get(letter);
            if (value === undefined) {
                continue;
            }
            buffer = ((buffer << 6) | value) & 0xFFFFFF;
            bits += 6;
            if (bits >= 8) {
                bits -= 8;
                if (at < bytes.length) {
                    bytes[at] = (buffer >> bits) & 255;
                }
                at += 1;
            }
        }
        return bytes;
    };
    const utf8Of = (text) => {
        const bytes = [];
        for (const character of text) {
            const code = character.codePointAt(0);
            if (code < 0x80) {
                bytes.push(code);
            } else if (code < 0x800) {
                bytes.push(0xC0 | (code >> 6), 0x80 | (code & 63));
            } else if (code < 0x10000) {
                bytes.push(0xE0 | (code >> 12), 0x80 | ((code >> 6) & 63), 0x80 | (code & 63));
            } else {
                bytes.push(0xF0 | (code >> 18), 0x80 | ((code >> 12) & 63), 0x80 | ((code >> 6) & 63), 0x80 | (code & 63));
            }
        }
        return Uint8Array.from(bytes);
    };
    const hardwareBytes = (value, what) => {
        if (value instanceof Uint8Array) {
            return value;
        }
        if (value instanceof ArrayBuffer) {
            return new Uint8Array(value);
        }
        if (ArrayBuffer.isView(value)) {
            return new Uint8Array(value.buffer, value.byteOffset, value.byteLength);
        }
        if (Array.isArray(value) && value.every((each) => Number.isInteger(each) && each >= 0 && each <= 255)) {
            return Uint8Array.from(value);
        }
        throw new TypeError("GS-API-085 " + what + " must be a Uint8Array or a list of bytes from 0 to 255");
    };
    const bluetoothBase = "-0000-1000-8000-00805f9b34fb";
    const hardwareUuid = (value, what) => {
        let text = typeof value === "string" ? value : "";
        if (text.length >= 2 && text.startsWith("{") && text.endsWith("}")) {
            text = text.slice(1, -1);
        }
        if (text.length > 2 && /^0[xX]/.test(text)) {
            text = text.slice(2);
        }
        if (/^[0-9A-Fa-f]{4}$/.test(text)) {
            return "0000" + text.toLowerCase() + bluetoothBase;
        }
        if (/^[0-9A-Fa-f]{8}$/.test(text)) {
            return text.toLowerCase() + bluetoothBase;
        }
        if (/^[0-9A-Fa-f]{8}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{12}$/.test(text)) {
            return text.toLowerCase();
        }
        throw new TypeError("GS-API-085 " + what + " must be a Bluetooth UUID such as \"180d\" or " +
            "\"6e400001-b5a3-f393-e0a9-e50e24dcca9e\"");
    };
    const hardwareText = (value, what) => {
        if (typeof value !== "string" || value === "") {
            throw new TypeError("GS-API-085 " + what + " must be a string that is not empty");
        }
        return value;
    };
    const reportIdOf = (value) => {
        if (!Number.isInteger(value) || value < 0 || value > 255) {
            throw new RangeError("GS-API-085 a report id is a whole number from 0 to 255");
        }
        return value;
    };
    const hardwareCall = (service, value) => host.call(service, JSON.stringify(value));
    const hardwareRequest = (service, value) => host.request(service, JSON.stringify(value));
    const hardwareDevices = new Map();
    const hardwareClaims = new Map();
    const hardwareResourceOf = (value) => {
        if (typeof value !== "string" || value.length > 260 || !/^(serial|ble|hid|usb):[^\u0000-\u001f]+$/i.test(value)) {
            throw new TypeError("GS-API-085 the resource names hardware as serial:COM9, ble:AA:BB:CC:DD:EE:FF, " +
                "hid: and the device path, or usb:vid:pid:serial number");
        }
        return value;
    };
    const releaseClaim = (name) => {
        const entry = hardwareClaims.get(name);
        if (entry?.listener) {
            entry.listener.active = false;
        }
        hardwareClaims.delete(name);
        hardwareCall("hardware.release", { resource: name });
    };
    const deviceStates = new WeakMap();
    const deviceState = (device) => {
        const state = deviceStates.get(device);
        if (state === undefined) {
            throw new TypeError("Illegal invocation");
        }
        return state;
    };
    const openState = (device) => {
        const state = deviceState(device);
        if (!state.open) {
            throw new RangeError("GS-API-084 the device is not open");
        }
        return state;
    };
    const hardwareListen = (set, handler, options, label, fallback) => {
        const scope = scopeOf(options, fallback);
        const listener = makeListener(handler, { again: options?.again ?? "queue" }, label);
        set.add(listener);
        const dispose = () => {
            if (!listener.active) {
                return;
            }
            listener.active = false;
            listener.queued.length = 0;
            set.delete(listener);
        };
        ownAs(dispose, scope);
        return disposable(dispose);
    };
    const hardwareEnded = (state, reason, message) => {
        if (!state.open) {
            return;
        }
        state.open = false;
        hardwareDevices.delete(state.handle);
        if (reason !== undefined) {
            for (const listener of [...state.closes]) {
                react(listener, { reason, message });
            }
)js",
    R"js(        }
        for (const listener of state.closes) {
            listener.active = false;
        }
        state.closes.clear();
    };
    class HardwareDevice {
        constructor(token, state) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
            deviceStates.set(this, state);
        }
        get id() {
            return deviceState(this).id;
        }
        get kind() {
            return deviceState(this).kind;
        }
        get name() {
            return deviceState(this).name;
        }
        get isOpen() {
            return deviceState(this).open;
        }
        close() {
            const state = deviceState(this);
            if (!state.open) {
                return Promise.resolve();
            }
            hardwareCall("hardware.close", { handle: state.handle });
            hardwareEnded(state);
            return Promise.resolve();
        }
        onClose(handler, options) {
            const state = openState(this);
            return hardwareListen(state.closes, handler, options, state.name + ".onClose", state.scope);
        }
    }
    class SerialDevice extends HardwareDevice {
        write(data) {
            const state = openState(this);
            const bytes = typeof data === "string" ? utf8Of(data) : hardwareBytes(data, "the data");
            return hardwareRequest("hardware.write", { handle: state.handle, data: toBase64(bytes) }).then(() => undefined);
        }
        setSignals(signals) {
            const state = openState(this);
            if (signals === null || typeof signals !== "object") {
                throw new TypeError("GS-API-085 the signals must be an object such as { dtr: true, rts: false }");
            }
            const ask = { handle: state.handle, op: "signals" };
            for (const line of ["dtr", "rts"]) {
                if (signals[line] === undefined) {
                    continue;
                }
                if (typeof signals[line] !== "boolean") {
                    throw new TypeError("GS-API-085 " + line + " must be true or false");
                }
                ask[line] = signals[line];
            }
            return hardwareRequest("hardware.control", ask).then(() => undefined);
        }
        onData(handler, options) {
            const state = openState(this);
            return hardwareListen(state.data, handler, options, state.name + ".onData", state.scope);
        }
    }
    class HidDevice extends HardwareDevice {
        sendReport(report, data) {
            const state = openState(this);
            return hardwareRequest("hardware.write", { handle: state.handle, report: reportIdOf(report),
                data: toBase64(hardwareBytes(data, "the report")) }).then(() => undefined);
        }
        sendFeature(report, data) {
            const state = openState(this);
            return hardwareRequest("hardware.control", { handle: state.handle, op: "sendFeature",
                report: reportIdOf(report), data: toBase64(hardwareBytes(data, "the report")) }).then(() => undefined);
        }
        getFeature(report) {
            const state = openState(this);
            return hardwareRequest("hardware.control", { handle: state.handle, op: "getFeature", report: reportIdOf(report) })
                .then((answer) => fromBase64(answer?.data));
        }
        onReport(handler, options) {
            const state = openState(this);
            return hardwareListen(state.data, handler, options, state.name + ".onReport", state.scope);
        }
    }
    class BleDevice extends HardwareDevice {
        services() {
            const state = openState(this);
            const listOf = (value) => (Array.isArray(value) ? value : []);
            return hardwareRequest("hardware.control", { handle: state.handle, op: "services" }).then((answer) =>
                freeze(listOf(answer).map((service) => freeze({
                    uuid: String(service?.uuid ?? ""),
                    characteristics: freeze(listOf(service?.characteristics).map((each) => freeze({
                        uuid: String(each?.uuid ?? ""),
                        properties: freeze(listOf(each?.properties).map(String)),
                    }))),
                }))));
        }
        read(service, characteristic) {
            const state = openState(this);
            return hardwareRequest("hardware.control", { handle: state.handle, op: "read",
                service: hardwareUuid(service, "the service"),
                characteristic: hardwareUuid(characteristic, "the characteristic") })
                .then((answer) => fromBase64(answer?.data));
        }
        write(service, characteristic, data, options) {
            const state = openState(this);
            if (options !== undefined && (options === null || typeof options !== "object")) {
                throw new TypeError("GS-API-085 the options must be an object such as { response: false }");
            }
            const response = options?.response ?? true;
            if (typeof response !== "boolean") {
                throw new TypeError("GS-API-085 response must be true or false");
            }
            return hardwareRequest("hardware.write", { handle: state.handle,
                service: hardwareUuid(service, "the service"),
                characteristic: hardwareUuid(characteristic, "the characteristic"),
                data: toBase64(hardwareBytes(data, "the value")), response }).then(() => undefined);
        }
        subscribe(service, characteristic, handler, options) {
            const state = openState(this);
            const serviceId = hardwareUuid(service, "the service");
            const characteristicId = hardwareUuid(characteristic, "the characteristic");
            const listener = makeListener(handler, { again: options?.again ?? "queue" }, state.name + ".subscribe");
            const key = serviceId + "/" + characteristicId;
            const scope = scopeOf(options, state.scope);
            const ask = (on) => hardwareRequest("hardware.control", { handle: state.handle, op: "subscribe",
                service: serviceId, characteristic: characteristicId, on });
            let set = state.notify.get(key);
            const first = set === undefined;
            if (first) {
                set = new Set();
                state.notify.set(key, set);
            }
            set.add(listener);
            const drop = (turnOff) => {
                if (!listener.active) {
                    return;
                }
                listener.active = false;
                listener.queued.length = 0;
                set.delete(listener);
                if (set.size === 0 && state.notify.get(key) === set) {
                    state.notify.delete(key);
                    if (turnOff && state.open) {
                        ask(false);
                    }
                }
            };
            const dispose = () => drop(true);
            ownAs(dispose, scope);
            const subscription = disposable(dispose);
            return (first ? ask(true) : Promise.resolve()).then(() => subscription, (error) => {
                drop(false);
                throw error;
            });
        }
    }
    for (const kind of [HardwareDevice, SerialDevice, HidDevice, BleDevice]) {
        defineProperty(kind.prototype, Symbol.toStringTag, { value: kind.name });
        freeze(kind.prototype);
    }
    serviceEvents.set("hardware", (handle, value) => {
        if (value?.type === "claimWanted") {
            const entry = hardwareClaims.get(String(value.resource ?? ""));
            if (entry?.listener) {
                react(entry.listener, { by: String(value.by ?? "") });
            }
            return;
        }
        const state = hardwareDevices.get(handle);
        if (state === undefined || value === null || typeof value !== "object") {
            return;
        }
        if (value.type === "data") {
            for (const listener of [...state.data]) {
                react(listener, { data: fromBase64(value.data) });
            }
        } else if (value.type === "report") {
            for (const listener of [...state.data]) {
                react(listener, { report: value.report, data: fromBase64(value.data) });
            }
        } else if (value.type === "notify") {
            for (const listener of [...(state.notify.get(value.service + "/" + value.characteristic) ?? [])]) {
                react(listener, { service: value.service, characteristic: value.characteristic,
                    data: fromBase64(value.data) });
            }
        } else if (value.type === "closed") {
            hardwareEnded(state, String(value.reason ?? "failed"), String(value.message ?? ""));
        }
    });
)js",
    R"js(    const hardwareKinds = ["serial", "hid", "ble"];
    const hardwareInfos = (list) => freeze((Array.isArray(list) ? list : []).map((entry) => {
        const info = { id: String(entry?.id ?? ""), kind: String(entry?.kind ?? ""), name: String(entry?.name ?? "") };
        if (typeof entry?.present === "boolean") {
            info.present = entry.present;
        }
        return freeze(info);
    }));
    const hardwareMade = (info, slot, scope) => {
        const state = { handle: String(info?.handle ?? ""), id: String(info?.id ?? ""), kind: String(info?.kind ?? ""),
            name: String(info?.name ?? ""), open: true, scope, data: new Set(), closes: new Set(), notify: new Map() };
        hardwareDevices.set(state.handle, state);
        const Kind = state.kind === "hid" ? HidDevice : state.kind === "ble" ? BleDevice : SerialDevice;
        const device = freeze(new Kind(world, state));
        const kept = slot.take(() => {
            if (state.open) {
                device.close();
            }
        });
        if (!kept) {
            throw new DOMException("The task ended before the device opened", "AbortError");
        }
        return device;
    };
    const inputSources = new Map();
    const inputKeyOf = (key) => {
        if (typeof key !== "string" || !/^[A-Za-z0-9_-]{1,32}$/.test(key)) {
            throw new TypeError("GS-API-085 a key of an input source is 1 to 32 letters, digits, _ or -");
        }
        return key;
    };
    const axisValueOf = (value, what) => {
        if (!(typeof value === "number" && value >= -1 && value <= 1)) {
            throw new RangeError("GS-API-085 " + what + " must be a number from -1 to 1");
        }
        return value;
    };
    class InputSource {
        #name;
        constructor(token, name) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
            this.#name = name;
        }
        get name() {
            return this.#name;
        }
        press(key) {
            hardwareCall("hardware.input", { source: this.#name, key: inputKeyOf(key), action: "press" });
        }
        release(key) {
            hardwareCall("hardware.input", { source: this.#name, key: inputKeyOf(key), action: "release" });
        }
        axis(key, x, y) {
            const ask = { source: this.#name, key: inputKeyOf(key), action: "axis", x: axisValueOf(x, "x") };
            if (y !== undefined) {
                ask.y = axisValueOf(y, "y");
            }
            hardwareCall("hardware.input", ask);
        }
    }
    defineProperty(InputSource.prototype, Symbol.toStringTag, { value: "InputSource" });
    freeze(InputSource.prototype);
    const hardwareLibrary = {
        "hardware.request": function request(options) {
            if (options === null || typeof options !== "object" || !hardwareKinds.includes(options.kind)) {
                throw new TypeError("GS-API-085 hardware.request() needs { kind: \"serial\" | \"hid\" | \"ble\" }");
            }
            if (options.filters !== undefined && !Array.isArray(options.filters)) {
                throw new TypeError("GS-API-085 filters must be a list of objects");
            }
            return hardwareRequest("hardware.request", { kind: options.kind, filters: options.filters ?? [] })
                .then(hardwareInfos);
        },
        "hardware.list": function list() {
            return hardwareInfos(hardwareCall("hardware.list", {}));
        },
        "hardware.open": function open(id, options) {
            const wanted = hardwareText(id, "the device id");
            if (options !== undefined && options !== null && typeof options !== "object") {
                throw new TypeError("GS-API-085 the options must be an object");
            }
            const scope = scopeOf(options, "task");
            const slot = adopt(scope, host.currentTask());
            const deviceOptions = { ...(options ?? {}) };
            delete deviceOptions.scope;
            return hardwareRequest("hardware.open", { id: wanted, options: deviceOptions })
                .then((made) => hardwareMade(made, slot, scope),
                (error) => {
                    slot.abandon();
                    throw error;
                });
        },
        "hardware.forget": function forget(id) {
            return hardwareRequest("hardware.forget", { id: hardwareText(id, "the device id") }).then(() => undefined);
        },
        "hardware.claim": function claim(resource, options) {
            const name = hardwareResourceOf(resource);
            if (options !== undefined && options !== null && typeof options !== "object") {
                throw new TypeError("GS-API-085 the options must be an object");
            }
            const onWanted = options?.onWanted;
            if (onWanted !== undefined && typeof onWanted !== "function") {
                throw new TypeError("GS-API-008 the handler must be a function");
            }
            const scope = scopeOf(options, "task");
            const entry = { listener: null, answered: false, live: true };
            const pending = hardwareRequest("hardware.claim", { resource: name, wait: options?.wait === true,
                yields: onWanted !== undefined });
            ownAs(() => {
                entry.live = false;
                if (hardwareClaims.get(name) === entry) {
                    releaseClaim(name);
                } else if (!entry.answered) {
                    hardwareCall("hardware.release", { resource: name });
                }
            }, scope);
            return pending.then((claimed) => {
                if (!entry.live) {
                    throw new DOMException("The task ended before the claim was made", "AbortError");
                }
                entry.answered = true;
                if (claimed !== true) {
                    return false;
                }
                if (onWanted !== undefined) {
                    entry.listener = makeListener(async ({ by }) => {
                        if ((await onWanted(by)) === true && hardwareClaims.get(name) === entry) {
                            releaseClaim(name);
                        }
                    }, { again: "ignore" }, "hardware.claim");
                }
                const previous = hardwareClaims.get(name);
                if (previous?.listener) {
                    previous.listener.active = false;
                }
                hardwareClaims.set(name, entry);
                return true;
            });
        },
        "hardware.release": function release(resource) {
            releaseClaim(hardwareResourceOf(resource));
        },
        "input.source": function source(name) {
            if (typeof name !== "string" || !/^[a-z0-9-]{1,32}$/.test(name)) {
                throw new TypeError("GS-API-085 an input source is named with 1 to 32 lowercase letters, digits or -");
            }
            let made = inputSources.get(name);
            if (made === undefined) {
                made = freeze(new InputSource(world, name));
                inputSources.set(name, made);
            }
            return made;
        },
    };
    const intervalOf = (value) => {
        const { least, most } = host.ranges.intervalMs;
        if (!(typeof value === "number" && value >= least && value <= most)) {
            throw new RangeError("GS-API-003 the interval must be from " + least + " to " + most + " milliseconds");
        }
        return value;
    };
    const timed = (ms, handler, options, label, repeat) => {
        const scope = scopeOf(options, "task");
        const listener = makeListener(handler, options, label);
        const ticker = host.spawn(async ({ signal }) => {
            do {
                await host.sleep(ms);
                react(listener, {});
            } while (repeat && !signal.aborted);
        }, label, {});
        const dispose = () => {
            if (!listener.active) {
                return;
            }
            listener.active = false;
            host.cancel(ticker);
            stopAll(listener);
        };
        ownAs(dispose, scope);
        return disposable(dispose);
    };
    const lookOptions = (options, waitMs, gapMs) => {
)js",
    R"js(        if (options !== undefined && (options === null || typeof options !== "object")) {
            throw new TypeError("GS-API-011 the options must be an object");
        }
        const { intervalMs = gapMs, again, ...find } = options ?? {};
        if (!(typeof intervalMs === "number" && intervalMs >= 50 && intervalMs <= 60000)) {
            throw new RangeError("GS-API-003 intervalMs must be from 50 to 60000 milliseconds");
        }
        if (waitMs === undefined) {
            return { intervalMs, find };
        }
        const { timeoutMs = waitMs, ...rest } = find;
        if (!(typeof timeoutMs === "number" && timeoutMs >= 1 && timeoutMs <= 600000)) {
            throw new RangeError("GS-API-003 timeoutMs must be from 1 to 600000 milliseconds");
        }
        return { timeoutMs, intervalMs, find: rest };
    };
    const lookBefore = (image, find, deadline) =>
        globalThis.vision.find(image, { ...find, timeoutMs: Math.min(10000, Math.max(1, Math.ceil(deadline - now()))) });
    const noPicture = (error) =>
        error instanceof Error && typeof error.message === "string" && error.message.startsWith("GS-API-021 ");
    const lookOrBlind = (image, find, deadline) =>
        lookBefore(image, find, deadline).then(
            (found) => ({ found }),
            (error) => {
                if (!noPicture(error)) {
                    throw error;
                }
                return { blind: error };
            });
    const changedOrBlind = (look) =>
        look.then(
            (changed) => ({ changed }),
            (error) => {
                if (!noPicture(error)) {
                    throw error;
                }
                return { blind: error };
            });
    const gapBefore = (intervalMs, deadline) => Math.max(1, Math.min(intervalMs, Math.ceil(deadline - now())));
    const timeoutError = (ms, what) =>
        new DOMException("GS-API-030 " + what + " did not come true within " + ms + " ms", "TimeoutError");
    const started = (each) => (typeof each === "function" ? Promise.resolve().then(each) : each);
    const once = new Set();
    const dones = new Map();
    const timers = new Map();
    const gates = new Map();
    const flips = new Map();
    const multiGates = new Map();
    const appCall = (request, value) => host.app(request, JSON.stringify(value ?? null));
    let changeWatches = 0;
    const capturedImage = (made) => {
        const image = {
            region: freeze({ x: made.x, y: made.y, width: made.width, height: made.height }),
            width: made.pixelWidth,
            height: made.pixelHeight,
            save(name) {
                return host.saveCapture(image, name);
            },
        };
        defineProperty(image, "capture", { value: made.capture });
        defineProperty(image, Symbol.toStringTag, { value: "CapturedImage" });
        return freeze(image);
    };
    const transitionMark = Symbol("transition");
    const callerSite = () => {
        for (const line of String(new Error().stack ?? "").split("\n")) {
            const found = /\(([^()]*):(\d+):\d+\)\s*$/.exec(line);
            if (found !== null && !found[1].startsWith("<") && found[1] !== "gamescrcpy") {
                return { file: found[1], line: Number(found[2]) };
            }
        }
        return { file: "", line: 0 };
    };
    const propOf = (kind, value, options, of) => {
        const result = { kind, value };
        if (typeof options?.label === "string") {
            result.label = options.label;
        }
        if (of !== undefined) {
            result.of = of;
        }
        return freeze(result);
    };
    const paramOf = (kind, value, options) => {
        const result = { kind, value };
        if (typeof options?.label === "string") {
            result.label = options.label;
        }
        if (kind === "number" && typeof options?.min === "number") {
            result.min = options.min;
        }
        if (kind === "number" && typeof options?.max === "number") {
            result.max = options.max;
        }
        return freeze(result);
    };
    const itemsOf = (value, what) => {
        if (!Array.isArray(value)) {
            throw new TypeError("GS-API-011 " + what + " must be a list");
        }
        return value;
    };
    const placeOf = (value, most) => {
        if (!Number.isInteger(value) || value < 0 || value > most) {
            throw new RangeError("GS-API-017 the position must be a whole number from 0 to " + most);
        }
        return value;
    };
    const mapOf = (value, what) => {
        if (!(value instanceof Map)) {
            throw new TypeError("GS-API-011 " + what + " must be a dictionary");
        }
        return value;
    };
    const setOf = (value, what) => {
        if (!(value instanceof Set)) {
            throw new TypeError("GS-API-011 " + what + " must be a set");
        }
        return value;
    };
    const textOf = (value, what) => {
        if (typeof value !== "string") {
            throw new TypeError("GS-API-011 " + what + " must be text");
        }
        return value;
    };
    const sorted = (list) => {
        list.sort((left, right) => {
            if (typeof left === "number" && typeof right === "number") {
                return left - right;
            }
            if (typeof left === "boolean" && typeof right === "boolean") {
                return left === right ? 0 : left ? -1 : 1;
            }
            const one = String(left);
            const two = String(right);
            return one < two ? -1 : one > two ? 1 : 0;
        });
        return list;
    };
    const utf8Text = (bytes) => {
        let text = "";
        for (let at = 0; at < bytes.length;) {
            const first = bytes[at];
            const size = first < 0x80 ? 1 : first >= 0xF8 ? 0 : first >= 0xF0 ? 4 : first >= 0xE0 ? 3 : first >= 0xC0 ? 2 : 0;
            let code = size === 1 ? first : first & (0x7F >> size);
            let good = size > 0 && at + size <= bytes.length;
            for (let index = 1; good && index < size; ++index) {
                good = (bytes[at + index] & 0xC0) === 0x80;
                code = (code << 6) | (bytes[at + index] & 63);
            }
            if (!good || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) {
                text += "\uFFFD";
                at += 1;
                continue;
            }
            text += String.fromCodePoint(code);
            at += size;
        }
        return text;
    };
    const netServers = new Map();
    const netRequest = (value) => {
        const bytes = fromBase64(value.body);
        let text;
        const read = () => {
            if (text === undefined) {
                text = utf8Text(bytes);
            }
            return text;
        };
        return freeze({
            method: String(value.method ?? ""),
            path: String(value.path ?? ""),
            query: freeze({ ...(value.query ?? {}) }),
            headers: freeze({ ...(value.headers ?? {}) }),
            bytes,
            get text() {
                return read();
            },
            json() {
                return JSON.parse(read());
            },
        });
    };
    const netAnswer = (value) => {
        if (value === undefined || value === null) {
            return { status: 204, headers: {}, body: "" };
        }
        if (typeof value === "string") {
            return { status: 200, headers: { "content-type": "text/plain; charset=utf-8" }, body: toBase64(utf8Of(value)) };
        }
        if (typeof value !== "object") {
            throw new TypeError("GS-API-101 a handler answers with an object, a text or nothing");
        }
        const status = value.status ?? 200;
        if (!Number.isInteger(status) || status < 100 || status > 599) {
            throw new RangeError("GS-API-101 the status of an answer is a whole number from 100 to 599");
        }
        const headers = {};
        for (const [name, given] of Object.entries(value.headers ?? {})) {
            headers[name] = String(given);
        }
        const type = (kind) => {
            if (!Object.keys(headers).some((name) => name.toLowerCase() === "content-type")) {
                headers["content-type"] = kind;
            }
        };
        let bytes = new Uint8Array(0);
        if (value.json !== undefined) {
            bytes = utf8Of(JSON.stringify(value.json));
            type("application/json; charset=utf-8");
        } else if (value.bytes !== undefined) {
            bytes = hardwareBytes(value.bytes, "the bytes of an answer");
            type("application/octet-stream");
        } else if (value.text !== undefined) {
            bytes = utf8Of(String(value.text));
            type("text/plain; charset=utf-8");
        }
        return { status, headers, body: toBase64(bytes) };
    };
    class NetServer {
        #state;
        constructor(token, state) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
            this.#state = state;
        }
        get port() {
            return this.#state.port;
        }
        get isOpen() {
            return this.#state.open;
        }
        close() {
            const state = this.#state;
            if (!state.open) {
                return;
            }
            state.open = false;
            state.listener.active = false;
            netServers.delete(state.handle);
            host.call("net.close", JSON.stringify({ handle: state.handle }));
        }
    }
    defineProperty(NetServer.prototype, Symbol.toStringTag, { value: "NetServer" });
    freeze(NetServer.prototype);
    serviceEvents.set("net", (handle, value) => {
        const state = netServers.get(handle);
        if (state === undefined || value === null || typeof value !== "object") {
            return;
        }
        if (value.type === "closed") {
            state.open = false;
            state.listener.active = false;
            netServers.delete(handle);
        } else if (value.type === "request") {
            react(state.listener, { id: Number(value.request), request: netRequest(value) });
        }
    });
    const netLibrary = {
        "net.listen": function listen(port, handler, options) {
            if (!Number.isInteger(port) || port < 1024 || port > 65535) {
                throw new RangeError("GS-API-101 the port is a whole number from 1024 to 65535");
            }
            if (typeof handler !== "function") {
                throw new TypeError("GS-API-008 the handler must be a function");
            }
            if (options !== undefined && options !== null && typeof options !== "object") {
                throw new TypeError("GS-API-101 the options must be an object");
            }
            const origins = options?.origins ?? [];
            if (!Array.isArray(origins) || origins.length > 16 || !origins.every((each) => typeof each === "string")) {
                throw new TypeError("GS-API-101 origins is a list of at most 16 texts such as \"https://example.com\"");
            }
            const scope = scopeOf(options, "task");
            const slot = adopt(scope, host.currentTask());
            return host.request("net.listen", JSON.stringify({ port, origins })).then((made) => {
                const state = { handle: String(made?.handle ?? ""), port: Number(made?.port ?? port), open: true,
                    listener: null };
                state.listener = makeListener(async ({ id, request }) => {
                    const send = (answer) => host.call("net.respond", JSON.stringify({ handle: state.handle,
                        request: id, ...answer }));
                    let answer;
                    try {
                        answer = netAnswer(await handler(request));
                    } catch (error) {
                        send({ status: 500, headers: {}, body: "" });
                        throw error;
                    }
                    send(answer);
                }, { again: "parallel" }, "net.listen(" + port + ")");
                netServers.set(state.handle, state);
                const server = freeze(new NetServer(world, state));
                if (!slot.take(() => server.close())) {
                    throw new DOMException("The task ended before the server opened", "AbortError");
                }
                return server;
            }, (error) => {
                slot.abandon();
                throw error;
            });
        },
    };
)js",
    R"js(    const speechListeners = new Map();
    const speechAsk = (options, fields) => {
        if (options !== undefined && options !== null && typeof options !== "object") {
            throw new TypeError("GS-API-111 the options must be an object");
        }
        const ask = {};
        for (const [key, kind, low, high] of fields) {
            const value = options?.[key];
            if (value === undefined) {
                continue;
            }
            if (typeof value !== kind) {
                throw new TypeError("GS-API-111 " + key + " must be a " + kind);
            }
            if (kind === "number" && !(value >= low && value <= high)) {
                throw new RangeError("GS-API-111 " + key + " is from " + low + " to " + high);
            }
            ask[key] = value;
        }
        return ask;
    };
    class SpeechListener {
        #state;
        constructor(token, state) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
            this.#state = state;
        }
        get isOpen() {
            return this.#state.open;
        }
        close() {
            const state = this.#state;
            if (!state.open) {
                return;
            }
            state.open = false;
            state.listener.active = false;
            speechListeners.delete(state.handle);
            host.call("speech.close", JSON.stringify({ handle: state.handle }));
        }
    }
    defineProperty(SpeechListener.prototype, Symbol.toStringTag, { value: "SpeechListener" });
    freeze(SpeechListener.prototype);
    serviceEvents.set("speech", (handle, value) => {
        const state = speechListeners.get(handle);
        if (state === undefined || value === null || typeof value !== "object") {
            return;
        }
        if (value.type === "closed") {
            state.open = false;
            state.listener.active = false;
            speechListeners.delete(handle);
            if (value.reason !== undefined) {
                globalThis.log.warn("speech.listen stopped listening (" + value.reason + ")" +
                    (value.problem ? ": " + value.problem : ""));
            }
        } else if (value.type === "heard") {
            react(state.listener, { phrase: value.phrase ?? null, text: String(value.text ?? ""),
                confidence: Number(value.confidence ?? 0) });
        }
    });
    const speechLibrary = {
        "speech.say": function say(text, options) {
            if (typeof text !== "string" || text.trim() === "" || text.length > 1000) {
                throw new RangeError("GS-API-111 the text to read is 1 to 1000 characters");
            }
            const ask = { text, ...speechAsk(options, [["engine", "string"], ["voice", "string"], ["rate", "number", 0.5, 2],
                ["volume", "number", 0, 1], ["interrupt", "boolean"]]) };
            return host.request("speech.say", JSON.stringify(ask)).then((finished) => finished === true);
        },
        "speech.stop": function stop() {
            host.call("speech.stop", "{}");
        },
        "speech.engines": function engines() {
            return freeze(host.call("speech.engines", "{}").map((engine) =>
                freeze({ ...engine, languages: freeze([...(engine.languages ?? [])]) })));
        },
        "speech.voices": function voices(options) {
            const ask = speechAsk(options, [["engine", "string"]]);
            return host.request("speech.voices", JSON.stringify(ask)).then((list) =>
                freeze(list.map((voice) => freeze({ ...voice }))));
        },
        "speech.listen": function listen(phrases, handler, options) {
            if (phrases !== null && (!Array.isArray(phrases) || phrases.length < 1 || phrases.length > 256 ||
                !phrases.every((phrase) => typeof phrase === "string" && phrase.trim() !== "" && phrase.trim().length <= 64))) {
                throw new TypeError("GS-API-111 listen for 1 to 256 commands of 1 to 64 characters each, or null");
            }
            if (typeof handler !== "function") {
                throw new TypeError("GS-API-008 the handler must be a function");
            }
            const ask = { phrases, ...speechAsk(options, [["engine", "string"], ["language", "string"],
                ["confidence", "number", 0, 1]]) };
            const scope = scopeOf(options, "task");
            const slot = adopt(scope, host.currentTask());
            return host.request("speech.listen", JSON.stringify(ask)).then((made) => {
                const state = { handle: String(made?.handle ?? ""), open: true, listener: null };
                state.listener = makeListener(handler, { again: "queue" }, "speech.listen");
                speechListeners.set(state.handle, state);
                const listener = freeze(new SpeechListener(world, state));
                if (!slot.take(() => listener.close())) {
                    throw new DOMException("The task ended before the listener opened", "AbortError");
                }
                return listener;
            }, (error) => {
                slot.abandon();
                throw error;
            });
        },
    };
)js",
    R"js(    const serviceIdPattern = /^[a-z0-9]+(-[a-z0-9]+)*(\.[a-z0-9]+(-[a-z0-9]+)*)+$/;
    const serviceNamePattern = /^[a-z][A-Za-z0-9]{0,63}$/;
    const serviceHandlers = new Map();
    const serviceTasks = new Map();
    const serviceJson = (value, what) => {
        let json;
        try {
            json = JSON.stringify(value === undefined ? null : value);
        } catch (error) {
            throw new TypeError("GS-API-148 " + what + " must be JSON values: " + (error?.message ?? String(error)));
        }
        if (json === undefined) {
            throw new TypeError("GS-API-148 " + what + " must be JSON values (no functions or undefined)");
        }
        return json;
    };
    function serviceCall(service, args) {
        const slash = typeof service === "string" ? service.lastIndexOf("/") : -1;
        if (slash < 1 || slash > 64 || !serviceIdPattern.test(service.slice(0, slash)) ||
            !serviceNamePattern.test(service.slice(slash + 1))) {
            throw new TypeError("GS-API-146 the service is named \"<extension id>/<service>\", such as " +
                "\"alice.tools/add\"");
        }
        return host.request("ext.call", JSON.stringify({ service, args: serviceJson(args, "the arguments"),
            limit: host.limits() }));
    }
    function serviceProvide(name, handler) {
        if (typeof name !== "string" || !serviceNamePattern.test(name)) {
            throw new TypeError("GS-API-145 the name of a service is 1 to 64 letters and digits that start with a " +
                "lowercase letter, as in contributes.services");
        }
        if (typeof handler !== "function") {
            throw new TypeError("GS-API-008 the handler must be a function");
        }
        host.call("ext.provide", JSON.stringify({ name }));
        const previous = serviceHandlers.get(name);
        if (previous !== undefined) {
            previous.active = false;
        }
        const entry = { handler, active: true };
        serviceHandlers.set(name, entry);
        const dispose = () => {
            if (!entry.active) {
                return;
            }
            entry.active = false;
            serviceHandlers.delete(name);
            host.call("ext.withdraw", JSON.stringify({ name }));
        };
        ownScript(dispose);
        return disposable(dispose);
    }
    defineProperty(serviceCall, "name", { value: "call" });
    defineProperty(serviceProvide, "name", { value: "provide" });
    const serviceSettle = (id, failed, text, output) => host.call(failed ? "ext.fail" : "ext.answer",
        JSON.stringify(failed ? { call: id, message: String(text).slice(0, 1000), output } : { call: id, result: text }));
    serviceEvents.set("extService", (id, value) => {
        if (value === null || typeof value !== "object") {
            return;
        }
        if (value.type === "cancel") {
            const task = serviceTasks.get(id);
            serviceTasks.delete(id);
            if (task !== undefined) {
                host.cancel(task);
            }
            return;
        }
        if (value.type !== "call") {
            return;
        }
        const entry = serviceHandlers.get(value.name);
        if (entry === undefined) {
            serviceSettle(id, true, "GS-API-146 " + String(value.name) + " is not provided now", false);
            return;
        }
        const permissions = freeze(Array.isArray(value.permissions)
            ? value.permissions.filter((each) => typeof each === "string") : []);
        const caller = typeof value.caller === "string" ? value.caller : "";
        let settled = false;
        const task = host.spawn(async ({ signal }) => {
            host.limit(JSON.stringify(permissions));
            let result;
            try {
                result = await entry.handler(value.args, freeze({ caller, permissions, signal }));
            } catch (error) {
                settled = true;
                serviceTasks.delete(id);
                serviceSettle(id, true, error?.message ?? String(error), false);
                throw error;
            }
            settled = true;
            serviceTasks.delete(id);
            let json;
            try {
                json = serviceJson(result, "the result");
            } catch (error) {
                serviceSettle(id, true, error.message, true);
                throw error;
            }
            serviceSettle(id, false, json, false);
        }, "ext.provide(" + String(value.name) + ")", {});
        if (task === 0) {
            serviceSettle(id, true, "GS-API-149 the logic that answers it is stopping", false);
        } else if (!settled) {
            serviceTasks.set(id, task);
        }
    });
    const servicesLibrary = {};
)js",
    R"js(    const mediaStreams = new Map();
    const mediaDone = (state) => {
        if (state.handle !== "") {
            host.call("media.done", JSON.stringify({ handle: state.handle }));
        }
    };
    const mediaEnd = (state) => {
        if (!state.active) {
            return;
        }
        state.active = false;
        state.listener.active = false;
        state.listener.queued.length = 0;
        if (state.handle !== "") {
            mediaStreams.delete(state.handle);
            host.call("media.close", JSON.stringify({ handle: state.handle }));
        }
    };
    serviceEvents.set("media", (handle, value) => {
        const state = mediaStreams.get(handle);
        if (state === undefined || value === null || typeof value !== "object") {
            return;
        }
        if (value.type === "closed") {
            state.active = false;
            state.listener.active = false;
            mediaStreams.delete(handle);
            return;
        }
        if (value.type !== "frame") {
            return;
        }
        if (!state.listener.active || state.listener.running.size > 0) {
            mediaDone(state);
            return;
        }
        react(state.listener, { image: capturedImage(value.image ?? {}), time: Number(value.time ?? 0) });
        if (state.listener.running.size === 0) {
            mediaDone(state);
        }
    });
    const mediaFrameOptions = (options) => {
        if (options === undefined || options === null) {
            return { fps: 2, size: 640, region: null };
        }
        if (typeof options !== "object") {
            throw new TypeError("GS-API-120 the options must be an object such as { fps: 2, size: 640 }");
        }
        const fps = options.fps ?? 2;
        if (typeof fps !== "number" || !(fps >= 0.1 && fps <= 10)) {
            throw new RangeError("GS-API-120 fps is a number from 0.1 to 10");
        }
        const size = options.size ?? 640;
        if (!Number.isInteger(size) || size < 64 || size > 1920) {
            throw new RangeError("GS-API-120 size is a whole number of pixels from 64 to 1920");
        }
        const given = options.region;
        if (given === undefined || given === null) {
            return { fps, size, region: null };
        }
        const finite = typeof given === "object" &&
            [given.x, given.y, given.width, given.height].every((value) => typeof value === "number" && Number.isFinite(value));
        if (!finite || given.x < 0 || given.y < 0 || given.width <= 0 || given.height <= 0 ||
            given.x + given.width > 1 + 1e-9 || given.y + given.height > 1 + 1e-9) {
            throw new RangeError("GS-API-120 the region is a part of the picture, in ratios from 0 to 1");
        }
        return { fps, size, region: { x: given.x, y: given.y, width: given.width, height: given.height } };
    };
    const mediaLibrary = {
        "media.frames": function frames(handler, options) {
            if (typeof handler !== "function") {
                throw new TypeError("GS-API-008 the handler must be a function");
            }
            const ask = mediaFrameOptions(options);
            const scope = scopeOf(options, "task");
            const state = { handle: "", active: true, listener: null };
            state.listener = makeListener(async (extra) => {
                try {
                    await handler(extra);
                } finally {
                    mediaDone(state);
                }
            }, { again: "ignore" }, "media.frames");
            host.request("media.frames", JSON.stringify(ask)).then((made) => {
                const handle = String(made?.handle ?? "");
                if (!state.active) {
                    if (handle !== "") {
                        host.call("media.close", JSON.stringify({ handle }));
                    }
                    return;
                }
                state.handle = handle;
                mediaStreams.set(handle, state);
            }, (error) => {
                state.active = false;
                state.listener.active = false;
                Promise.reject(error);
            });
            const dispose = () => mediaEnd(state);
            ownAs(dispose, scope);
            return disposable(dispose);
        },
    };
)js",
    R"js(    const convertPart = 524288;
    const convertMost = 33554432;
    const convertCall = (name, value) => host.call("convert." + name, JSON.stringify(value));
    const convertUnread = () => new RangeError("GS-API-168 the file to convert could not be read");
    const convertRead = (size) => {
        const bytes = new Uint8Array(size);
        let at = 0;
        while (at < size) {
            const part = convertCall("read", { at });
            const chunk = typeof part?.data === "string" ? Uint8Array.fromBase64(part.data) : new Uint8Array(0);
            if (chunk.length === 0 || chunk.length > size - at) {
                throw convertUnread();
            }
            bytes.set(chunk, at);
            at += chunk.length;
        }
        return bytes;
    };
    const convertText = (state) => {
        if (state.text === undefined) {
            const parts = [];
            let at = 0;
            for (;;) {
                const part = convertCall("read", { at, text: true });
                if (typeof part?.text !== "string" || (part.text === "" && part.end !== true)) {
                    throw convertUnread();
                }
                parts.push(part.text);
                at += part.text.length;
                if (part.end === true) {
                    break;
                }
            }
            state.text = parts.join("");
        }
        return state.text;
    };
    const convertBytes = (value) => {
        if (value instanceof Uint8Array) {
            return value;
        }
        if (value instanceof ArrayBuffer) {
            return new Uint8Array(value);
        }
        if (ArrayBuffer.isView(value)) {
            return new Uint8Array(value.buffer, value.byteOffset, value.byteLength);
        }
        if (Array.isArray(value) && value.every((each) => Number.isInteger(each) && each >= 0 && each <= 255)) {
            return Uint8Array.from(value);
        }
        throw new TypeError("GS-API-166 bytes must be a Uint8Array, an ArrayBuffer or a list of numbers from 0 to 255");
    };
    const convertJson = (value) => {
        let text;
        try {
            text = JSON.stringify(value, null, 2);
        } catch (error) {
            throw new TypeError("GS-API-166 the result is not JSON: " + (error?.message ?? String(error)));
        }
        if (typeof text !== "string") {
            throw new TypeError("GS-API-166 the converter returned nothing that GameScrcpy can write");
        }
        return text;
    };
    const convertOutput = (result) => {
        if (typeof result === "string") {
            return { name: "", text: result };
        }
        if (result instanceof ArrayBuffer || ArrayBuffer.isView(result)) {
            return { name: "", bytes: convertBytes(result) };
        }
        const shaped = result !== null && typeof result === "object" && !Array.isArray(result) &&
            (result.json !== undefined || result.bytes !== undefined || result.text !== undefined);
        if (!shaped) {
            return { name: "", text: convertJson(result) };
        }
        if (result.name !== undefined && typeof result.name !== "string") {
            throw new TypeError("GS-API-166 the name of the result must be a string");
        }
        const name = result.name ?? "";
        if (result.json !== undefined) {
            return { name, text: convertJson(result.json) };
        }
        if (result.bytes !== undefined) {
            return { name, bytes: convertBytes(result.bytes) };
        }
        if (typeof result.text !== "string") {
            throw new TypeError("GS-API-166 the text of the result must be a string");
        }
        return { name, text: result.text };
    };
    const convertWrite = (output) => {
        if (output.bytes !== undefined) {
            if (output.bytes.length > convertMost) {
                throw new RangeError("GS-API-167 the result is larger than 32 MiB");
            }
            for (let at = 0; at < output.bytes.length; at += convertPart) {
                convertCall("write", { data: output.bytes.subarray(at, at + convertPart).toBase64() });
            }
        } else {
            const text = output.text;
            let at = 0;
            while (at < text.length) {
                let end = Math.min(text.length, at + convertPart / 4);
                const last = text.charCodeAt(end - 1);
                if (end < text.length && end - at > 1 && last >= 0xD800 && last <= 0xDBFF) {
                    end -= 1;
                }
                convertCall("write", { text: text.slice(at, end) });
                at = end;
            }
        }
        convertCall("done", { name: output.name });
    };
    const convertRun = async (context) => {
        const module = context.module;
        const handler = typeof module?.convert === "function" ? module.convert
            : typeof module?.default === "function" ? module.default : null;
        if (handler === null) {
            throw new TypeError("GS-API-165 the converter's script exports no function named convert and no default "
                + "function");
        }
        const given = convertCall("input", {});
        const state = { text: undefined };
        const bytes = convertRead(Number(given?.size ?? 0));
        const input = freeze({
            name: String(given?.name ?? ""),
            from: String(given?.from ?? ""),
            to: String(given?.to ?? ""),
            bytes,
            get text() {
                return convertText(state);
            },
            json() {
                return JSON.parse(convertText(state));
            },
            signal: context.signal,
        });
        convertWrite(convertOutput(await handler(input)));
    };
    const convertLibrary = {};
)js",
    R"js(    const visionKinds = ["ocr", "detect", "classify"];
    const visionId = (engine) => {
        if (typeof engine !== "string" || engine === "" || engine.length > 160) {
            throw new TypeError("GS-API-172 the engine is the id of one from vision.engines(), such as \"system\"");
        }
        return engine;
    };
    const visionRegion = (region) => {
        if (region === undefined || region === null) {
            return undefined;
        }
        if (typeof region === "string") {
            const named = globalThis.res.region(region);
            return { x: named.x, y: named.y, width: named.width, height: named.height };
        }
        if (typeof region !== "object") {
            throw new TypeError("GS-API-002 the region must be an object inside the picture or the name of a region");
        }
        const area = { x: ratioOf(region.x, "x"), y: ratioOf(region.y, "y"), width: ratioOf(region.width, "width"),
            height: ratioOf(region.height, "height") };
        if (area.x + area.width > 1 + 1e-9 || area.y + area.height > 1 + 1e-9) {
            throw new RangeError("GS-API-002 the region must be an object inside the picture");
        }
        return area;
    };
    const visionAsk = (engine, kind, region, params) => {
        const id = visionId(engine);
        if (!visionKinds.includes(kind)) {
            throw new TypeError("GS-API-172 kind must be \"ocr\", \"detect\" or \"classify\"");
        }
        const area = visionRegion(region);
        if (params !== undefined && params !== null && (typeof params !== "object" || Array.isArray(params))) {
            throw new TypeError("GS-API-172 params must be an object");
        }
        let given;
        try {
            given = JSON.stringify(params ?? {});
        } catch (error) {
            throw new TypeError("GS-API-172 params must be JSON values: " + (error?.message ?? String(error)));
        }
        if (given.length > 65536) {
            throw new RangeError("GS-API-172 params must be at most 64 KiB as JSON");
        }
        const ask = area === undefined ? { engine: id, kind, params: JSON.parse(given) }
            : { engine: id, kind, region: area, params: JSON.parse(given) };
        return host.request("vision.recognize", JSON.stringify(ask)).then((found) =>
            (Array.isArray(found) ? freeze(found.map((item) => freeze({ ...item }))) : null));
    };
    class VisionEngine {
        #id;
        constructor(token, id) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
            this.#id = id;
        }
        get id() {
            return this.#id;
        }
        read(region, params) {
            return visionAsk(this.#id, "ocr", region, params);
        }
        detect(region, params) {
            return visionAsk(this.#id, "detect", region, params);
        }
        classify(region, params) {
            return visionAsk(this.#id, "classify", region, params);
        }
    }
    defineProperty(VisionEngine.prototype, Symbol.toStringTag, { value: "VisionEngine" });
    freeze(VisionEngine.prototype);
    const visionLibrary = {
        "vision.engines": function engines() {
            return freeze(host.call("vision.engines", "{}").map((engine) => freeze({ ...engine,
                kinds: freeze([...(engine.kinds ?? [])]), languages: freeze([...(engine.languages ?? [])]) })));
        },
        "vision.recognize": function recognize(engine, kind, region, params) {
            return visionAsk(engine, kind, region, params);
        },
        "vision.engine": function engine(id) {
            return freeze(new VisionEngine(world, visionId(id)));
        },
    };
)js",
    R"js(    const nfTextSlice = 98304;
    const nfByteSlice = 393216;
    const nfMessageMost = 1048576;
    const nfFileMost = 67108864;
    let nfStages = 0;
    const nfFromBase64 = typeof Uint8Array.fromBase64 === "function" ? Uint8Array.fromBase64 : null;
    const nfToBase64 = typeof Uint8Array.prototype.toBase64 === "function" ? Uint8Array.prototype.toBase64 : null;
    const nfBytesOf = (text) => {
        const letters = typeof text === "string" ? text : "";
        return nfFromBase64 !== null ? nfFromBase64.call(Uint8Array, letters) : fromBase64(letters);
    };
    const nfBase64 = (bytes) => (nfToBase64 !== null ? nfToBase64.call(bytes) : toBase64(bytes));
    const nfUtf8 = (text) => {
        const out = new Uint8Array(text.length * 3);
        let at = 0;
        for (let index = 0; index < text.length; index += 1) {
            let code = text.charCodeAt(index);
            if (code >= 0xD800 && code <= 0xDBFF && index + 1 < text.length) {
                const low = text.charCodeAt(index + 1);
                if (low >= 0xDC00 && low <= 0xDFFF) {
                    code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                    index += 1;
                }
            }
            if (code >= 0xD800 && code <= 0xDFFF) {
                code = 0xFFFD;
            }
            if (code < 0x80) {
                out[at++] = code;
            } else if (code < 0x800) {
                out[at++] = 0xC0 | (code >> 6);
                out[at++] = 0x80 | (code & 63);
            } else if (code < 0x10000) {
                out[at++] = 0xE0 | (code >> 12);
                out[at++] = 0x80 | ((code >> 6) & 63);
                out[at++] = 0x80 | (code & 63);
            } else {
                out[at++] = 0xF0 | (code >> 18);
                out[at++] = 0x80 | ((code >> 12) & 63);
                out[at++] = 0x80 | ((code >> 6) & 63);
                out[at++] = 0x80 | (code & 63);
            }
        }
        return out.slice(0, at);
    };
    const nfBytesArg = (value, wrong) => {
        if (value instanceof Uint8Array) {
            return value;
        }
        if (value instanceof ArrayBuffer) {
            return new Uint8Array(value);
        }
        if (ArrayBuffer.isView(value)) {
            return new Uint8Array(value.buffer, value.byteOffset, value.byteLength);
        }
        if (Array.isArray(value) && value.every((each) => Number.isInteger(each) && each >= 0 && each <= 255)) {
            return Uint8Array.from(value);
        }
        throw new TypeError(wrong);
    };
    const nfUpload = (service, value, wrong, big, most) => {
        if (typeof value === "string") {
            const text = value.toWellFormed();
            if (text.length > most) {
                throw new RangeError(big);
            }
            if (text.length <= nfTextSlice) {
                return { text };
            }
            nfStages += 1;
            const stage = nfStages;
            let at = 0;
            while (text.length - at > nfTextSlice) {
                let end = at + nfTextSlice;
                const unit = text.charCodeAt(end - 1);
                if (unit >= 0xD800 && unit <= 0xDBFF) {
                    end -= 1;
                }
                host.call(service, JSON.stringify({ stage, text: text.slice(at, end) }));
                at = end;
            }
            return { stage, text: text.slice(at) };
        }
        const bytes = nfBytesArg(value, wrong);
        if (bytes.length > most) {
            throw new RangeError(big);
        }
        if (bytes.length <= nfByteSlice) {
            return { data: nfBase64(bytes) };
        }
        nfStages += 1;
        const stage = nfStages;
        let at = 0;
        while (bytes.length - at > nfByteSlice) {
            host.call(service, JSON.stringify({ stage, data: nfBase64(bytes.subarray(at, at + nfByteSlice)) }));
            at += nfByteSlice;
        }
        return { stage, data: nfBase64(bytes.subarray(at)) };
    };
    const nfAddress = (url, example) => {
        if (typeof url !== "string" || url === "" || url.length > 4096) {
            throw new TypeError("GS-API-156 the address must be text of 1 to 4096 characters, such as \"" + example +
                "\"");
        }
        return url;
    };
    const nfOptions = (options, code) => {
        if (options !== undefined && options !== null && typeof options !== "object") {
            throw new TypeError(code + " the options must be an object");
        }
        return options ?? {};
    };
    const nfWithoutMark = (text) => (text.startsWith("\uFEFF") ? text.slice(1) : text);
    const nfResponse = (value) => {
        const answer = value !== null && typeof value === "object" ? value : {};
        let bytes;
        let text;
        const bytesNow = () => {
            if (bytes === undefined) {
                bytes = typeof answer.text === "string" ? nfUtf8(answer.text) : nfBytesOf(answer.body);
            }
            return bytes;
        };
        const textNow = () => {
            if (text === undefined) {
                text = nfWithoutMark(typeof answer.text === "string" ? answer.text : utf8Text(bytesNow()));
            }
            return text;
        };
        return freeze({
            status: Number(answer.status ?? 0),
            url: String(answer.url ?? ""),
            headers: freeze({ ...(answer.headers ?? {}) }),
            get text() {
                return textNow();
            },
            get bytes() {
                return bytesNow();
            },
            json() {
                return JSON.parse(textNow());
            },
        });
    };
    const nfMethods = ["GET", "HEAD", "POST", "PUT", "PATCH", "DELETE", "OPTIONS"];
    const nfSockets = new Map();
    const nfSocketStates = new WeakMap();
    const nfSocketState = (socket) => {
        const state = nfSocketStates.get(socket);
        if (state === undefined) {
            throw new TypeError("Illegal invocation");
        }
        return state;
    };
    const nfClosed = (state, code, reason, clean) => {
        if (!state.open) {
            return;
        }
        state.open = false;
        nfSockets.delete(state.handle);
        for (const listener of [...state.closes]) {
            react(listener, { code, reason, clean });
        }
        for (const listener of state.closes) {
            listener.active = false;
        }
        state.closes.clear();
    };
    class NetSocket {
        constructor(token, state) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
            nfSocketStates.set(this, state);
        }
        get url() {
            return nfSocketState(this).url;
        }
        get protocol() {
            return nfSocketState(this).protocol;
        }
        get isOpen() {
            return nfSocketState(this).open;
        }
        send(data) {
            const state = nfSocketState(this);
            if (!state.open) {
                throw new RangeError("GS-API-159 the socket is closed");
            }
            const part = nfUpload("net.socket.part", data,
                "GS-API-156 a message must be text, a Uint8Array or a list of bytes from 0 to 255",
                "GS-API-157 a message is at most 1 MiB", nfMessageMost);
            host.call("net.socket.send", JSON.stringify({ handle: state.handle, binary: typeof data !== "string",
                ...part }));
        }
        close(code, reason) {
            const state = nfSocketState(this);
            if (!state.open) {
                return;
            }
            if (code !== undefined && code !== 1000 && !(Number.isInteger(code) && code >= 3000 && code <= 4999)) {
                throw new RangeError("GS-API-156 the close code is 1000 or from 3000 to 4999");
            }
            if (reason !== undefined && (typeof reason !== "string" || nfUtf8(reason).length > 123)) {
                throw new RangeError("GS-API-156 the reason is text of at most 123 bytes");
            }
            state.open = false;
            nfSockets.delete(state.handle);
            const ask = { handle: state.handle };
            if (code !== undefined) {
                ask.code = code;
            }
            if (reason !== undefined) {
                ask.reason = reason;
            }
            host.call("net.socket.close", JSON.stringify(ask));
        }
        onMessage(handler, options) {
            return hardwareListen(nfSocketState(this).messages, handler, options, "net.socket.onMessage", nfSocketState(this).scope);
        }
        onClose(handler, options) {
            return hardwareListen(nfSocketState(this).closes, handler, options, "net.socket.onClose", nfSocketState(this).scope);
        }
    }
    serviceEvents.set("netSocket", (handle, value) => {
        const state = nfSockets.get(handle);
        if (state === undefined || value === null || typeof value !== "object") {
            return;
        }
        if (value.type === "message") {
            const binary = value.binary === true;
            const data = binary ? nfBytesOf(value.data) : String(value.text ?? "");
            for (const listener of [...state.messages]) {
                react(listener, { data, binary });
            }
        } else if (value.type === "closed") {
            nfClosed(state, Number(value.code ?? 1006), String(value.reason ?? ""), value.clean === true);
        }
    });
)js",
    R"js(    const nfFileStates = new WeakMap();
    const nfFileState = (handle) => {
        const state = nfFileStates.get(handle);
        if (state === undefined) {
            throw new TypeError("Illegal invocation");
        }
        return state;
    };
    const nfOpen = (handle) => {
        const state = nfFileState(handle);
        if (!state.open) {
            throw new RangeError("GS-API-164 the " + (state.folder ? "folder" : "file") + " is closed");
        }
        return state;
    };
    const nfPath = (path, what) => {
        if (typeof path !== "string" || path === "" || path.length > 260) {
            throw new TypeError("GS-API-161 " + what + " is a path inside the folder, such as \"saves/today.json\"");
        }
        return path.replaceAll("\\", "/");
    };
    const nfWritten = (data) => nfUpload("files.part", data,
        "GS-API-161 what is written must be text, a Uint8Array or a list of bytes from 0 to 255",
        "GS-API-163 a file is at most 64 MiB", nfFileMost);
    const nfChanged = () => new Error("GS-API-162 the file changed while it was read");
    const nfRead = async (service, ask) => {
        const first = await host.request(service, JSON.stringify({ ...ask, offset: 0 }));
        const total = Number(first?.size ?? 0);
        const out = new Uint8Array(total);
        let part = first;
        let at = 0;
        for (;;) {
            const bytes = nfBytesOf(part?.data);
            if (bytes.length === 0 || at + bytes.length > total) {
                break;
            }
            out.set(bytes, at);
            at += bytes.length;
            if (at >= total) {
                break;
            }
            part = await host.request(service, JSON.stringify({ ...ask, offset: at }));
            if (Number(part?.size) !== total || part?.modified !== first?.modified) {
                throw nfChanged();
            }
        }
        if (at !== total) {
            throw nfChanged();
        }
        return out;
    };
    const nfReadText = async (service, ask) => {
        const parts = [];
        let offset = 0;
        let first = null;
        for (;;) {
            const part = await host.request(service, JSON.stringify({ ...ask, offset, text: true }));
            if (first === null) {
                first = part;
            } else if (Number(part?.size) !== Number(first?.size) || part?.modified !== first?.modified) {
                throw nfChanged();
            }
            parts.push(String(part?.text ?? ""));
            const next = Number(part?.next ?? 0);
            if (!(next > offset) || next >= Number(part?.size ?? 0)) {
                break;
            }
            offset = next;
        }
        return nfWithoutMark(parts.join(""));
    };
    const nfClose = (handle, service) => {
        const state = nfFileState(handle);
        if (!state.open) {
            return;
        }
        state.open = false;
        host.call(service, JSON.stringify({ handle: state.handle }));
    };
    class FileHandle {
        constructor(token, state) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
            nfFileStates.set(this, state);
        }
        get name() {
            return nfFileState(this).name;
        }
        get isOpen() {
            return nfFileState(this).open;
        }
        read() {
            return nfRead("files.pick.read", { handle: nfOpen(this).handle });
        }
        text() {
            return nfReadText("files.pick.read", { handle: nfOpen(this).handle });
        }
        write(data) {
            const ask = { handle: nfOpen(this).handle, ...nfWritten(data) };
            return host.request("files.pick.write", JSON.stringify(ask)).then(() => undefined);
        }
        close() {
            nfClose(this, "files.pick.close");
        }
    }
    class FolderHandle {
        constructor(token, state) {
            if (token !== world) {
                throw new TypeError("Illegal constructor");
            }
            nfFileStates.set(this, state);
        }
        get name() {
            return nfFileState(this).name;
        }
        get isOpen() {
            return nfFileState(this).open;
        }
        list(path) {
            const handle = nfOpen(this).handle;
            const where = path === undefined || path === "" ? "" : nfPath(path, "the folder to list");
            return host.request("files.folder.list", JSON.stringify({ handle, path: where })).then((entries) =>
                freeze((Array.isArray(entries) ? entries : []).map((entry) => freeze({
                    name: String(entry?.name ?? ""),
                    path: String(entry?.path ?? ""),
                    folder: entry?.folder === true,
                    size: Number(entry?.size ?? 0),
                    modified: Number(entry?.modified ?? 0),
                }))));
        }
        read(path) {
            return nfRead("files.folder.read", { handle: nfOpen(this).handle, path: nfPath(path, "the file") });
        }
        text(path) {
            return nfReadText("files.folder.read", { handle: nfOpen(this).handle, path: nfPath(path, "the file") });
        }
        write(path, data) {
            const ask = { handle: nfOpen(this).handle, path: nfPath(path, "the file"), ...nfWritten(data) };
            return host.request("files.folder.write", JSON.stringify(ask)).then(() => undefined);
        }
        remove(path) {
            const ask = { handle: nfOpen(this).handle, path: nfPath(path, "what to remove") };
            return host.request("files.folder.remove", JSON.stringify(ask)).then((removed) => removed === true);
        }
        close() {
            nfClose(this, "files.folder.close");
        }
    }
    for (const kind of [NetSocket, FileHandle, FolderHandle]) {
        defineProperty(kind.prototype, Symbol.toStringTag, { value: kind.name });
        freeze(kind.prototype);
    }
    const netFilesLibrary = {
        "net.fetch": function fetch(url, options) {
            const address = nfAddress(url, "https://example.com/data");
            const given = nfOptions(options, "GS-API-156");
            const method = given.method ?? "GET";
            if (typeof method !== "string" || !nfMethods.includes(method.toUpperCase())) {
                throw new TypeError("GS-API-156 the method is one of " + nfMethods.join(", "));
            }
            const raw = given.headers ?? {};
            if (raw === null || typeof raw !== "object" || Array.isArray(raw)) {
                throw new TypeError("GS-API-156 the headers must be an object of names and texts");
            }
            const headers = {};
            for (const [name, value] of Object.entries(raw)) {
                if (typeof value !== "string" && typeof value !== "number" && typeof value !== "boolean") {
                    throw new TypeError("GS-API-156 the header " + name + " must be text");
                }
                headers[name] = String(value);
            }
            const timeoutMs = given.timeoutMs ?? 15000;
            if (!(typeof timeoutMs === "number" && timeoutMs >= 1000 && timeoutMs <= 60000)) {
                throw new RangeError("GS-API-156 timeoutMs must be from 1000 to 60000 milliseconds");
            }
            const ask = { url: address, method: method.toUpperCase(), headers, timeoutMs };
            const body = given.body;
            if (body !== undefined && body !== null) {
                if (ask.method === "GET" || ask.method === "HEAD") {
                    throw new TypeError("GS-API-156 a GET or HEAD request has no body");
                }
                if (typeof body === "string" && !Object.keys(headers).some((name) => name.toLowerCase() === "content-type")) {
                    headers["content-type"] = "text/plain; charset=utf-8";
                }
                Object.assign(ask, nfUpload("net.fetch.part", body,
                    "GS-API-156 the body must be text, a Uint8Array or a list of bytes from 0 to 255",
                    "GS-API-157 the body of a request is at most 1 MiB", nfMessageMost));
            }
            return host.request("net.fetch", JSON.stringify(ask)).then(nfResponse);
        },
        "net.socket": function socket(url, options) {
            const address = nfAddress(url, "wss://example.com/live");
            const given = nfOptions(options, "GS-API-156");
            const protocols = given.protocols ?? [];
            if (!Array.isArray(protocols) || protocols.length > 8 || !protocols.every((each) =>
                typeof each === "string" && /^[!#$%&'*+\-.^_`|~0-9A-Za-z]{1,64}$/.test(each))) {
                throw new TypeError("GS-API-156 protocols is a list of at most 8 names such as \"chat\"");
            }
            const scope = scopeOf(given, "task");
            const slot = adopt(scope, host.currentTask());
            return host.request("net.socket", JSON.stringify({ url: address, protocols })).then((made) => {
                const state = { handle: String(made?.handle ?? ""), url: String(made?.url ?? address),
                    protocol: String(made?.protocol ?? ""), open: true, scope, messages: new Set(),
                    closes: new Set() };
                nfSockets.set(state.handle, state);
                const live = freeze(new NetSocket(world, state));
                if (!slot.take(() => live.close())) {
                    throw new DOMException("The task ended before the socket opened", "AbortError");
                }
                return live;
            }, (error) => {
                slot.abandon();
                throw error;
            });
        },
        "files.pick": function pick(options) {
            const given = nfOptions(options, "GS-API-161");
            const save = given.save ?? false;
            const filters = given.filters ?? [];
            const suggestedName = given.suggestedName ?? "";
            if (typeof save !== "boolean" || typeof suggestedName !== "string") {
                throw new TypeError("GS-API-161 save must be true or false, and suggestedName text");
            }
            if (!Array.isArray(filters) || filters.length > 8 || !filters.every((each) => each !== null &&
                typeof each === "object" && typeof each.name === "string" && Array.isArray(each.extensions))) {
                throw new TypeError("GS-API-161 filters is a list of at most 8 kinds of file, such as " +
                    "{ name: \"Images\", extensions: [\"png\", \"jpg\"] }");
            }
            const kinds = filters.map((each) => ({ name: each.name, extensions: [...each.extensions] }));
            return host.request("files.pick", JSON.stringify({ save, filters: kinds, suggestedName })).then((made) => {
                if (made === null || typeof made !== "object") {
                    return null;
                }
                const handle = freeze(new FileHandle(world, {
                    handle: String(made.handle ?? ""), name: String(made.name ?? ""), folder: false, open: true }));
                ownScript(() => handle.close());
                return handle;
            });
        },
        "files.folder": function folder(name) {
            if (typeof name !== "string" || !/^[a-z0-9-]{1,32}$/.test(name)) {
                throw new TypeError("GS-API-161 a folder is named with 1 to 32 lowercase letters, digits and " +
                    "hyphens, as the manifest declares it");
            }
            return host.request("files.folder", JSON.stringify({ name })).then((made) => {
                const handle = freeze(new FolderHandle(world, { handle: String(made?.handle ?? ""),
                    name: String(made?.name ?? name), folder: true, open: true }));
                ownScript(() => handle.close());
                return handle;
            });
        },
    };
)js",
    R"js(    const library = {
        ...hardwareLibrary,
        ...netLibrary,
        ...speechLibrary,
        ...servicesLibrary,
        ...mediaLibrary,
        ...convertLibrary,
        ...visionLibrary,
        ...netFilesLibrary,
        every(intervalMs, handler, options) {
            return timed(intervalOf(intervalMs), handler, options, "every(" + intervalMs + ")", true);
        },
        createDispatcher() {
            return bpCreateDispatcher();
        },
        after(delayMs, handler, options) {
            return timed(intervalOf(delayMs), handler, options, "after(" + delayMs + ")", false);
        },
        waitUntil(condition, options) {
            if (typeof condition !== "function") {
                throw new TypeError("GS-API-008 the condition must be a function");
            }
            const { timeoutMs } = untilOptions(options);
            const deadline = now() + timeoutMs;
            return (async () => {
                for (;;) {
                    const value = await condition();
                    if (value) {
                        return value;
                    }
                    if (now() >= deadline) {
                        throw timeoutError(timeoutMs, "the condition");
                    }
                    await nextFrame();
                }
            })();
        },
        retry(times, action) {
            const { least, most } = host.ranges.retryTimes;
            const allowed = countOf(times, least, most);
            if (typeof action !== "function") {
                throw new TypeError("GS-API-008 the action must be a function");
            }
            return (async () => {
                for (let tries = 0; ; tries += 1) {
                    try {
                        return await action(tries);
                    } catch (error) {
                        if (tries >= allowed || error?.name === "AbortError") {
                            throw error;
                        }
                    }
                }
            })();
        },
        withTimeout(timeoutMs, action) {
            const ms = durationOf(timeoutMs, 0, host.ranges.timeoutMs.most);
            if (typeof action !== "function") {
                throw new TypeError("GS-API-008 the action must be a function");
            }
            const signal = new AbortSignal(secret);
            const timer = host.spawn(async () => {
                await host.sleep(ms);
                fire(signal, timeoutError(ms, "the action"));
            }, "withTimeout", {});
            const expired = new Promise((resolve, reject) => {
                signal.addEventListener("abort", () => reject(signal.reason));
            });
            return (async () => {
                try {
                    return await Promise.race([Promise.resolve().then(() => action({ signal })), expired]);
                } finally {
                    host.cancel(timer);
                }
            })();
        },
        parallel(...work) {
            return Promise.all(work.map(started));
        },
        sequence(...work) {
            return (async () => {
                const done = [];
                for (const each of work) {
                    done.push(await started(each));
                }
                return done;
            })();
        },
        async multiGate(name, times, loop, random, ...work) {
            const key = nameOf(name);
            const total = countOf(times, 1, 1000);
            const wrap = loop === true;
            const mixed = random === true;
            let entry = multiGates.get(key);
            if (entry === undefined || entry.total !== total || entry.wrap !== wrap || entry.mixed !== mixed) {
                entry = { total, wrap, mixed, next: 0, order: null };
                multiGates.set(key, entry);
            }
            let index = total;
            if (entry.next < total) {
                index = entry.next;
                if (mixed) {
                    if (entry.order === null) {
                        entry.order = [];
                        for (let n = 0; n < total; n += 1) {
                            entry.order.push(n);
                        }
                        for (let n = total - 1; n > 0; n -= 1) {
                            const pick = Math.floor(Math.random() * (n + 1));
                            const swap = entry.order[n];
                            entry.order[n] = entry.order[pick];
                            entry.order[pick] = swap;
                        }
                    }
                    index = entry.order[entry.next];
                }
                entry.next = wrap && entry.next + 1 >= total ? 0 : Math.min(entry.next + 1, total);
                if (entry.next === 0) {
                    entry.order = null;
                }
            }
            const each = work[index];
            return each === undefined ? undefined : Promise.resolve().then(each);
        },
        async machine(states, options) {
            if (states === null || typeof states !== "object") {
                throw new TypeError("GS-API-008 the states must be an object of functions");
            }
            const names = Object.keys(states);
            if (names.length === 0 || names.some((name) => typeof states[name] !== "function")) {
                throw new TypeError("GS-API-008 every state must be a function");
            }
            let state = typeof options?.start === "string" ? options.start : names[0];
            if (!names.includes(state)) {
                throw new RangeError("GS-API-002 the start state " + state + " is not one of the states");
            }
            const site = callerSite();
            const name = typeof options?.name === "string" ? options.name : "";
            const machine = typeof options?.machine === "string" ? options.machine : "";
            const report = (current, reason) =>
                appCall("machineState", { file: site.file, line: site.line, name, machine, state: current, reason });
            const to = freeze(Object.fromEntries(names.map((next) => [next, (reason) =>
                freeze({ [transitionMark]: true, state: next, reason: reason === undefined ? "" : String(reason) })])));
            let reason = "";
            try {
                for (;;) {
                    report(state, reason);
                    const next = await states[state].call(states, to);
                    if (next === undefined || next === null) {
                        return;
                    }
                    if (next?.[transitionMark] !== true) {
                        throw new TypeError("GS-API-008 a state returns to.<state>(reason) or nothing");
                    }
                    state = next.state;
                    reason = next.reason;
                }
            } finally {
                report("", "");
            }
        },
        race(...work) {
            return Promise.race(work.map(started));
        },
        doOnce(name, action) {
            if (typeof action !== "function") {
                throw new TypeError("GS-API-008 the action must be a function");
            }
            if (once.has(nameOf(name))) {
                return undefined;
            }
            once.add(name);
            return action();
        },
        resetOnce(name) {
            once.delete(nameOf(name));
        },
        doN(name, times) {
            const key = nameOf(name);
            const most = countOf(times, 1, 1000000);
            const used = dones.get(key) ?? 0;
            if (used >= most) {
                return false;
            }
            dones.set(key, used + 1);
            return true;
        },
        resetDoN(name) {
            dones.delete(nameOf(name));
        },
        gate(name, startClosed) {
            let entry = gates.get(nameOf(name));
            if (entry === undefined) {
                entry = freeze(new Gate(world, !startClosed));
                gates.set(name, entry);
            }
            return entry;
        },
        flipFlop(name) {
            const next = !(flips.get(nameOf(name)) ?? false);
            flips.set(name, next);
            return next ? "A" : "B";
        },
        throttle(intervalMs, action) {
            const ms = intervalOf(intervalMs);
            if (typeof action !== "function") {
                throw new TypeError("GS-API-008 the action must be a function");
            }
            let last = -Infinity;
            return (...parts) => {
                const at = now();
                if (at - last < ms) {
                    return undefined;
                }
                last = at;
                return action(...parts);
            };
        },
        debounce(waitMs, action) {
            const ms = intervalOf(waitMs);
            if (typeof action !== "function") {
                throw new TypeError("GS-API-008 the action must be a function");
            }
            let timer = 0;
            return (...parts) => {
                if (timer !== 0) {
                    host.cancel(timer);
                }
                timer = host.spawn(async () => {
                    await host.sleep(ms);
                    timer = 0;
                    await action(...parts);
                }, "debounce", {});
            };
        },
        stopwatch() {
            return freeze(new Stopwatch(world));
        },
        point(x, y) {
            return freeze({ x: ratioOf(x, "x"), y: ratioOf(y, "y") });
        },
        "math.clamp": (value, low, high) => Math.min(Math.max(numberOf(value, "value"), numberOf(low, "low")),
            numberOf(high, "high")),
        "math.lerp": (from, to, t) => numberOf(from, "from") + (numberOf(to, "to") - from) * numberOf(t, "t"),
        "math.random": (low, high) => {
            const from = low === undefined ? 0 : numberOf(low, "low");
            const to = high === undefined ? 1 : numberOf(high, "high");
            return from + Math.random() * (to - from);
        },
        "math.randomInt": (low, high) => {
            const from = Math.ceil(numberOf(low, "low"));
            const to = Math.floor(numberOf(high, "high"));
            return from + Math.floor(Math.random() * (to - from + 1));
        },
        "math.randomIn": (region) => {
            const [x, y] = pointOf(region?.x, region?.y);
            const width = numberOf(region.width, "width");
            const height = numberOf(region.height, "height");
            return freeze({ x: x + Math.random() * width, y: y + Math.random() * height });
        },
        "math.distance": (from, to) =>
            Math.hypot(numberOf(to?.x, "to.x") - numberOf(from?.x, "from.x"), numberOf(to?.y, "to.y") - numberOf(from?.y, "from.y")),
        "math.angle": (from, to) =>
            degreesOf({ x: numberOf(to?.x, "to.x") - numberOf(from?.x, "from.x"), y: numberOf(to?.y, "to.y") - numberOf(from?.y, "from.y") }) ?? 0,
        "math.round": (value) => Math.round(numberOf(value, "value")),
        "math.floor": (value) => Math.floor(numberOf(value, "value")),
        "math.ceil": (value) => Math.ceil(numberOf(value, "value")),
        "math.abs": (value) => Math.abs(numberOf(value, "value")),
        "math.min": (a, b) => Math.min(numberOf(a, "a"), numberOf(b, "b")),
        "math.max": (a, b) => Math.max(numberOf(a, "a"), numberOf(b, "b")),
)js",
    R"js(        "list.add": (items, value) => {
            itemsOf(items, "the list").push(value);
        },
        "list.insert": (items, index, value) => {
            const list = itemsOf(items, "the list");
            list.splice(placeOf(index, list.length), 0, value);
        },
        "list.removeAt": (items, index) => {
            const list = itemsOf(items, "the list");
            return list.splice(placeOf(index, list.length - 1), 1)[0];
        },
        "list.remove": (items, value) => {
            const list = itemsOf(items, "the list");
            const at = list.indexOf(value);
            if (at < 0) {
                return false;
            }
            list.splice(at, 1);
            return true;
        },
        "list.indexOf": (items, value) => itemsOf(items, "the list").indexOf(value),
        "list.at": (items, index) => itemsOf(items, "the list")[index],
        "list.setAt": (items, index, value) => {
            const list = itemsOf(items, "the list");
            list[placeOf(index, list.length - 1)] = value;
        },
        "list.size": (items) => itemsOf(items, "the list").length,
        "list.has": (items, value) => itemsOf(items, "the list").includes(value),
        "list.sort": (items) => {
            sorted(itemsOf(items, "the list"));
        },
        "list.shuffle": (items) => {
            const list = itemsOf(items, "the list");
            for (let at = list.length - 1; at > 0; at -= 1) {
                const pick = Math.floor(Math.random() * (at + 1));
                const swap = list[at];
                list[at] = list[pick];
                list[pick] = swap;
            }
        },
        "list.clear": (items) => {
            itemsOf(items, "the list").length = 0;
        },
        "dict.make": () => new Map(),
        "dict.set": (map, key, value) => {
            mapOf(map, "the dictionary").set(key, value);
        },
        "dict.get": (map, key) => mapOf(map, "the dictionary").get(key),
        "dict.has": (map, key) => mapOf(map, "the dictionary").has(key),
        "dict.remove": (map, key) => mapOf(map, "the dictionary").delete(key),
        "dict.keys": (map) => Array.from(mapOf(map, "the dictionary").keys()),
        "dict.values": (map) => Array.from(mapOf(map, "the dictionary").values()),
        "dict.size": (map) => mapOf(map, "the dictionary").size,
        "dict.clear": (map) => {
            mapOf(map, "the dictionary").clear();
        },
        "set.make": () => new Set(),
        "set.add": (items, value) => {
            setOf(items, "the set").add(value);
        },
        "set.has": (items, value) => setOf(items, "the set").has(value),
        "set.remove": (items, value) => setOf(items, "the set").delete(value),
        "set.values": (items) => Array.from(setOf(items, "the set").values()),
        "set.size": (items) => setOf(items, "the set").size,
        "set.clear": (items) => {
            setOf(items, "the set").clear();
        },
        "text.join": (parts, separator) =>
            itemsOf(parts, "the parts").join(separator === undefined ? "" : textOf(separator, "the separator")),
        "text.format": (template, ...values) =>
            textOf(template, "the template").replace(/\{(\d+)\}/g, (whole, number) => {
                const pick = Number(number);
                return pick < values.length ? String(values[pick]) : whole;
            }),
        "text.find": (value, part) => textOf(value, "the text").indexOf(textOf(part, "what to find")),
        "text.has": (value, part) => textOf(value, "the text").includes(textOf(part, "what to find")),
        "text.split": (value, separator) => textOf(value, "the text").split(textOf(separator, "the separator")),
        "text.replace": (value, part, instead) =>
            textOf(value, "the text").replace(textOf(part, "what to find"), () => textOf(instead, "the new text")),
        "text.upper": (value) => textOf(value, "the text").toUpperCase(),
        "text.lower": (value) => textOf(value, "the text").toLowerCase(),
        "text.trim": (value) => textOf(value, "the text").trim(),
        "text.length": (value) => textOf(value, "the text").length,
)js",
    R"js(        "touch.tap": function tap(first, second, third) {
            const [x, y] = pointOf(first, second);
            const ms = first !== null && typeof first === "object" ? second ?? third : third;
            return act(() => host.tap(x, y, ms));
        },
        "touch.longPress": function longPress(first, second, third) {
            const [x, y] = pointOf(first, second);
            const given = first !== null && typeof first === "object" ? second ?? third : third;
            return act(() => host.tap(x, y, given === undefined ? 800 : given));
        },
        "touch.swipe": function swipe(first, second, third, fourth, fifth) {
            const objects = first !== null && typeof first === "object";
            const spaced = objects && second === undefined && third !== undefined;
            const [fromX, fromY] = pointOf(first, second);
            const [toX, toY] = spaced || !objects ? pointOf(third, fourth) : pointOf(second);
            const ms = objects && !spaced ? third : fifth;
            return act(() => host.swipe(fromX, fromY, toX, toY, ms));
        },
        "touch.down": function down(first, second) {
            const [x, y] = pointOf(first, second);
            const finger = freeze(new Finger(world, host.fingerDown(x, y)));
            own(() => finger.up());
            return finger;
        },
        "touch.pinch": function pinch(center, from, to, durationMs) {
            const [x, y] = pointOf(center);
            const spread = (value) => {
                if (!(typeof value === "number" && value >= 0 && value <= 1)) {
                    throw new RangeError("GS-API-002 the distance between the fingers must be from 0 to 1");
                }
                return value / 2;
            };
            const start = spread(from);
            const end = spread(to);
            const ms = durationOf(durationMs, 300);
            const edge = (value) => Math.min(1, Math.max(0, value));
            return act(async () => {
                const left = freeze(new Finger(world, host.fingerDown(edge(x - start), y)));
                const right = freeze(new Finger(world, host.fingerDown(edge(x + start), y)));
                own(() => {
                    left.up();
                    right.up();
                });
)js",
    R"js(                await Promise.all([left.move(edge(x - end), y, ms), right.move(edge(x + end), y, ms)]);
                left.up();
                right.up();
            });
        },
        "touch.releaseAll": function releaseAll() {
            host.liftAll();
        },
        "mapping.get": function get(id) {
            return typeof id === "string" && Object.hasOwn(controlsTable, id) ? controlsTable[id] : null;
        },
        "mapping.all": function all(type) {
            const list = Object.values(controlsTable).filter((control) => control !== null);
            if (type === undefined) {
                return list;
            }
            if (type instanceof Interface || (typeof type === "function" && type.prototype instanceof Component)) {
                return list.filter((control) => fits(control, type));
            }
            if (typeof type !== "string" || !Object.hasOwn(kinds, type)) {
                throw new RangeError("GS-API-017 the type must be one of " + Object.keys(kinds).join(", ") +
                    ", a component class or an interface");
            }
            return list.filter((control) => control.type === type);
        },
        "mapping.on": () => appCall("keymap", true),
        "mapping.off": () => appCall("keymap", false),
        "mapping.toggle": () => appCall("keymap", "toggle"),
        "mapping.isOn": () => appCall("keymap", null),
        "hints.show": () => appCall("hints", { visible: true }),
        "hints.hide": () => appCall("hints", { visible: false }),
        "hints.toggle": () => appCall("hints", { visible: "toggle" }),
        "hints.setOpacity": (opacity) => {
            if (!(typeof opacity === "number" && opacity >= 0 && opacity <= 1)) {
                throw new RangeError("GS-API-017 the opacity must be from 0 to 1");
            }
            return appCall("hints", { opacity });
        },
        "profile.current": () => appCall("profile", null),
        "profile.switchTo": (name) => appCall("profile", { to: nameOf(name) }),
        "profile.next": () => appCall("profile", { step: 1 }),
        "profile.previous": () => appCall("profile", { step: -1 }),
        "device.launch": (name, options) => appCall("launch", { package: nameOf(name), restart: Boolean(options?.restart) }),
        "device.screenOff": () => appCall("screen", false),
        "device.screenOn": () => appCall("screen", true),
        "device.foregroundApp": () => appCall("foreground", null),
        "device.onForegroundApp": (handler, options) =>
            listen("app", "foreground", handler, options, "device.onForegroundApp"),
        "device.onRotate": (handler, options) => listen("app", "rotation", handler, options, "device.onRotate"),
        "device.connected": () => host.connected(),
        "device.onDisconnect": (handler, options) =>
            listen("app", "disconnect", handler, options, "device.onDisconnect"),
        "device.onReconnect": (handler, options) => listen("app", "reconnect", handler, options, "device.onReconnect"),
        "device.onInputBox": (handler, options) => listen("app", "inputBox", handler, options, "device.onInputBox"),
        "device.rotate": (orientation) => {
            const mode = ["auto", "portrait", "landscape"].indexOf(orientation);
            if (mode < 0) {
                throw new RangeError("GS-API-017 the orientation must be \"auto\", \"portrait\" or \"landscape\"");
            }
            return appCall("rotate", mode);
        },
        "device.notifications": () => host.call("panel.show", JSON.stringify({ kind: "notifications" })),
        "device.quickSettings": () => host.call("panel.show", JSON.stringify({ kind: "settings" })),
        "device.collapsePanels": () => host.call("panel.show", JSON.stringify({ kind: "collapse" })),
        "window.focused": () => appCall("focused", null) === true,
        "window.onFocus": (handler, options) => listen("app", "focus", handler, options, "window.onFocus"),
        "window.onBlur": (handler, options) => listen("app", "blur", handler, options, "window.onBlur"),
        "events.on": (topic, handler, options) => {
            if (typeof topic !== "string") {
                throw new TypeError("GS-API-068 the topic must be text");
            }
            const colon = topic.indexOf(":");
            const from = colon < 0 ? "" : topic.slice(0, colon);
            if (!/^[a-z0-9.-]{1,64}$/.test(colon < 0 ? topic : topic.slice(colon + 1)) ||
                (colon >= 0 && (from.length > 64 || !serviceIdPattern.test(from)))) {
                throw new RangeError("GS-API-068 the topic must be 1 to 64 lowercase letters, digits, dots and dashes, " +
                    "alone or after the id of an extension this one depends on and a colon");
            }
            return listen("extEvent", topic, handler, options, "events.on(" + topic + ")");
        },
        "ui.progress": (title, value) => {
            if (title === null || title === undefined) {
                appCall("progress", null);
                return;
            }
            if (!(typeof value === "number" && value >= 0 && value <= 1)) {
                throw new RangeError("GS-API-017 the progress must be from 0 to 1");
            }
            appCall("progress", { title: String(title).slice(0, 80), value });
        },
        "ui.notify": (title, text) =>
            appCall("notify", { title: String(title ?? "").slice(0, 64), text: String(text ?? "").slice(0, 256) }) ===
            true,
        "log.time": (name) => {
            timers.set(nameOf(name), now());
        },
        "log.timeEnd": (name) => {
            const started = timers.get(nameOf(name));
            if (started === undefined) {
                globalThis.log.warn(name + ": log.time() was not called with this name");
                return null;
            }
            timers.delete(name);
            const ms = Math.round(now() - started);
            globalThis.log.info(name + ": " + ms + " ms");
            return ms;
        },
        "vision.waitFor": (image, options) => {
            const { timeoutMs, intervalMs, find } = lookOptions(options, 10000, 250);
            const deadline = now() + timeoutMs;
            let next = lookOrBlind(image, find, deadline);
            return (async () => {
                for (;;) {
                    const look = await next;
                    if (look.blind !== undefined) {
                        if (now() >= deadline) {
                            throw look.blind;
                        }
                    } else if (look.found !== null) {
                        return look.found;
                    } else if (now() >= deadline) {
                        return null;
                    }
                    await host.sleep(gapBefore(intervalMs, deadline));
                    next = lookOrBlind(image, find, deadline);
                }
            })();
        },
        "vision.waitGone": (image, options) => {
            const { timeoutMs, intervalMs, find } = lookOptions(options, 10000, 250);
            const deadline = now() + timeoutMs;
            let next = lookOrBlind(image, find, deadline);
            return (async () => {
                for (;;) {
                    const look = await next;
                    if (look.blind !== undefined) {
                        if (now() >= deadline) {
                            throw look.blind;
                        }
                    } else if (look.found === null) {
                        return true;
                    } else if (now() >= deadline) {
                        return false;
                    }
                    await host.sleep(gapBefore(intervalMs, deadline));
                    next = lookOrBlind(image, find, deadline);
                }
            })();
        },
        "vision.findAndTap": (image, options) => {
            const look = globalThis.vision.find(image, options);
            return (async () => {
                const found = await look;
                if (found !== null) {
                    await host.tap(found.x, found.y, undefined);
                }
                return found;
            })();
        },
        "vision.watch": (image, onAppear, onGone, options) => {
            const scope = scopeOf(options, "task");
            const appear = makeListener(onAppear, options, "vision.watch");
            const gone = onGone === undefined || onGone === null ? null : makeListener(onGone, options, "vision.watch");
            const { intervalMs, find } = lookOptions(options, undefined, 500);
            const lookMs = find.timeoutMs ?? 2000;
            const look = () => lookOrBlind(image, find, now() + lookMs);
            let pending = look();
            let shown = false;
            const looker = host.spawn(async ({ signal }) => {
                for (;;) {
                    const seen = await pending;
                    if (seen.found !== undefined) {
                        if (seen.found !== null && !shown) {
                            shown = true;
                            react(appear, seen.found);
                        } else if (seen.found === null && shown) {
                            shown = false;
                            if (gone !== null) {
                                react(gone, {});
                            }
                        }
                    }
                    await host.sleep(intervalMs);
                    if (signal.aborted) {
                        return;
                    }
                    pending = look();
                }
            }, "vision.watch", {});
            const dispose = () => {
                if (!appear.active) {
                    return;
                }
                appear.active = false;
                host.cancel(looker);
                stopAll(appear);
                if (gone !== null) {
                    gone.active = false;
                    stopAll(gone);
                }
            };
            ownAs(dispose, scope);
            return disposable(dispose);
        },
        "vision.capture": (region, options) =>
            host.capture(region, options).then((made) => (made === null ? null : capturedImage(made))),
        "vision.onChange": (region, handler, options) => {
            const scope = scopeOf(options, "task");
            const listener = makeListener(handler, options, "vision.onChange");
            const { intervalMs, find } = lookOptions(options, undefined, 500);
            const key = "onChange " + ++changeWatches;
            const look = () => changedOrBlind(host.changed(key, region, { threshold: find.threshold }));
            let pending = look();
            const looker = host.spawn(async ({ signal }) => {
                for (;;) {
                    if ((await pending).changed === true) {
                        react(listener, {});
                    }
                    await host.sleep(intervalMs);
                    if (signal.aborted) {
                        return;
                    }
                    pending = look();
                }
            }, "vision.onChange", {});
            const dispose = () => {
                if (!listener.active) {
                    return;
                }
                listener.active = false;
                host.cancel(looker);
                stopAll(listener);
            };
            ownAs(dispose, scope);
            return disposable(dispose);
        },
        "param.number": (value, options) => {
            if (!(typeof value === "number" && Number.isFinite(value))) {
                throw new TypeError("GS-API-034 param.number needs a finite number");
            }
            return paramOf("number", value, options);
        },
        "param.text": (value, options) => {
            if (typeof value !== "string") {
                throw new TypeError("GS-API-034 param.text needs a string");
            }
            return paramOf("text", value, options);
        },
        "prop.key": (value, options) => {
            if (value !== undefined && value !== null && typeof value !== "string") {
                throw new TypeError("GS-API-034 prop.key needs a key name such as \"F\"");
            }
            return propOf("key", value ?? null, options);
        },
        "prop.position": (value, options) => {
            if (value !== undefined && value !== null) {
                if (Array.isArray(value)) {
                    pointOf(value[0], value[1]);
                } else {
                    pointOf(value);
                }
            }
            return propOf("position", value ?? null, options);
        },
        "prop.number": (value, options) => {
            if (!(typeof value === "number" && Number.isFinite(value))) {
                throw new TypeError("GS-API-034 prop.number needs a finite number");
            }
            return propOf("number", value, options);
        },
        "prop.text": (value, options) => {
            if (typeof value !== "string") {
                throw new TypeError("GS-API-034 prop.text needs a string");
            }
            return propOf("text", value, options);
        },
        "prop.toggle": (value, options) => {
            if (typeof value !== "boolean") {
                throw new TypeError("GS-API-034 prop.toggle needs true or false");
            }
            return propOf("toggle", value, options);
        },
        "prop.component": (value, options) => {
            if (value instanceof Interface || (typeof value === "function" &&
                (value === Component || value.prototype instanceof Component))) {
                return propOf("component", null, options, value);
            }
            if (value !== undefined && value !== null && typeof value !== "string") {
                throw new TypeError("GS-API-034 prop.component needs a component id, a component class or an interface");
            }
            return propOf("component", value ?? null, options);
        },
        "param.toggle": (value, options) => {
            if (typeof value !== "boolean") {
                throw new TypeError("GS-API-034 param.toggle needs true or false");
            }
            return paramOf("toggle", value, options);
        },
    };

    let bpRecordSteps = false;

    class Task {
        #params;

        constructor() {
            const declared = this.constructor.params ?? {};
            const given = appCall("taskParams", null);
            const values = Object.create(null);
            for (const [name, spec] of Object.entries(declared)) {
                const fallback = spec !== null && typeof spec === "object" && "value" in spec ? spec.value : spec;
                const chosen = given !== null && typeof given === "object" ? given[name] : undefined;
                values[name] = chosen !== undefined && typeof chosen === typeof fallback ? chosen : fallback;
            }
            this.#params = freeze(values);
            bpRecordSteps = appCall("taskStep", null) === true;
        }

        get params() {
            return this.#params;
        }

        progress(text) {
            appCall("taskProgress", String(text));
        }

        async run() {
            throw new TypeError("GS-API-035 a task needs its own run()");
        }
    }
    defineProperty(Task.prototype, Symbol.toStringTag, { value: "Task" });
    freeze(Task.prototype);
    defineProperty(globalThis, "Task", { ...replaceable, value: Task });
    defineProperty(globalThis, "machine", { ...replaceable, value: library.machine });
)js",
    R"js(    const bpMostSteps = 1000000;
    const bpInst = () => ({ out: Object.create(null), waits: Object.create(null) });
    const bpFrame = (runaway, inst) => {
        const shared = inst !== null && typeof inst === "object" ? inst : bpInst();
        return {
            root: { steps: 0, stopped: false, failed: undefined, runaway: typeof runaway === "string" ? runaway : "" },
            inst: shared,
            out: shared.out,
        };
    };
    const bpChild = (f) => ({ root: f.root, out: Object.create(null), inst: f.inst, self: f.self, to: f.to });
    const bpPath = (f, parent) => {
        let resume = () => {};
        const paused = new Promise((resolve) => {
            resume = resolve;
        });
        return {
            f,
            parent: parent === undefined ? null : parent,
            stop: false,
            loop: parent !== undefined && parent !== null ? parent.loop : null,
            broken: false,
            paused,
            resume,
        };
    };
    const bpStopped = (t) => {
        const root = t.f.root;
        if (root.stopped || root.failed !== undefined) {
            return true;
        }
        for (let each = t; each !== null; each = each.parent) {
            if (each.stop) {
                return true;
            }
        }
        return false;
    };
    const bpBlame = (error, id) => {
        if (error === null || (typeof error !== "object" && typeof error !== "function")) {
            const made = new Error(String(error));
            made.gsNode = typeof id === "string" ? id : "";
            return made;
        }
        if (error.gsNode === undefined && typeof id === "string" && id !== "") {
            try {
                defineProperty(error, "gsNode", { value: id, writable: true, configurable: true, enumerable: false });
            } catch {
                error.gsNode = id;
            }
        }
        return error;
    };
    const bpFail = (t, error) => {
        const root = t.f.root;
        if (root.failed === undefined) {
            root.failed = bpBlame(error, "");
        }
    };
    const bpStep = (t, id, title) => {
        const root = t.f.root;
        root.steps += 1;
        if (root.steps > bpMostSteps) {
            const error = new Error(String(root.runaway).replace("{0}", String(title === undefined ? id : title)));
            error.gsNode = id;
            throw error;
        }
        if (bpRecordSteps) {
            appCall("taskStep", { node: String(id), name: String(title === undefined ? id : title) });
        }
    };
    const bpWait = (t) => {
        t.f.root.steps = 0;
        for (let each = t; each !== null; each = each.parent) {
            const resume = each.resume;
            each.resume = () => {};
            resume();
        }
    };
    const bpStop = (f) => {
        f.root.stopped = true;
    };
    const bpBreak = (t) => {
        if (t.loop !== null && t.loop !== undefined) {
            t.loop.broken = true;
        }
        t.stop = true;
    };
    const bpDone = (f) => {
        if (f.root.failed !== undefined) {
            throw f.root.failed;
        }
    };
    const bpOut = (f, node, pin, fallback) => {
        const made = f.out[node];
        if (made === undefined) {
            return fallback;
        }
        const value = made[pin];
        return value === undefined ? fallback : value;
    };
    const bpRaw = (f, node, pin) => {
        const made = f.out[node];
        return made === undefined ? undefined : made[pin];
    };
    const bpSubscribe = (inst, id, make) => {
        const store = inst !== null && typeof inst === "object" ? inst : bpInst();
        const keep = (handle) => {
            store.out[id] = { subscription: handle === undefined ? null : handle };
        };
        let made;
        try {
            made = make();
        } catch (error) {
            keep(null);
            throw error;
        }
        if (made === null || (typeof made !== "object" && typeof made !== "function")
            || typeof made.then !== "function") {
            keep(made);
            return made;
        }
        keep(null);
        const settled = made.then(keep);
        if (typeof made.catch === "function") {
            made.catch(() => {});
        }
        return settled;
    };
    const bpPure = (f, e, id, make) => {
        const found = e.get(id);
        if (found !== undefined) {
            return found;
        }
        const value = make(f, e);
        e.set(id, value);
        return value;
    };
    const bpSequence = async (p, starts) => {
        const running = [];
        for (const start of starts) {
            if (start === null || start === undefined) {
                continue;
            }
            if (bpStopped(p)) {
                break;
            }
            const t = bpPath(p.f, p);
            const done = Promise.resolve().then(() => start(t));
            done.catch((error) => {
                bpFail(t, error);
            });
            running.push(done.catch(() => {}));
            await Promise.race([done.catch(() => {}), t.paused]);
        }
        await Promise.all(running);
    };
    const bpTurn = async (p, make) => {
        const t = bpPath(p.f, p);
        t.loop = t;
        const done = Promise.resolve().then(() => make(t));
        done.catch((error) => {
            bpFail(t, error);
        });
        await Promise.race([done.catch(() => {}), t.paused]);
        return t;
    };
    const bpDelay = (f, id, ms, retrigger) => {
        const waits = f.inst.waits;
        const duration = Math.max(0, Number(ms) || 0);
        const running = waits[id];
        if (running !== undefined) {
            if (retrigger === true) {
                running.again(duration);
            }
            return null;
        }
        const entry = { timer: 0, again: null };
        const countdown = new Promise((resolve, reject) => {
            const finish = () => {
                entry.timer = 0;
                if (waits[id] === entry) {
                    delete waits[id];
                }
                resolve();
            };
            entry.again = (length) => {
                const mark = {};
                entry.timer = mark;
                globalThis.sleep(length).then(() => {
                    if (entry.timer === mark) {
                        finish();
                    }
                }, (error) => {
                    if (entry.timer === mark) {
                        entry.timer = 0;
                        if (waits[id] === entry) {
                            delete waits[id];
                        }
                        reject(error);
                    }
                });
            };
        });
        waits[id] = entry;
        entry.again(duration);
        return countdown;
    };
    const bpTextOf = (value) => {
        if (typeof value === "string") {
            return value;
        }
        if (typeof value === "boolean" || typeof value === "number") {
            return String(value);
        }
        if (value === null || value === undefined) {
            return "";
        }
        if (Array.isArray(value)) {
            return value.map(bpTextOf).join(", ");
        }
        if (value instanceof Set) {
            return Array.from(value, bpTextOf).join(", ");
        }
        if (value instanceof Map) {
            return Array.from(value.values(), bpTextOf).join(", ");
        }
        if (typeof value === "object") {
            if (typeof value.name === "string") {
                return value.name;
            }
            if (typeof value.x === "number" && typeof value.y === "number") {
                return typeof value.width === "number" && typeof value.height === "number"
                    ? value.x + ", " + value.y + ", " + value.width + ", " + value.height
                    : value.x + ", " + value.y;
            }
        }
        return String(value);
    };
    const bpDefault = (type) => {
        const text = String(type === undefined || type === null ? "any" : type);
        const cut = text.indexOf("<");
        switch (cut < 0 ? text : text.slice(0, cut)) {
        case "bool":
            return false;
        case "int":
        case "float":
        case "duration":
            return 0;
        case "text":
        case "image":
        case "key":
            return "";
        case "color":
            return "#000000";
        case "point":
            return freeze({ x: 0.5, y: 0.5 });
        case "region":
            return freeze({ x: 0, y: 0, width: 1, height: 1 });
        case "list":
            return [];
        case "set":
            return new Set();
        case "dict":
            return new Map();
        default:
            return null;
        }
    };
    const bpNumber = (value) => {
        if (typeof value === "number") {
            return value;
        }
        if (typeof value === "boolean") {
            return value ? 1 : 0;
        }
        if (typeof value === "string") {
            const text = value.trim();
            if (text.length === 0) {
                return 0;
            }
            const parsed = Number(text);
            return Number.isFinite(parsed) ? parsed : 0;
        }
        return 0;
    };
    const bpConvert = (from, to, value, options) => {
        const target = String(to === undefined || to === null ? "" : to);
        const source = String(from === undefined || from === null ? "" : from);
        const list = Array.isArray(options) ? options : [];
        const paired = list.length > 0 && Array.isArray(list[0]);
        const names = paired ? list.map((item) => String(item[0])) : list;
        const values = paired ? list.map((item) => item[1]) : list;
        const enumIndex = (item) => {
            const at = values.indexOf(item);
            if (at >= 0) {
                return at;
            }
            return names.indexOf(typeof item === "string" ? item : String(item));
        };
        if (target.startsWith("enum:")) {
            const name = typeof value === "string" ? value : bpTextOf(value);
            const at = enumIndex(value);
            if (at >= 0) {
                return values[at];
            }
            const byName = names.indexOf(name);
            if (byName >= 0) {
                return values[byName];
            }
            return values.length > 0 ? values[0] : "";
        }
        const cut = target.indexOf("<");
        const base = cut < 0 ? target : target.slice(0, cut);
        if (base === "int" && source.startsWith("enum:")) {
            const at = enumIndex(value);
            if (at < 0) {
                return 0;
            }
            return paired && typeof values[at] === "number" ? values[at] : at;
        }
        switch (base) {
        case "text":
            if (source.startsWith("enum:") && paired) {
                const at = enumIndex(value);
                if (at >= 0) {
                    return names[at];
                }
            }
            return bpTextOf(value);
        case "int":
            return Math.trunc(bpNumber(value));
        case "float":
        case "duration":
            return bpNumber(value);
        case "point": {
            if (value === null || typeof value !== "object") {
                return bpDefault("point");
            }
            if (typeof value.width === "number" && typeof value.height === "number") {
                return freeze({ x: value.x + value.width / 2, y: value.y + value.height / 2 });
            }
            return freeze({ x: value.x, y: value.y });
        }
        default:
            return value;
        }
    };
    const bpCallable = (value) => {
        if (typeof value === "function") {
            return value;
        }
        if (value !== null && value !== undefined && typeof value.start === "function") {
            return (...args) => value.start(args);
        }
        return undefined;
    };
    const bpStateOf = (state, id, make) => {
        let entry = state[id];
        if (entry === undefined) {
            entry = make();
            state[id] = entry;
        }
        return entry;
    };
    const bpDoOnce = (state, id, closed) => {
        const entry = bpStateOf(state, id, () => ({ used: closed === true }));
        if (entry.used) {
            return false;
        }
        entry.used = true;
        return true;
    };
    const bpResetOnce = (state, id) => {
        const entry = state[id];
        if (entry !== undefined) {
            entry.used = false;
        }
    };
    const bpDoN = (state, id, n) => {
        const entry = bpStateOf(state, id, () => ({ count: 0 }));
        const most = Math.max(0, Math.floor(Number(n) || 0));
        if (entry.count >= most) {
            return 0;
        }
        entry.count += 1;
        return entry.count;
    };
    const bpResetDoN = (state, id) => {
        const entry = state[id];
        if (entry !== undefined) {
            entry.count = 0;
        }
    };
    const bpFlipFlop = (state, id) => {
        const entry = bpStateOf(state, id, () => ({ a: false }));
        entry.a = !entry.a;
        return entry.a;
    };
    const bpGate = (state, id, closed) => bpStateOf(state, id, () => ({ open: closed !== true }));
    const bpMultiGate = (state, id, count, random, loop, startIndex) => {
        const total = Math.max(1, Math.floor(Number(count) || 1));
        const entry = bpStateOf(state, id, () => ({
            total,
            wrap: loop === true,
            mixed: random === true,
            next: Math.max(0, Math.min(total - 1, Math.floor(Number(startIndex) || 0))),
            order: null,
        }));
        if (entry.total !== total) {
            entry.total = total;
            entry.next = 0;
            entry.order = null;
        }
        if (entry.next >= total) {
            return -1;
        }
        let index = entry.next;
        if (entry.mixed) {
            if (entry.order === null) {
                entry.order = [];
                for (let n = 0; n < total; n += 1) {
                    entry.order.push(n);
                }
                for (let n = total - 1; n > 0; n -= 1) {
                    const pick = Math.floor(Math.random() * (n + 1));
                    const swap = entry.order[n];
                    entry.order[n] = entry.order[pick];
                    entry.order[pick] = swap;
                }
            }
            index = entry.order[entry.next];
        }
        entry.next = entry.wrap && entry.next + 1 >= total ? 0 : Math.min(entry.next + 1, total);
        if (entry.next === 0) {
            entry.order = null;
        }
        return index;
    };
    const bpTimelinePoint = (value) => {
        const x = value !== null && typeof value === "object" && typeof value.x === "number" ? value.x : 0.5;
        const y = value !== null && typeof value === "object" && typeof value.y === "number" ? value.y : 0.5;
        return freeze({ x, y });
    };
)js",
    R"js(    const bpExtra = {};
)js",
    R"js(    const bpTimeNumber = (value, fallback) => {
        const number = Number(value);
        return Number.isFinite(number) ? number : fallback;
    };
    const bpTimeWhole = (value, fallback) => Math.trunc(bpTimeNumber(value, fallback));
    const bpTimeDate = (value) => new Date(bpTimeWhole(value, 0));
    const bpTimeUnit = (unit) => {
        if (unit === "s") {
            return 1000;
        }
        if (unit === "min") {
            return 60000;
        }
        if (unit === "h") {
            return 3600000;
        }
        if (unit === "d") {
            return 86400000;
        }
        return 1;
    };
    const bpTimeClock = (value) => {
        const match = /^(\d{1,2}):(\d{1,2})$/.exec(bpTextOf(value));
        if (match === null) {
            return null;
        }
        const hour = Number(match[1]);
        const minute = Number(match[2]);
        return hour <= 23 && minute <= 59 ? hour * 60 + minute : null;
    };
    bpExtra.time = freeze({
        now: () => wallNow(),
        make: (year, month, day, hour, minute, second, millisecond) => {
            const at = new Date(2000, 0, 1, 0, 0, 0, 0);
            at.setFullYear(bpTimeWhole(year, 1970), bpTimeWhole(month, 1) - 1, bpTimeWhole(day, 1));
            at.setHours(bpTimeWhole(hour, 0), bpTimeWhole(minute, 0), bpTimeWhole(second, 0),
                bpTimeWhole(millisecond, 0));
            return at.getTime();
        },
        of: (value) => {
            const at = bpTimeDate(value);
            const year = at.getFullYear();
            return freeze({
                year,
                month: at.getMonth() + 1,
                day: at.getDate(),
                hour: at.getHours(),
                minute: at.getMinutes(),
                second: at.getSeconds(),
                millisecond: at.getMilliseconds(),
                dayOfWeek: ((at.getDay() + 6) % 7) + 1,
                dayOfYear:
                    Math.round((Date.UTC(year, at.getMonth(), at.getDate()) - Date.UTC(year, 0, 1)) / 86400000) + 1,
            });
        },
        format: (value, pattern) => {
            const at = bpTimeDate(value);
            const shown = typeof pattern === "string" && pattern !== "" ? pattern : "yyyy-MM-dd HH:mm:ss";
            const two = (number) => (number < 10 ? "0" : "") + number;
            const three = (number) => (number < 10 ? "00" : (number < 100 ? "0" : "")) + number;
            const parts = {
                yyyy: String(at.getFullYear()),
                MM: two(at.getMonth() + 1),
                M: String(at.getMonth() + 1),
                dd: two(at.getDate()),
                d: String(at.getDate()),
                HH: two(at.getHours()),
                H: String(at.getHours()),
                mm: two(at.getMinutes()),
                ss: two(at.getSeconds()),
                SSS: three(at.getMilliseconds()),
            };
            return shown.replace(/yyyy|SSS|MM|M|dd|d|HH|H|mm|ss/g, (token) => parts[token]);
        },
        add: (value, amount, unit) => bpTimeDate(value).getTime() + bpTimeNumber(amount, 0) * bpTimeUnit(unit),
        between: (from, to, unit) => (bpTimeDate(to).getTime() - bpTimeDate(from).getTime()) / bpTimeUnit(unit),
        startOfDay: (value) => {
            const at = bpTimeDate(value);
            at.setHours(0, 0, 0, 0);
            return at.getTime();
        },
        todayAt: (hour, minute) => {
            const at = new Date(bpTimeWhole(wallNow(), 0));
            at.setHours(bpTimeWhole(hour, 0), bpTimeWhole(minute, 0), 0, 0);
            return at.getTime();
        },
        isTimeOfDayBetween: (value, from, to) => {
            const start = bpTimeClock(from);
            const end = bpTimeClock(to);
            if (start === null || end === null) {
                return false;
            }
            const at = bpTimeDate(value);
            const minute = at.getHours() * 60 + at.getMinutes();
            return start <= end ? minute >= start && minute <= end : minute >= start || minute <= end;
        },
    });
)js",
    R"js(    bpExtra.objects = freeze({
        callable: (value) => {
            if (typeof value === "function") {
                return value;
            }
            if (value !== null && value !== undefined && typeof value.start === "function") {
                return (...args) => value.start(args);
            }
            return undefined;
        },
        invoke: (target, member, args) => {
            const method = target[member];
            if (typeof method !== "function") {
                throw new TypeError("The object has no function " + member);
            }
            return method.apply(target, Array.isArray(args) ? args : []);
        },
        read: (target, member) => target[member],
        write: (target, member, value) => {
            target[member] = value;
        },
        bind: (target, member, args) => {
            const listen = target[member];
            if (typeof listen !== "function") {
                throw new TypeError("The object has no event " + member);
            }
            return inScope("logic", () => listen.apply(target, Array.isArray(args) ? args : []));
        },
    });
)js",
    R"js(    const bpMakePlain = (value, depth) => {
        if (value === null || value === undefined) {
            return null;
        }
        const kind = typeof value;
        if (kind === "number") {
            return Number.isFinite(value) ? value : null;
        }
        if (kind === "boolean" || kind === "string") {
            return value;
        }
        if (kind !== "object" || depth > 32) {
            return null;
        }
        if (value instanceof Map) {
            const out = {};
            for (const [key, item] of value) {
                out[String(key)] = bpMakePlain(item, depth + 1);
            }
            return out;
        }
        if (value instanceof Set) {
            const out = [];
            for (const item of value) {
                out.push(bpMakePlain(item, depth + 1));
            }
            return out;
        }
        if (Array.isArray(value)) {
            return value.map((item) => bpMakePlain(item, depth + 1));
        }
        if (ArrayBuffer.isView(value)) {
            return Array.from(value, (item) => bpMakePlain(item, depth + 1));
        }
        const out = {};
        for (const key of Object.keys(value)) {
            out[key] = bpMakePlain(value[key], depth + 1);
        }
        return out;
    };
    const bpMakeMembers = (base, defaults, changes) => {
        const out = {};
        for (const key of Object.keys(defaults ?? {})) {
            out[key] = defaults[key];
        }
        if (base !== null && typeof base === "object") {
            for (const key of Object.keys(base)) {
                out[key] = base[key];
            }
        }
        for (const key of Object.keys(changes ?? {})) {
            out[key] = changes[key];
        }
        return out;
    };
    bpExtra.make = freeze({
        json: (value) => bpMakePlain(value, 0),
        members: (base, defaults, changes) => bpMakeMembers(base, defaults, changes),
    });
)js",
    R"js(    bpExtra.valid = freeze({
        is: (value) => value !== null && value !== undefined,
        or: (value, fallback) => (value !== null && value !== undefined ? value : fallback),
    });
)js",
    R"js(    let bpTimerNext = 0;
    const bpTimerCallable = (value) => {
        if (typeof value === "function") {
            return value;
        }
        if (value !== null && typeof value === "object" && typeof value.start === "function") {
            return (...args) => value.start(args);
        }
        return undefined;
    };
    const bpTimerHandle = (id) => {
        const made = { id };
        defineProperty(made, Symbol.toStringTag, { value: "Timer" });
        return freeze(made);
    };
    const bpTimerStore = (f) => {
        const inst = f !== null && f !== undefined && f.inst !== null && typeof f.inst === "object" ? f.inst : null;
        if (inst === null) {
            return new Map();
        }
        if (!(inst.timers instanceof Map)) {
            defineProperty(inst, "timers", { value: new Map(), writable: true, configurable: true, enumerable: false });
        }
        return inst.timers;
    };
    const bpTimerRecord = (f, handle) => {
        if (handle === null || handle === undefined || typeof handle !== "object") {
            return undefined;
        }
        if (typeof handle.id !== "number") {
            return undefined;
        }
        return bpTimerStore(f).get(handle.id);
    };
    const bpTimerLeft = (record) => Math.max(0, record.remaining - (now() - record.startedAt));
    const bpTimerStop = (record) => {
        record.stop = true;
        bpTimerStore(record.frame).delete(record.id);
        const task = record.task;
        record.task = 0;
        if (task === 0 || task === host.currentTask()) {
            return;
        }
        host.cancel(task);
    };
    const bpTimerFire = (record) => {
        const handler = bpTimerCallable(record.delegate);
        if (handler === undefined) {
            return;
        }
        let result;
        try {
            result = handler();
        } catch (error) {
            Promise.reject(error);
            return;
        }
        if (result !== null && (typeof result === "object" || typeof result === "function")
            && typeof result.then === "function") {
            result.then(undefined, (error) => {
                Promise.reject(error);
            });
        }
    };
    const bpTimerArm = (record, ms) => {
        record.remaining = Math.max(0, Number(ms) || 0);
        record.startedAt = now();
        const mark = {};
        record.mark = mark;
        record.task = host.spawn(async () => {
            try {
                await globalThis.sleep(record.remaining);
            } catch {
                return;
            }
            if (record.mark !== mark || record.stop || record.paused) {
                return;
            }
            record.task = 0;
            record.elapsed += Math.max(0, now() - record.startedAt);
            if (!record.looping) {
                bpTimerStop(record);
                bpTimerFire(record);
                return;
            }
            record.remaining = record.period;
            bpTimerArm(record, record.period);
            bpTimerFire(record);
        }, "timer", {});
    };
    bpExtra.timers = freeze({
        set: (f, delegate, seconds, looping, initialSeconds) => {
            const period = Math.max(1, Math.round((Number(seconds) || 0) * 1000));
            const first = initialSeconds === null || initialSeconds === undefined
                ? period
                : Math.max(1, Math.round((Number(initialSeconds) || 0) * 1000));
            bpTimerNext += 1;
            const record = {
                id: bpTimerNext,
                frame: f,
                delegate,
                period,
                looping: looping === true,
                remaining: first,
                elapsed: 0,
                startedAt: now(),
                paused: false,
                stop: false,
                mark: null,
                task: 0,
            };
            bpTimerStore(f).set(record.id, record);
            bpTimerArm(record, first);
            return bpTimerHandle(record.id);
        },
        clear: (f, handle) => {
            const record = bpTimerRecord(f, handle);
            if (record !== undefined) {
                bpTimerStop(record);
            }
        },
        pause: (f, handle) => {
            const record = bpTimerRecord(f, handle);
            if (record === undefined || record.paused || record.stop) {
                return;
            }
            const spent = Math.max(0, now() - record.startedAt);
            record.elapsed += spent;
            record.remaining = Math.max(0, record.remaining - spent);
            record.paused = true;
            const task = record.task;
            record.task = 0;
            if (task !== 0 && task !== host.currentTask()) {
                host.cancel(task);
            }
        },
        unpause: (f, handle) => {
            const record = bpTimerRecord(f, handle);
            if (record === undefined || !record.paused) {
                return;
            }
            record.paused = false;
            bpTimerArm(record, record.remaining);
        },
        isActive: (f, handle) => {
            const record = bpTimerRecord(f, handle);
            return record !== undefined && !record.paused;
        },
        isPaused: (f, handle) => {
            const record = bpTimerRecord(f, handle);
            return record !== undefined && record.paused;
        },
        exists: (f, handle) => bpTimerRecord(f, handle) !== undefined,
        remaining: (f, handle) => {
            const record = bpTimerRecord(f, handle);
            if (record === undefined) {
                return -1;
            }
            return (record.paused ? record.remaining : bpTimerLeft(record)) / 1000;
        },
        elapsed: (f, handle) => {
            const record = bpTimerRecord(f, handle);
            if (record === undefined) {
                return -1;
            }
            return (record.elapsed + (record.paused ? 0 : Math.max(0, now() - record.startedAt))) / 1000;
        },
    });
)js",
    R"js(    bpExtra.delegates = freeze({
        of: (fn) => {
            if (typeof fn !== "function") {
                return undefined;
            }
            const made = (...args) => fn(...args);
            defineProperty(made, "start", {
                value: (args) => made(...(Array.isArray(args) ? args : [])),
                configurable: true,
            });
            return made;
        },
        value: (result, pin) => {
            const take = (whole) => {
                if (pin === undefined || pin === null) {
                    return whole;
                }
                if (pin === "" || whole === null || whole === undefined || typeof whole !== "object") {
                    return undefined;
                }
                return whole[pin];
            };
            if (result !== null && (typeof result === "object" || typeof result === "function")
                && typeof result.then === "function") {
                return result.then(take);
            }
            return take(result);
        },
        frame: (f) => {
            const made = bpChild(bpFrame(f.root.runaway, f.inst));
            made.self = f.self;
            return made;
        },
        callable: (value) => {
            if (typeof value === "function") {
                return value;
            }
            if (value !== null && typeof value === "object" && typeof value.start === "function") {
                return (...args) => value.start(args);
            }
            return undefined;
        },
        invoke: async (value, args) => {
            const fn = bpExtra.delegates.callable(value);
            if (fn === undefined) {
                return;
            }
            await fn(...(Array.isArray(args) ? args : []));
        },
    });
)js",
    R"js(    const bpComparePoint = (value) => value !== null && typeof value === "object"
        && typeof value.x === "number" && typeof value.y === "number";
    const bpCompareRegion = (value) => bpComparePoint(value) && typeof value.width === "number"
        && typeof value.height === "number";
    const bpCompareField = (value, key, fallback) => value !== null && typeof value === "object"
        && typeof value[key] === "number" ? value[key] : fallback;
    const bpCompareText = (value) => (typeof value === "string" ? value : bpTextOf(value));
    const bpCompareNumber = (value) => {
        if (typeof value === "number") {
            return Number.isFinite(value) ? value : 0;
        }
        if (typeof value === "boolean") {
            return value ? 1 : 0;
        }
        if (typeof value === "string" && value.trim() !== "") {
            const made = Number(value);
            return Number.isFinite(made) ? made : 0;
        }
        return 0;
    };
    const bpCompareSame = (left, right, ignoreCase) => {
        if (bpCompareRegion(left) || bpCompareRegion(right)) {
            return bpCompareField(left, "x", 0) === bpCompareField(right, "x", 0)
                && bpCompareField(left, "y", 0) === bpCompareField(right, "y", 0)
                && bpCompareField(left, "width", 1) === bpCompareField(right, "width", 1)
                && bpCompareField(left, "height", 1) === bpCompareField(right, "height", 1);
        }
        if (bpComparePoint(left) || bpComparePoint(right)) {
            return bpCompareField(left, "x", 0.5) === bpCompareField(right, "x", 0.5)
                && bpCompareField(left, "y", 0.5) === bpCompareField(right, "y", 0.5);
        }
        if (left === right) {
            return true;
        }
        if (typeof left === "string" && typeof right === "string") {
            return ignoreCase === true && left.toLowerCase() === right.toLowerCase();
        }
        return false;
    };
    const bpCompareOrder = (left, right, ignoreCase) => {
        if (bpComparePoint(left) || bpComparePoint(right)) {
            return null;
        }
        if (typeof left === "number" || typeof right === "number") {
            const one = bpCompareNumber(left);
            const two = bpCompareNumber(right);
            return one < two ? -1 : one > two ? 1 : 0;
        }
        if (typeof left === "string" || typeof right === "string") {
            let one = bpCompareText(left);
            let two = bpCompareText(right);
            if (ignoreCase === true) {
                one = one.toLowerCase();
                two = two.toLowerCase();
            }
            const order = one.localeCompare(two);
            return order < 0 ? -1 : order > 0 ? 1 : 0;
        }
        const one = left === true ? 1 : 0;
        const two = right === true ? 1 : 0;
        return one < two ? -1 : one > two ? 1 : 0;
    };
    const bpCompareSelect = (index, keys, values, fallback) => {
        const list = Array.isArray(values) ? values : [];
        if (typeof index === "number" && Number.isFinite(index)) {
            const at = Math.trunc(index);
            return at >= 0 && at < list.length ? list[at] : fallback;
        }
        const names = Array.isArray(keys) ? keys : [];
        const wanted = bpCompareText(index);
        for (let at = 0; at < names.length; at += 1) {
            if (bpCompareText(names[at]) === wanted) {
                return at < list.length ? list[at] : fallback;
            }
        }
        return fallback;
    };
    bpExtra.compare = freeze({
        equal: (left, right, ignoreCase) => bpCompareSame(left, right, ignoreCase),
        notEqual: (left, right, ignoreCase) => !bpCompareSame(left, right, ignoreCase),
        less: (left, right, ignoreCase) => bpCompareOrder(left, right, ignoreCase) === -1,
        lessEqual: (left, right, ignoreCase) => {
            const order = bpCompareOrder(left, right, ignoreCase);
            return order !== null && order <= 0;
        },
        greater: (left, right, ignoreCase) => bpCompareOrder(left, right, ignoreCase) === 1,
        greaterEqual: (left, right, ignoreCase) => {
            const order = bpCompareOrder(left, right, ignoreCase);
            return order !== null && order >= 0;
        },
        nearlyEqual: (left, right, tolerance) => Math.abs(bpCompareNumber(left) - bpCompareNumber(right))
            <= Math.abs(bpCompareNumber(tolerance)),
        inRange: (value, low, high, includeMin, includeMax) => {
            const at = bpCompareNumber(value);
            const bottom = bpCompareNumber(low);
            const top = bpCompareNumber(high);
            const above = includeMin === false ? at > bottom : at >= bottom;
            const below = includeMax === false ? at < top : at <= top;
            return above && below;
        },
        and: (...values) => values.every((value) => Boolean(value)),
        or: (...values) => values.some((value) => Boolean(value)),
        not: (value) => !Boolean(value),
        xor: (left, right) => Boolean(left) !== Boolean(right),
        nand: (...values) => !values.every((value) => Boolean(value)),
        nor: (...values) => !values.some((value) => Boolean(value)),
        select: (index, keys, values, fallback) => bpCompareSelect(index, keys, values, fallback),
    });
)js",
    R"js(    const bpTextString = (value) => (value === null || value === undefined ? "" : String(value));
    const bpTextCount = (value, most) => Math.min(most, Math.max(0, Math.trunc(Number(value) || 0)));
    const bpTextPrint = (value, durationMs) => {
        const length = Math.min(600000, Math.max(0, Math.trunc(Number(durationMs) || 0)));
        const show = bpTextString(value);
        if (length <= 0 || show === "") {
            return;
        }
        host.spawn(async () => {
            globalThis.ui.text(0.05, 0.05, show, { durationMs: length });
            await host.sleep(length);
        }, "print", {});
    };
    bpExtra.text = freeze({
        print: bpTextPrint,
        append: (parts) => (Array.isArray(parts) ? parts : []).map(bpTextString).join(""),
        left: (value, count) => bpTextString(value).slice(0, bpTextCount(count, 100000)),
        right: (value, count) => {
            const text = bpTextString(value);
            const size = bpTextCount(count, 100000);
            return size === 0 ? "" : text.slice(Math.max(0, text.length - size));
        },
        mid: (value, start, count) => {
            const text = bpTextString(value);
            const from = bpTextCount(start, 1000000);
            return text.slice(from, from + bpTextCount(count, 100000));
        },
        starts: (value, part, ignoreCase) => {
            const text = bpTextString(value);
            const wanted = bpTextString(part);
            return ignoreCase === true ? text.toLowerCase().startsWith(wanted.toLowerCase())
                                       : text.startsWith(wanted);
        },
        ends: (value, part, ignoreCase) => {
            const text = bpTextString(value);
            const wanted = bpTextString(part);
            return ignoreCase === true ? text.toLowerCase().endsWith(wanted.toLowerCase())
                                       : text.endsWith(wanted);
        },
        contains: (value, part, ignoreCase) => {
            const text = bpTextString(value);
            const wanted = bpTextString(part);
            return ignoreCase === true ? text.toLowerCase().includes(wanted.toLowerCase())
                                       : text.includes(wanted);
        },
        number: (value) => {
            const text = bpTextString(value).trim();
            const ok = /^[+-]?(\d+(\.\d*)?|\.\d+)([eE][+-]?\d+)?$/.test(text);
            return ok ? { value: Number(text), valid: true } : { value: 0, valid: false };
        },
        digits: (value) => bpTextString(value).replace(/[^0-9.-]/g, ""),
        padLeft: (value, width, fill) => {
            const text = bpTextString(value);
            const size = bpTextCount(width, 100000);
            if (size <= text.length) {
                return text;
            }
            const unit = bpTextString(fill) === "" ? " " : bpTextString(fill);
            const need = size - text.length;
            return unit.repeat(Math.ceil(need / unit.length)).slice(0, need) + text;
        },
        repeat: (value, times) => {
            const text = bpTextString(value);
            if (text.length === 0) {
                return "";
            }
            const wanted = bpTextCount(times, 1000);
            const fits = Math.min(wanted, Math.floor(100000 / text.length));
            return text.repeat(fits).slice(0, 100000);
        },
        reverse: (value) => Array.from(bpTextString(value)).reverse().join(""),
        isEmpty: (value) => bpTextString(value).length === 0,
        equals: (left, right) => bpTextString(left).toLowerCase() === bpTextString(right).toLowerCase(),
        charAt: (value, index) => {
            const letters = Array.from(bpTextString(value));
            const at = Math.trunc(Number(index));
            return Number.isFinite(at) && at >= 0 && at < letters.length ? letters[at] : "";
        },
        findLast: (value, part) => bpTextString(value).lastIndexOf(bpTextString(part)),
        padRight: (value, width, fill) => {
            const text = bpTextString(value);
            const size = bpTextCount(width, 100000);
            if (size <= text.length) {
                return text;
            }
            const unit = bpTextString(fill) === "" ? " " : bpTextString(fill);
            const need = size - text.length;
            return text + unit.repeat(Math.ceil(need / unit.length)).slice(0, need);
        },
        fromNumber: (value, decimals, grouping) => {
            const asked = Number(value);
            const number = Number.isFinite(asked) ? asked : 0;
            const text = number.toFixed(bpTextCount(decimals, 20));
            if (grouping !== true) {
                return text;
            }
            const negative = text.startsWith("-");
            const body = negative ? text.slice(1) : text;
            const dot = body.indexOf(".");
            const whole = dot < 0 ? body : body.slice(0, dot);
            const rest = dot < 0 ? "" : body.slice(dot);
            return (negative ? "-" : "") + whole.replace(/\B(?=(\d{3})+(?!\d))/g, ",") + rest;
        },
    });
)js",
    R"js(    const bpColList = (value) => (Array.isArray(value) ? value : []);
    const bpColMap = (value) => (value instanceof Map ? value : new Map());
    const bpColSet = (value) => (value instanceof Set ? value : new Set());
    const bpColIndex = (value) => (typeof value === "number" && Number.isFinite(value) ? Math.trunc(value) : -1);
    bpExtra.collections = freeze({
        listAt: (list, index) => {
            const items = bpColList(list);
            const at = bpColIndex(index);
            return at >= 0 && at < items.length ? { valid: true, value: items[at] } : { valid: false };
        },
        listSet: (list, index, value) => {
            const items = bpColList(list);
            const at = bpColIndex(index);
            if (at >= 0 && at < items.length) {
                items[at] = value;
            }
        },
        listInsert: (list, index, value) => {
            const items = bpColList(list);
            const at = Math.max(0, Math.min(items.length, bpColIndex(index)));
            items.splice(at, 0, value);
        },
        listRemoveAt: (list, index) => {
            const items = bpColList(list);
            const at = bpColIndex(index);
            if (at >= 0 && at < items.length) {
                items.splice(at, 1);
            }
        },
        listRemoveItem: (list, value) => {
            const items = bpColList(list);
            const at = items.indexOf(value);
            if (at < 0) {
                return false;
            }
            items.splice(at, 1);
            return true;
        },
        listClear: (list) => {
            bpColList(list).length = 0;
        },
        listAppend: (list, source) => {
            const items = bpColList(list);
            const more = bpColList(source);
            for (let at = 0; at < more.length; at += 1) {
                items.push(more[at]);
            }
        },
        listReverse: (list) => {
            bpColList(list).reverse();
        },
        listShuffle: (list) => {
            const items = bpColList(list);
            for (let at = items.length - 1; at > 0; at -= 1) {
                const pick = Math.floor(Math.random() * (at + 1));
                const swap = items[at];
                items[at] = items[pick];
                items[pick] = swap;
            }
        },
        listAdd: (list, value) => {
            bpColList(list).push(value);
        },
        listAddUnique: (list, value) => {
            const items = bpColList(list);
            if (items.indexOf(value) < 0) {
                items.push(value);
            }
        },
        listLength: (list) => bpColList(list).length,
        listLastIndex: (list) => bpColList(list).length - 1,
        listIndexOf: (list, value) => bpColList(list).indexOf(value),
        listContains: (list, value) => bpColList(list).includes(value),
        listIsValidIndex: (list, index) => {
            const items = bpColList(list);
            const at = bpColIndex(index);
            return at >= 0 && at < items.length;
        },
        listMost: (list, wantMax) => {
            const items = bpColList(list);
            let best = 0;
            let at = -1;
            for (let index = 0; index < items.length; index += 1) {
                const value = items[index];
                if (typeof value !== "number" || !Number.isFinite(value)) {
                    continue;
                }
                if (at < 0 || (wantMax === true ? value > best : value < best)) {
                    best = value;
                    at = index;
                }
            }
            return { value: at < 0 ? 0 : best, index: at };
        },
        listSlice: (list, start, count) => {
            const items = bpColList(list);
            const from = Math.max(0, Math.min(items.length, bpColIndex(start)));
            const many = Math.max(0, bpColIndex(count));
            return items.slice(from, from + many);
        },
        mapSet: (map, key, value) => {
            bpColMap(map).set(key, value);
        },
        mapRemove: (map, key) => bpColMap(map).delete(key),
        mapFind: (map, key) => {
            const found = bpColMap(map);
            return found.has(key) ? { found: true, value: found.get(key) } : { found: false };
        },
        mapContains: (map, key) => bpColMap(map).has(key),
        mapKeys: (map) => Array.from(bpColMap(map).keys()),
        mapValues: (map) => Array.from(bpColMap(map).values()),
        mapLength: (map) => bpColMap(map).size,
        mapClear: (map) => {
            bpColMap(map).clear();
        },
        setAdd: (set, value) => {
            bpColSet(set).add(value);
        },
        setRemove: (set, value) => bpColSet(set).delete(value),
        setContains: (set, value) => bpColSet(set).has(value),
        setUnion: (first, second) => {
            const made = new Set(bpColSet(first));
            for (const value of bpColSet(second)) {
                made.add(value);
            }
            return made;
        },
        setIntersection: (first, second) => {
            const other = bpColSet(second);
            const made = new Set();
            for (const value of bpColSet(first)) {
                if (other.has(value)) {
                    made.add(value);
                }
            }
            return made;
        },
        setDifference: (first, second) => {
            const other = bpColSet(second);
            const made = new Set();
            for (const value of bpColSet(first)) {
                if (!other.has(value)) {
                    made.add(value);
                }
            }
            return made;
        },
        setToArray: (set) => Array.from(bpColSet(set)),
        setLength: (set) => bpColSet(set).size,
        listRandom: (list) => {
            const items = bpColList(list);
            if (items.length === 0) {
                return { valid: false, index: -1 };
            }
            const at = Math.floor(Math.random() * items.length);
            return { valid: true, value: items[at], index: at };
        },
        listFirst: (list) => {
            const items = bpColList(list);
            return items.length > 0 ? { valid: true, value: items[0] } : { valid: false };
        },
        listLast: (list) => {
            const items = bpColList(list);
            return items.length > 0 ? { valid: true, value: items[items.length - 1] } : { valid: false };
        },
        listIsEmpty: (list) => bpColList(list).length === 0,
        listSum: (list) => {
            let total = 0;
            for (const value of bpColList(list)) {
                if (typeof value === "number" && Number.isFinite(value)) {
                    total += value;
                }
            }
            return total;
        },
        listAverage: (list) => {
            const items = bpColList(list);
            let total = 0;
            let count = 0;
            for (let at = 0; at < items.length; at += 1) {
                const value = items[at];
                if (typeof value === "number" && Number.isFinite(value)) {
                    total += value;
                    count += 1;
                }
            }
            return count === 0 ? 0 : total / count;
        },
        listSwap: (list, a, b) => {
            const items = bpColList(list);
            const one = bpColIndex(a);
            const other = bpColIndex(b);
            if (one < 0 || other < 0 || one >= items.length || other >= items.length || one === other) {
                return;
            }
            const kept = items[one];
            items[one] = items[other];
            items[other] = kept;
        },
        listResize: (list, size, fill) => {
            const items = bpColList(list);
            const want = Math.min(100000, Math.max(0, bpColIndex(size)));
            if (want < items.length) {
                items.length = want;
                return;
            }
            while (items.length < want) {
                items.push(fill);
            }
        },
    });
)js",
    R"js(    const bpPointNumber = (value, fallback) =>
        (typeof value === "number" && Number.isFinite(value) ? value : fallback);
    const bpRegionBox = (x, y, width, height) => {
        let left = bpPointNumber(x, 0);
        let top = bpPointNumber(y, 0);
        let wide = bpPointNumber(width, 1);
        let high = bpPointNumber(height, 1);
        if (wide < 0) {
            left += wide;
            wide = -wide;
        }
        if (high < 0) {
            top += high;
            high = -high;
        }
        return freeze({ x: left, y: top, width: wide, height: high });
    };
    const bpPointValue = (value) => (value !== null && typeof value === "object"
        ? freeze({ x: bpPointNumber(value.x, 0.5), y: bpPointNumber(value.y, 0.5) })
        : freeze({ x: 0.5, y: 0.5 }));
    const bpRegionValue = (value) => (value !== null && typeof value === "object"
        ? bpRegionBox(value.x, value.y, value.width, value.height)
        : freeze({ x: 0, y: 0, width: 1, height: 1 }));
    bpExtra.points = freeze({
        make: (x, y) => freeze({ x: bpPointNumber(x, 0), y: bpPointNumber(y, 0) }),
        of: (value) => bpPointValue(value),
        add: (a, b) => {
            const one = bpPointValue(a);
            const other = bpPointValue(b);
            return freeze({ x: one.x + other.x, y: one.y + other.y });
        },
        subtract: (a, b) => {
            const one = bpPointValue(a);
            const other = bpPointValue(b);
            return freeze({ x: one.x - other.x, y: one.y - other.y });
        },
        scale: (value, factor) => {
            const point = bpPointValue(value);
            const times = bpPointNumber(factor, 1);
            return freeze({ x: point.x * times, y: point.y * times });
        },
        lerp: (from, to, alpha) => {
            const one = bpPointValue(from);
            const other = bpPointValue(to);
            const unit = bpPointNumber(alpha, 0);
            return freeze({ x: one.x + (other.x - one.x) * unit, y: one.y + (other.y - one.y) * unit });
        },
        distance: (from, to) => {
            const one = bpPointValue(from);
            const other = bpPointValue(to);
            return Math.hypot(other.x - one.x, other.y - one.y);
        },
        offset: (value, dx, dy) => {
            const point = bpPointValue(value);
            return freeze({ x: point.x + bpPointNumber(dx, 0), y: point.y + bpPointNumber(dy, 0) });
        },
        region: (x, y, width, height) => bpRegionBox(x, y, width, height),
        box: (a, b) => {
            const one = bpPointValue(a);
            const other = bpPointValue(b);
            return bpRegionBox(Math.min(one.x, other.x), Math.min(one.y, other.y), Math.abs(other.x - one.x),
                Math.abs(other.y - one.y));
        },
        ofRegion: (value) => bpRegionValue(value),
        center: (value) => {
            const area = bpRegionValue(value);
            return freeze({ x: area.x + area.width / 2, y: area.y + area.height / 2 });
        },
        contains: (value, at) => {
            const area = bpRegionValue(value);
            const point = bpPointValue(at);
            return point.x >= area.x && point.x <= area.x + area.width && point.y >= area.y
                && point.y <= area.y + area.height;
        },
        expand: (value, by) => {
            const area = bpRegionValue(value);
            const grew = bpPointNumber(by, 0);
            return bpRegionBox(area.x - grew, area.y - grew, area.width + grew * 2, area.height + grew * 2);
        },
        random: (value) => {
            const area = bpRegionValue(value);
            return freeze({ x: area.x + Math.random() * area.width, y: area.y + Math.random() * area.height });
        },
        intersect: (a, b) => {
            const one = bpRegionValue(a);
            const other = bpRegionValue(b);
            const left = Math.max(one.x, other.x);
            const top = Math.max(one.y, other.y);
            const right = Math.min(one.x + one.width, other.x + other.width);
            const bottom = Math.min(one.y + one.height, other.y + other.height);
            const overlaps = right > left && bottom > top;
            return freeze({ region: overlaps
                    ? freeze({ x: left, y: top, width: right - left, height: bottom - top })
                    : freeze({ x: left, y: top, width: 0, height: 0 }),
                overlaps });
        },
    });
)js",
    R"js(    bpExtra.flow = freeze({
        fail: (message) => {
            const text = bpTextOf(message);
            throw new Error(text === "" ? "The logic failed" : text);
        },
        nextFrame: async (path) => {
            if (bpStopped(path)) {
                return;
            }
            await globalThis.sleep(16);
        },
        waitUntil: async (path, test, interval, timeout) => {
            const gap = Math.max(1, Math.round(Number(interval) || 0) || 100);
            const limit = Math.max(0, Math.round(Number(timeout) || 0));
            const started = now();
            for (;;) {
                if (bpStopped(path)) {
                    return false;
                }
                if (test()) {
                    return false;
                }
                if (limit > 0 && now() - started >= limit) {
                    return true;
                }
                const left = limit > 0 ? started + limit - now() : gap;
                await globalThis.sleep(limit > 0 ? Math.max(1, Math.round(Math.min(gap, left))) : gap);
            }
        },
    });
)js",
    R"js(    const bpMathNumber = (value) => {
        const number = Number(value);
        return Number.isFinite(number) ? number : 0;
    };
    const bpMathAngle = Math.PI / 180;
    const bpMathRange = (low, high) => {
        const from = bpMathNumber(low);
        const to = bpMathNumber(high);
        return from <= to ? [from, to] : [to, from];
    };
    bpExtra.math = freeze({
        add: (...values) => values.reduce((total, value) => total + bpMathNumber(value), 0),
        subtract: (left, right) => bpMathNumber(left) - bpMathNumber(right),
        multiply: (...values) => values.reduce((total, value) => total * bpMathNumber(value), 1),
        divide: (left, right, integers) => {
            const dividend = bpMathNumber(left);
            const divisor = bpMathNumber(right);
            if (divisor === 0) {
                return 0;
            }
            return integers === true ? Math.trunc(dividend / divisor) : dividend / divisor;
        },
        trunc: (value) => Math.trunc(bpMathNumber(value)),
        round: (value) => Math.round(bpMathNumber(value)),
        floor: (value) => Math.floor(bpMathNumber(value)),
        ceil: (value) => Math.ceil(bpMathNumber(value)),
        clamp: (value, low, high) => {
            const number = bpMathNumber(value);
            const min = bpMathNumber(low);
            const max = bpMathNumber(high);
            return number < min ? min : (number < max ? number : max);
        },
        lerp: (from, to, alpha) =>
            bpMathNumber(from) + (bpMathNumber(to) - bpMathNumber(from)) * bpMathNumber(alpha),
        mapRange: (value, inMin, inMax, outMin, outMax, clamped) => {
            const first = bpMathNumber(inMin);
            const last = bpMathNumber(inMax);
            let ratio = last === first ? 0 : (bpMathNumber(value) - first) / (last - first);
            if (clamped === true) {
                ratio = ratio < 0 ? 0 : (ratio > 1 ? 1 : ratio);
            }
            return bpMathNumber(outMin) + (bpMathNumber(outMax) - bpMathNumber(outMin)) * ratio;
        },
        sign: (value) => {
            const number = bpMathNumber(value);
            return number > 0 ? 1 : (number < 0 ? -1 : 0);
        },
        abs: (value) => Math.abs(bpMathNumber(value)),
        min: (...values) => Math.min(...values.map(bpMathNumber)),
        max: (...values) => Math.max(...values.map(bpMathNumber)),
        power: (base, exponent) => Math.pow(bpMathNumber(base), bpMathNumber(exponent)),
        sqrt: (value) => Math.sqrt(bpMathNumber(value)),
        sin: (degrees) => Math.sin(bpMathNumber(degrees) * bpMathAngle),
        cos: (degrees) => Math.cos(bpMathNumber(degrees) * bpMathAngle),
        tan: (degrees) => Math.tan(bpMathNumber(degrees) * bpMathAngle),
        asin: (value) => {
            const number = bpMathNumber(value);
            return Math.asin(number < -1 ? -1 : (number > 1 ? 1 : number)) / bpMathAngle;
        },
        acos: (value) => {
            const number = bpMathNumber(value);
            return Math.acos(number < -1 ? -1 : (number > 1 ? 1 : number)) / bpMathAngle;
        },
        atan: (value) => Math.atan(bpMathNumber(value)) / bpMathAngle,
        atan2: (y, x) => Math.atan2(bpMathNumber(y), bpMathNumber(x)) / bpMathAngle,
        exp: (value) => Math.exp(bpMathNumber(value)),
        log: (value) => Math.log(bpMathNumber(value)),
        logBase: (value, base) => {
            const bottom = bpMathNumber(base);
            if (bottom <= 0 || bottom === 1) {
                return 0;
            }
            return Math.log(bpMathNumber(value)) / Math.log(bottom);
        },
        wrap: (value, low, high, integers) => {
            const first = bpMathNumber(low);
            const last = bpMathNumber(high);
            if (!(last > first)) {
                return first;
            }
            const span = last - first + (integers === true ? 1 : 0);
            const offset = (((bpMathNumber(value) - first) % span) + span) % span;
            return first + (integers === true ? Math.floor(offset) : offset);
        },
        fraction: (value) => {
            const number = bpMathNumber(value);
            return number - Math.floor(number);
        },
        snap: (value, grid) => {
            const size = bpMathNumber(grid);
            return size === 0 ? bpMathNumber(value) : Math.round(bpMathNumber(value) / size) * size;
        },
        interpTo: (current, target, deltaTime, speed) => {
            const now = bpMathNumber(current);
            const goal = bpMathNumber(target);
            const rate = bpMathNumber(speed);
            const difference = goal - now;
            if (rate <= 0) {
                return goal;
            }
            if (difference * difference < 1e-8) {
                return goal;
            }
            const step = Math.min(1, Math.max(0, bpMathNumber(deltaTime) * rate));
            return now + difference * step;
        },
        ease: (a, b, alpha, curve) => {
            const from = bpMathNumber(a);
            const to = bpMathNumber(b);
            const unit = Math.min(1, Math.max(0, bpMathNumber(alpha)));
            const shaped = (at) => {
                switch (curve) {
                case "sineIn":
                    return 1 - Math.cos((at * Math.PI) / 2);
                case "sineOut":
                    return Math.sin((at * Math.PI) / 2);
                case "sineInOut":
                    return -(Math.cos(Math.PI * at) - 1) / 2;
                case "easeIn":
                    return at * at * at;
                case "easeOut":
                    return 1 - Math.pow(1 - at, 3);
                case "easeInOut":
                    return at < 0.5 ? 4 * at * at * at : 1 - Math.pow(-2 * at + 2, 3) / 2;
                default:
                    return at;
                }
            };
            return from + (to - from) * shaped(unit);
        },
        square: (value) => {
            const number = bpMathNumber(value);
            return number * number;
        },
        degToRad: (degrees) => bpMathNumber(degrees) * bpMathAngle,
        radToDeg: (radians) => bpMathNumber(radians) / bpMathAngle,
        modulo: (left, right) => {
            const divisor = bpMathNumber(right);
            return divisor === 0 ? 0 : bpMathNumber(left) % divisor;
        },
        intDivide: (left, right) => {
            const divisor = bpMathNumber(right);
            return divisor === 0 ? 0 : Math.trunc(bpMathNumber(left) / divisor);
        },
        bitAnd: (left, right) => bpMathNumber(left) & bpMathNumber(right),
        bitOr: (left, right) => bpMathNumber(left) | bpMathNumber(right),
        bitXor: (left, right) => bpMathNumber(left) ^ bpMathNumber(right),
        bitNot: (value) => ~bpMathNumber(value),
        shiftLeft: (value, shift) => bpMathNumber(value) << bpMathNumber(shift),
        shiftRight: (value, shift) => bpMathNumber(value) >> bpMathNumber(shift),
        randomInt: (low, high) => {
            const [from, to] = bpMathRange(low, high);
            const first = Math.ceil(from);
            const last = Math.floor(to);
            return first + Math.floor(Math.random() * (last - first + 1));
        },
        randomFloat: (low, high) => {
            const [from, to] = bpMathRange(low, high);
            return from + Math.random() * (to - from);
        },
        randomBool: () => Math.random() < 0.5,
    });
)js",
    R"js(    const bpTimelineValue = (track, at) => {
        const keys = Array.isArray(track.keys) ? track.keys : [];
        if (keys.length === 0) {
            return track.kind === "point" ? freeze({ x: 0.5, y: 0.5 }) : 0;
        }
        const first = keys[0];
        const last = keys[keys.length - 1];
        if (at <= Number(first.t)) {
            return track.kind === "point" ? bpTimelinePoint(first.v) : Number(first.v) || 0;
        }
        if (at >= Number(last.t)) {
            return track.kind === "point" ? bpTimelinePoint(last.v) : Number(last.v) || 0;
        }
        let index = 1;
        while (index < keys.length && Number(keys[index].t) <= at) {
            index += 1;
        }
        const right = keys[index];
        const left = keys[index - 1];
        const span = Number(right.t) - Number(left.t);
        let unit = span > 0 ? (at - Number(left.t)) / span : 1;
        if (left.interp === "constant") {
            unit = 0;
        } else if (left.interp === "cubic") {
            unit = unit * unit * (3 - 2 * unit);
        }
        if (track.kind === "point") {
            const from = bpTimelinePoint(left.v);
            const to = bpTimelinePoint(right.v);
            return freeze({ x: from.x + (to.x - from.x) * unit, y: from.y + (to.y - from.y) * unit });
        }
        const from = Number(left.v) || 0;
        const to = Number(right.v) || 0;
        return from + (to - from) * unit;
    };
    const bpTimeline = (spec, start) => {
        const asked = spec !== null && typeof spec === "object" ? spec : {};
        const tracks = Array.isArray(asked.tracks) ? asked.tracks : [];
        const looping = asked.loop === true;
        const state = { time: 0, forward: true, playing: false, generation: 0, last: 0 };
        const lengthOf = () => {
            const value = Number(asked.length);
            return Number.isFinite(value) && value > 0 ? value : 1;
        };
        const report = (pin, at) => {
            const values = { time: at, direction: state.forward ? "forward" : "backward" };
            for (const track of tracks) {
                if (track.kind !== "event") {
                    values["track." + track.id] = bpTimelineValue(track, at);
                }
            }
            start(pin, values);
        };
        const fireAt = (at) => {
            for (const track of tracks) {
                if (track.kind !== "event" || !Array.isArray(track.keys)) {
                    continue;
                }
                for (const key of track.keys) {
                    if (Math.abs(Number(key.t) - at) <= 1e-9) {
                        report("track." + track.id, at);
                    }
                }
            }
        };
        const fireBetween = (from, to) => {
            for (const track of tracks) {
                if (track.kind !== "event" || !Array.isArray(track.keys)) {
                    continue;
                }
                for (const key of track.keys) {
                    const at = Number(key.t);
                    if (state.forward ? at > from && at <= to : at < from && at >= to) {
                        report("track." + track.id, at);
                    }
                }
            }
        };
        const finish = () => {
            state.playing = false;
            state.generation += 1;
            report("finished", state.time);
        };
        const update = (at) => {
            state.time = at;
            report("update", at);
        };
        const advance = (seconds) => {
            if (!(seconds > 0)) {
                return;
            }
            const end = lengthOf();
            let left = seconds;
            let at = state.time;
            let guard = 0;
            while (guard < 10000) {
                guard += 1;
                const room = state.forward ? end - at : at;
                if (left < room) {
                    fireBetween(at, state.forward ? at + left : at - left);
                    if (!state.playing) {
                        return;
                    }
                    update(state.forward ? at + left : at - left);
                    return;
                }
                fireBetween(at, state.forward ? end : 0);
                if (!state.playing) {
                    return;
                }
                left -= room;
                at = state.forward ? 0 : end;
                if (left <= 0) {
                    if (!looping) {
                        state.time = state.forward ? end : 0;
                        finish();
                    } else {
                        fireAt(at);
                        if (state.playing) {
                            update(at);
                        }
                    }
                    return;
                }
                if (!looping) {
                    state.time = state.forward ? end : 0;
                    finish();
                    return;
                }
                fireAt(at);
                if (!state.playing) {
                    return;
                }
            }
        };
        const begin = () => {
            state.last = now();
            if (state.playing) {
                return;
            }
            state.playing = true;
            state.generation += 1;
            const token = state.generation;
            const run = async () => {
                while (state.playing && state.generation === token) {
                    await globalThis.sleep(16);
                    if (state.generation !== token || !state.playing) {
                        return;
                    }
                    const stamp = now();
                    const delta = stamp > state.last ? stamp - state.last : 0;
                    state.last = stamp;
                    advance(delta / 1000);
                }
            };
            run().catch((error) => {
                globalThis.log.warn("the timeline stopped: " + String(error));
            });
        };
        return freeze({
            play: (fromStart) => {
                state.forward = true;
                if (fromStart) {
                    state.time = 0;
                    const mark = state.generation;
                    fireAt(0);
                    if (state.generation !== mark) {
                        return;
                    }
                }
                begin();
            },
            reverse: (fromEnd) => {
                state.forward = false;
                if (fromEnd) {
                    state.time = lengthOf();
                    const mark = state.generation;
                    fireAt(state.time);
                    if (state.generation !== mark) {
                        return;
                    }
                }
                begin();
            },
            stop: () => {
                state.playing = false;
                state.generation += 1;
            },
            seek: (at) => {
                const value = Number(at);
                const end = lengthOf();
                state.time = Number.isFinite(value) ? Math.min(Math.max(value, 0), end) : 0;
            },
        });
    };
    const bpCaller = (x) => {
        const settle = x === null || x === undefined ? undefined : x.settle;
        return typeof settle === "function"
            ? { f: null, parent: null, stop: false, loop: null, broken: false, resume: settle }
            : undefined;
    };
    const bpEvent = (handler, label) => {
        const live = new Map();
        let listener = null;
        const begin = (extra) => {
            const before = live.size;
            launch(listener, extra);
            if (live.size === before) {
                extra.settle();
            }
        };
        listener = makeListener(async (x) => {
            const mark = {};
            live.set(mark, x.settle);
            try {
                await handler(x);
            } finally {
                live.delete(mark);
                x.settle();
            }
        }, { again: "parallel" }, typeof label === "string" ? label : "blueprint");
        const start = (args) => new Promise((resolve) => {
            const extra = freeze({ args: Array.isArray(args) ? args : [], settle: resolve });
            if (!listener.active) {
                resolve();
            } else {
                begin(extra);
            }
        });
        const delegate = (...args) => start(args);
        defineProperty(delegate, "start", { value: start, configurable: true });
        return freeze(delegate);
    };
    const bpDispatcher = () => {
        const binds = new Set();
        return freeze({
            emit: async (args) => {
                for (const each of [...binds]) {
                    await bpExtra.delegates.invoke(each, args);
                }
            },
            bind: (delegate) => {
                if (bpExtra.delegates.callable(delegate) !== undefined) {
                    binds.add(delegate);
                }
            },
            unbind: (delegate) => {
                binds.delete(delegate);
            },
            unbindAll: () => {
                binds.clear();
            },
        });
    };
    const bpTask = (handler) => {
        Promise.resolve().then(() => handler(undefined));
    };
    const bpInterfaceTargets = new WeakMap();
    const bpRegisterInterface = (control, iface, functions) => {
        if (control === null || control === undefined || typeof control !== "object") {
            return;
        }
        if (typeof iface !== "string" || iface === "" || functions === null || typeof functions !== "object") {
            return;
        }
        let table = bpInterfaceTargets.get(control);
        if (table === undefined) {
            table = new Map();
            bpInterfaceTargets.set(control, table);
        }
        let entries = table.get(iface);
        if (entries === undefined) {
            entries = Object.create(null);
            table.set(iface, entries);
        }
        for (const [name, handler] of Object.entries(functions)) {
            if (typeof handler === "function") {
                entries[name] = handler;
            }
        }
    };
    const bpInterfaceCall = async (control, iface, name, args) => {
        if (control === null || control === undefined || typeof control !== "object") {
            return null;
        }
        const table = bpInterfaceTargets.get(control);
        if (table === undefined) {
            return null;
        }
        const entries = table.get(String(iface));
        if (entries === undefined) {
            return null;
        }
        const handler = entries[String(name)];
        if (typeof handler !== "function") {
            return null;
        }
        return await handler(...(Array.isArray(args) ? args : []));
    };
    const bpImplementsInterface = (control, iface) => {
        if (control === null || control === undefined || typeof control !== "object") {
            return false;
        }
        const table = bpInterfaceTargets.get(control);
        return table !== undefined && table.has(String(iface));
    };
)js",
    R"js(    const bpEventArgs = (names, handler) => (...args) => {
        const made = Object.create(null);
        for (let at = 0; at < names.length; at += 1) {
            made[names[at]] = args[at];
        }
        return handler(made);
    };
    const bpDispatcherHandlers = (inner) => {
        const handlers = new Map();
        const drop = (handler) => {
            const wrapped = handlers.get(handler);
            if (wrapped === undefined) {
                return;
            }
            handlers.delete(handler);
            inner.unbind(wrapped);
        };
        return {
            on: (handler) => {
                const callable = bpExtra.delegates.callable(handler);
                if (callable === undefined) {
                    throw new TypeError("GS-API-008 the handler must be a function");
                }
                const previous = handlers.get(handler);
                if (previous !== undefined && previous !== callable) {
                    inner.unbind(previous);
                }
                handlers.set(handler, callable);
                inner.bind(callable);
                const dispose = () => drop(handler);
                own(dispose);
                return disposable(dispose);
            },
            off: (handler) => {
                drop(handler);
            },
            emit: (...args) => inner.emit(args),
        };
    };
    const bpCreateDispatcher = () => freeze(bpDispatcherHandlers(bpDispatcher()));
    const bpPublicDispatcher = (inner) => {
        const handlers = bpDispatcherHandlers(inner);
        const fired = (...args) => {
            inner.emit(args);
        };
        defineProperty(fired, "emit", { value: handlers.emit });
        defineProperty(fired, "on", { value: handlers.on });
        defineProperty(fired, "off", { value: handlers.off });
        return freeze(fired);
    };
    bpExtra.eventArgs = bpEventArgs;
    bpExtra.publicDispatcher = bpPublicDispatcher;
)js",
    R"js(    const bpProgress = (text) => {
        appCall("taskProgress", String(text));
    };
    const bpPublicEvent = (event, label) => {
        const listeners = new Set();
        const run = (args) => {
            const list = Array.isArray(args) ? args : [];
            for (const each of [...listeners]) {
                react(each, freeze({ value: list[0] }));
            }
            return event.start(list);
        };
        const fired = (...args) => run(args);
        defineProperty(fired, "start", {
            value: (args) => run(args),
        });
        defineProperty(fired, "emit", {
            value: (value) => run([value]),
        });
        defineProperty(fired, "on", {
            value: (handler, options) => {
                const scope = scopeOf(options, "task");
                const listener = makeListener(handler, options, typeof label === "string" ? label : "blueprint");
                listeners.add(listener);
                const dispose = () => {
                    if (!listener.active) {
                        return;
                    }
                    listener.active = false;
                    listeners.delete(listener);
                    stopAll(listener);
                };
                ownAs(dispose, scope);
                return disposable(dispose);
            },
        });
        return freeze(fired);
    };
    defineProperty(globalThis, "__bp", {
        ...replaceable,
        value: freeze({
            ...bpExtra,
            frame: bpFrame,
            child: bpChild,
            path: bpPath,
            stopped: bpStopped,
            blame: bpBlame,
            step: bpStep,
            wait: bpWait,
            stop: bpStop,
            break: bpBreak,
            done: bpDone,
            out: bpOut,
            raw: bpRaw,
            subscribe: bpSubscribe,
            pure: bpPure,
            memo: () => new Map(),
            sequence: bpSequence,
            convert: bpConvert,
            callable: bpCallable,
            default: bpDefault,
            textOf: bpTextOf,
            doOnce: bpDoOnce,
            resetOnce: bpResetOnce,
            doN: bpDoN,
            resetDoN: bpResetDoN,
            flipFlop: bpFlipFlop,
            gate: bpGate,
            multiGate: bpMultiGate,
            event: bpEvent,
            publicEvent: bpPublicEvent,
            caller: bpCaller,
            dispatcher: bpDispatcher,
            task: bpTask,
            timeline: bpTimeline,
            registerInterface: bpRegisterInterface,
            interfaceCall: bpInterfaceCall,
            implementsInterface: bpImplementsInterface,
            inst: bpInst,
            turn: bpTurn,
            delay: bpDelay,
            progress: bpProgress,
        }),
    });

    const drawings = new Map();
    const drawn = (id, durationMs) => {
        if (drawings.size >= 64) {
)js",
    R"js(            throw new RangeError("GS-API-010 at most 64 drawings at a time; dispose the ones you no longer need");
        }
        let timer = 0;
        const dispose = () => {
            if (!drawings.has(id)) {
                return;
            }
            drawings.delete(id);
            if (timer !== 0) {
                const running = timer;
                timer = 0;
                host.cancel(running);
            }
            host.erase(id);
        };
        drawings.set(id, dispose);
        own(dispose);
        if (durationMs > 0) {
            timer = host.spawn(async () => {
                await host.sleep(durationMs);
                timer = 0;
                dispose();
            }, "drawing", {});
        }
        return disposable(dispose);
    };

    const mcpHandlers = new Map();
    const mcpCalls = new Map();
    const mcpAnswer = (call, ok, value) => {
        let text;
        try {
            text = JSON.stringify(ok ? { call, ok: true, value: value === undefined ? null : value }
                : { call, ok: false, error: String(value) });
        } catch {
            text = JSON.stringify({ call, ok: false, error: "GS-API-074 the result of the tool is not a JSON value" });
        }
        try {
            host.call("mcp.result", text);
        } catch (error) {
            Promise.reject(error);
        }
    };
    serviceEvents.set("mcp", (id, value) => {
        const call = String(id);
        const asked = value !== null && typeof value === "object" ? value : {};
        if (asked.cancel === true) {
            const running = mcpCalls.get(call);
            if (running !== undefined) {
                mcpCalls.delete(call);
                host.cancel(running);
            }
            return;
        }
        const handler = mcpHandlers.get(asked.tool);
        if (handler === undefined) {
            mcpAnswer(call, false, "GS-API-074 the tool " + String(asked.tool) + " is not offered any more");
            return;
        }
        const input = asked.arguments !== null && typeof asked.arguments === "object" ? asked.arguments : {};
        const running = host.spawn(async (event) => {
            try {
                const result = await handler(input, event);
                if (mcpCalls.delete(call)) {
                    mcpAnswer(call, true, result);
                }
            } catch (error) {
                if (mcpCalls.delete(call)) {
                    mcpAnswer(call, false, error?.message ?? error);
                }
            }
        }, "mcp." + asked.tool, {});
        if (running === 0) {
            mcpAnswer(call, false, "GS-API-074 the tool could not start");
            return;
        }
        mcpCalls.set(call, running);
    });
    library["mcp.tool"] = function tool(name, spec, handler) {
        if (typeof name !== "string" || !/^[a-z][a-z0-9_]{0,31}$/.test(name)) {
            throw new TypeError("GS-API-074 the tool name must be a lowercase letter, then up to 31 lowercase letters, "
                + "digits and underscores");
        }
        if (spec === null || typeof spec !== "object" || typeof spec.description !== "string"
            || spec.description.trim() === "") {
            throw new TypeError("GS-API-074 the tool needs a description");
        }
        if (typeof handler !== "function") {
            throw new TypeError("GS-API-008 the handler must be a function");
        }
        const input = spec.input === undefined ? { type: "object" } : spec.input;
        if (input === null || typeof input !== "object" || Array.isArray(input)) {
            throw new TypeError("GS-API-074 the input schema must be an object");
        }
        host.call("mcp.register", JSON.stringify({ name, description: spec.description, input }));
        mcpHandlers.set(name, handler);
        let active = true;
        const dispose = () => {
            if (!active) {
                return;
            }
            active = false;
            if (mcpHandlers.get(name) !== handler) {
                return;
            }
            mcpHandlers.delete(name);
            try {
                host.call("mcp.unregister", JSON.stringify({ name }));
            } catch (error) {
                Promise.reject(error);
            }
        };
        ownScript(dispose);
        return disposable(dispose);
    };
    const uiEventTypes = ["click", "change", "submit", "select", "open", "close"];
    const uiSend = (service, message) => {
        let json;
        try {
            json = JSON.stringify(message);
        } catch {
            throw new TypeError("GS-API-075 what a panel shows must be plain data that JSON can hold");
        }
        return host.call(service, json);
    };
    const uiListen = (key, type, handler, options, label, types) => {
        if (!types.includes(type)) {
            throw new RangeError("GS-API-017 the event must be one of " + types.join(", "));
        }
        return listen("ui", key + ":" + type, handler, options, label);
    };
    serviceEvents.set("ui", (id, value) => {
        if (value === null || typeof value !== "object" || typeof value.type !== "string") {
            return;
        }
        const event = { id: typeof value.id === "string" ? value.id : "",
            value: value.value === undefined ? null : value.value };
        if (value.target !== null && typeof value.target === "object") {
            event.target = freeze({ kind: String(value.target.kind ?? ""), id: String(value.target.id ?? ""),
                name: String(value.target.name ?? "") });
        }
        const key = value.type === "click" && event.id === "" ? "toolbar:" + id : id;
        reactAll("ui:" + key + ":" + value.type, event);
    });
    const uiPanels = new Map();
    library["ui.panel"] = (name) => {
        const panel = nameOf(name);
        if (!uiPanels.has(panel)) {
            const made = {
                render(tree) {
                    if (tree === undefined) {
                        throw new TypeError("GS-API-075 render() needs a tree; pass null to empty the panel");
                    }
                    uiSend("ui.render", { panel, tree });
                },
                on(type, handler, options) {
                    return uiListen(panel, type, handler, options, "ui.panel(" + panel + ").on", uiEventTypes);
                },
                close() {
                    uiSend("ui.close", { panel });
                },
            };
            defineProperty(made, Symbol.toStringTag, { value: "UiPanel" });
            uiPanels.set(panel, freeze(made));
        }
        return uiPanels.get(panel);
    };
    const uiMenu = function menu(items) {
        if (!Array.isArray(items)) {
            throw new TypeError("GS-API-075 the menu items must be a list");
        }
        uiSend("ui.menu", { items });
    };
    defineProperty(uiMenu, "on", {
        value: function on(type, handler, options) {
            return uiListen("menu", type, handler, options, "ui.menu.on", ["select"]);
        },
    });
    library["ui.menu"] = uiMenu;
    const uiStatuses = new Map();
    library["ui.status"] = (name) => {
        const widget = nameOf(name);
        if (!uiStatuses.has(widget)) {
            const made = {
                render(tree) {
                    if (tree === undefined) {
                        throw new TypeError("GS-API-075 render() needs a tree; pass null to take the widget away");
                    }
                    uiSend("ui.status", { name: widget, tree });
                },
            };
            defineProperty(made, Symbol.toStringTag, { value: "UiStatus" });
            uiStatuses.set(widget, freeze(made));
        }
        return uiStatuses.get(widget);
    };
    const uiToolbars = new Map();
    library["ui.toolbar"] = (name) => {
        const button = nameOf(name);
        if (!uiToolbars.has(button)) {
            const made = {
                set(state) {
                    if (state === undefined) {
                        throw new TypeError("GS-API-075 set() needs what the button shows; pass null to show what "
                            + "the manifest declares");
                    }
                    uiSend("ui.toolbar", { name: button, state });
                },
                on(type, handler, options) {
                    return uiListen("toolbar:" + button, type, handler, options, "ui.toolbar(" + button + ").on",
                        ["click"]);
                },
            };
            defineProperty(made, Symbol.toStringTag, { value: "UiToolbar" });
            uiToolbars.set(button, freeze(made));
        }
        return uiToolbars.get(button);
    };
    const uiNamedMenu = (service, tag, label) => {
        const made = new Map();
        return (name) => {
            const menu = nameOf(name);
            if (!made.has(menu)) {
                const group = {
                    set(items) {
                        if (items !== null && !Array.isArray(items)) {
                            throw new TypeError("GS-API-075 the menu items must be a list, or null to take them away");
                        }
                        uiSend(service, { name: menu, items });
                    },
                    on(type, handler, options) {
                        return uiListen(menu, type, handler, options, label + "(" + menu + ").on", ["choose"]);
                    },
                };
                defineProperty(group, Symbol.toStringTag, { value: tag });
                made.set(menu, freeze(group));
            }
            return made.get(menu);
        };
    };
    library["ui.contextMenu"] = uiNamedMenu("ui.contextMenu", "UiContextMenu", "ui.contextMenu");
    library["ui.tray"] = uiNamedMenu("ui.tray", "UiTray", "ui.tray");
    const aiPicture = (picture) => {
        if (picture === undefined || picture === false) {
            return { picture: false, region: null };
        }
        if (picture === true) {
            return { picture: true, region: null };
        }
        if (typeof picture === "string") {
            const named = globalThis.res.region(picture);
            return { picture: true, region: { x: named.x, y: named.y, width: named.width, height: named.height } };
        }
        if (picture === null || typeof picture !== "object") {
            throw new TypeError("GS-API-011 picture must be true, false, a region or the name of a region");
        }
        const region = { x: ratioOf(picture.x, "x"), y: ratioOf(picture.y, "y"), width: ratioOf(picture.width, "width"),
            height: ratioOf(picture.height, "height") };
        if (region.x + region.width > 1 + 1e-9 || region.y + region.height > 1 + 1e-9) {
            throw new RangeError("GS-API-002 the region must be an object inside the picture");
        }
        return { picture: true, region };
    };
    library["ai.ask"] = (question, options) => {
        if (typeof question !== "string" || question.trim() === "" || question.length > 4000) {
            throw new TypeError("GS-API-011 the question must be text of 1 to 4000 characters that are not all spaces");
        }
        if (options !== undefined && (options === null || typeof options !== "object")) {
            throw new TypeError("GS-API-011 the options must be an object");
        }
        const timeoutMs = options?.timeoutMs === undefined ? 60000 : options.timeoutMs;
        if (!(typeof timeoutMs === "number" && timeoutMs >= 1000 && timeoutMs <= 120000)) {
            throw new RangeError("GS-API-003 timeoutMs must be from 1000 to 120000 milliseconds");
        }
        const { picture, region } = aiPicture(options?.picture);
        return host.request("ai.ask", JSON.stringify({ question, picture, region, timeoutMs }))
            .then((answer) => (typeof answer === "string" ? answer : null));
    };
    library["hints.reveal"] = (on) => appCall("hints", { reveal: Boolean(on) });

    return freeze({
        task: (extra) => freeze({ ...extra, signal: new AbortSignal(secret) }),
        abort: (signal) => fire(signal, cancelled()),
        cancelled,
        dispatch,
        ended,
        releasing,
        released,
        drawn,
        action: actionOf,
        library: freeze(library),
        mount: mountComponents,
        startTask: async (context) => {
            await new context.taskClass().run(freeze({ signal: context.signal }));
        },
        startConvert: convertRun,
        release: (id) => {
            const binding = bindings.get(id);
            if (binding !== undefined) {
                unbind(binding, false);
            }
        },
    });
});
)js",
});

[[nodiscard]] inline const std::string& prelude()
{
    static const std::string joined = [] {
        std::string text;
        for (const std::string_view part : kPreludeParts) {
            text += part;
        }
        return text;
    }();
    return joined;
}

}
