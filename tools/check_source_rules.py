#!/usr/bin/env python3
"""Static source rules that code review alone does not hold (ADR-0037 R5, R9).

R5          Product code never runs or parses human-readable tool output such as dumpsys or
            "wm size"; device state comes from server messages or getprop keys.
R9          Product code never synchronizes with fixed delays: no sleeps, no single-shot timers
            with a delay, no postDelayed. A timer that re-checks state on its own interval counts
            too: setInterval on a timer that is not single-shot (so it repeats) and a QML Timer with
            repeat: true are polls unless the repeat is the behaviour itself. Where a delay or a
            repeat is the behaviour itself (a debounce, a tooltip, a clock), the line or the Timer
            block carries "source-rule-allow R9: <reason>". The reason must say why the wait is the
            behaviour, at least 10 characters of it.

R5 and R9 cover product code only (src/** plus android/*/src/main/**): tests and tools may sleep.
An allow marker exempts its rule on its line (QML: inside its Timer block) and nothing else: the
rest of the line is still checked by every other rule.
SCREENSHOT  Nothing captures the screen with CopyFromScreen: it grabs whatever window is on top,
            private content included.
I18N        Every user-facing string has its translation (PLAN 4.13): no entry of a .ts file under
            src/ is left unfinished, and the source strings handed to qsTr, tr, translate and the
            NOOP markers are English (UI-012): Chinese lives only in the .ts file.
TOKENS      The design system's components take colors, durations and sizes from the theme
            (UI-001): no color literal, derived color or bare number for them in src/ui/controls.
TEXTFORMAT  Every QML Text and Label under src/ declares its textFormat: the default AutoText
            renders strings that look like HTML as rich text, which loads images from any URL,
            and extension manifests put untrusted text on screen (ADR-0066).
DELETE      QML and JavaScript under src/ never delete a property. After 255 deletes and re-adds
            Qt 6.10 rebuilds an object's shape and writes the next re-added property into a slot
            the new shape does not have (ADR-0139): a table whose keys come and go is a Map, and
            a copy without some fields is built without them.
TYPE        QML under src/ takes a whole font from a Theme.type style: a font.pixelSize or
            font.weight written on its own drops the style's weight and optical-size axes, and Qt
            then matches a named instance instead (600 draws Bold, 500 draws Regular).
POPUP       QML under src/ never gives a popup Qt's press- or release-outside close: in Qt 6.12.1
            a popup that sees a press without closing leaves the overlay swallowing the next right
            press. PopupFollower.pressOutside closes it instead (ADR-0165), and every T.Popup,
            T.Menu, T.Dialog, T.Drawer and T.ToolTip states its own closePolicy so the template's
            default outside close never applies unseen.

Usage: check_source_rules.py [--root DIR] | --self-test
"""

from __future__ import annotations

import argparse
import os
import re
import sys
from dataclasses import dataclass
from pathlib import Path

ALLOW = re.compile(r"source-rule-allow\s+(?P<rule>[A-Z0-9]+)\s*:\s*(?P<reason>\S.*)?")
MIN_REASON = 10
STRING_LITERAL = re.compile(r'"(?:[^"\\\n]|\\.)*"')
SCRIPT_STRING = re.compile(r'"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\'|`(?:[^`\\\n]|\\.)*`')
LINE_COMMENT = re.compile(r"//.*$")

PRODUCT_GLOBS = (
    "src/**/*.h",
    "src/**/*.cpp",
    "src/**/*.qml",
    "android/*/src/main/**/*.java",
    "android/*/src/main/**/*.kt",
)
EVERYWHERE_SKIP = ("legacy/", "build/", "third_party/", "deps/", "third_party_ref/", "scrcpy-3.3.4/",
                   "QineTouch-main/", ".git/", "docs/", "android/.gradle/")
EVERYWHERE_SUFFIXES = {".h", ".cpp", ".java", ".kt", ".py", ".ps1", ".psm1", ".cs", ".qml", ".js"}


@dataclass(frozen=True)
class Rule:
    name: str
    pattern: re.Pattern[str]
    message: str
    strings_only: bool = False
    code_only: bool = False


R5_RULES = (
    Rule("R5", re.compile(r"\bdumpsys\b"), "runs dumpsys; use server messages or getprop", strings_only=True),
    Rule("R5", re.compile(r"\bwm\s+(size|density|overscan)\b"), "runs wm; use server messages", strings_only=True),
)

R9_RULES = (
    Rule("R9", re.compile(r"\bsleep_(for|until)\s*\("), "sleeps instead of waiting for an event"),
    Rule("R9", re.compile(r"(?<![\w.])Sleep\s*\("), "sleeps instead of waiting for an event"),
    Rule("R9", re.compile(r"\bQThread::(u|m)?sleep\s*\("), "sleeps instead of waiting for an event"),
    Rule("R9", re.compile(r"\bsingleShot\s*\(\s*(?!0\s*[,)])(?!std::chrono::\w+\s*[({]\s*0\s*[)}])"),
         "single-shot timer with a delay"),
    Rule("R9", re.compile(r"\bsetSingleShot\s*\(\s*true\s*\)"), "single-shot timer with a delay"),
    Rule("R9", re.compile(r"\b(Thread|SystemClock)\.sleep\s*\("), "sleeps instead of waiting for an event"),
    Rule("R9", re.compile(r"\bTimeUnit\.\w+\.sleep\s*\("), "sleeps instead of waiting for an event"),
    Rule("R9", re.compile(r"\bpostDelayed\s*\("), "posts with a fixed delay"),
    Rule("R9", re.compile(r"(?<![\w.])delay\s*\(\s*\d"), "coroutine delay used as a wait"),
)

POLL = re.compile(r"(?:(?P<timer>\w+(?:(?:->|\.)\w+)*)(?:->|\.))?setInterval\s*\(")
SINGLE_SHOT = re.compile(r"(?:(?P<timer>\w+(?:(?:->|\.)\w+)*)(?:->|\.))?setSingleShot\s*\(\s*true\s*\)")
QML_TIMER = re.compile(r"(?<![\w.])Timer\s*\{")
REPEAT_TRUE = re.compile(r"\brepeat\s*:\s*true\b")

I18N_RULES = (
    Rule("I18N", re.compile(r'type="unfinished"'), "untranslated text: fill in the translation"),
)

SOURCE_TEXT_GLOBS = ("src/**/*.h", "src/**/*.cpp", "src/**/*.qml")
CJK = "\u3000-\u303f\u3400-\u4dbf\u4e00-\u9fff\uf900-\ufaff\uff00-\uffef"
SOURCE_TEXT_RULES = (
    Rule("I18N",
         re.compile(r"\b(qsTr|tr|translate|QT_TR_NOOP|QT_TRANSLATE_NOOP|GS_TRANSLATE_NOOP)\s*\([^;)]*\"[^\"]*[" + CJK + r"]"),
         "source strings are English: put the Chinese in the .ts file"),
)

SCREENSHOT_RULES = (
    Rule("SCREENSHOT", re.compile(r"CopyFromScreen"), "use PrintWindow(PW_RENDERFULLCONTENT) on the own window"),
)

TOKEN_GLOBS = ("src/ui/controls/**/*.qml",)
BARE_NUMBER = r"\s*:\s*[1-9]\d*(?=\s*(?://.*)?$)"
TOKEN_RULES = (
    Rule("TOKENS", re.compile(r"#[0-9A-Fa-f]{3,8}\b"), "color literal: use a Theme.colors token", strings_only=True),
    Rule("TOKENS", re.compile(r"\bQt\.(rgba|hsla|hsva|lighter|darker|tint|color)\s*\("),
         "derived color: add a token to ColorTokens.qml"),
    Rule("TOKENS", re.compile(r"\b(duration|interval|delay|timeout)\s*:\s*\d"), "bare duration: use Theme.motion"),
    Rule("TOKENS", re.compile(r"\b(blur|spread|offset\.[xy])" + BARE_NUMBER), "bare shadow: use Theme.shadow"),
    Rule("TOKENS", re.compile(r"\bpixelSize\s*:\s*\d"), "bare font size: use Theme.type"),
    Rule("TOKENS", re.compile(r"\bradius" + BARE_NUMBER), "bare radius: use Theme.radius"),
    Rule("TOKENS", re.compile(r"\b(implicitWidth|implicitHeight|width|height)" + BARE_NUMBER),
         "bare size: use Theme.size"),
    Rule("TOKENS", re.compile(r"\b(spacing|\w*[pP]adding|\w*[mM]argins?)" + BARE_NUMBER), "bare spacing: use Theme.space"),
    Rule("TOKENS", re.compile(r"\bopacity\s*:\s*0?\.\d"), "bare opacity: use a Theme value"),
)


TEXT_ELEMENT = re.compile(r"(?<![\w.])(?:T\.)?(?:Text|Label)\s*\{")
TEXT_FORMAT = re.compile(r"\btextFormat\s*:")

SCRIPT_GLOBS = ("src/**/*.qml", "src/**/*.js", "src/**/*.mjs")
DELETE_RULES = (
    Rule("DELETE", re.compile(r"(?<![\w.$])delete\s+[A-Za-z_$(]"),
         "deletes a property: build the object without it, or keep the entries in a Map (ADR-0139)",
         code_only=True),
)

TYPE_SKIP = ("src/ui/theme/",)
TYPE_RULES = (
    Rule("TYPE", re.compile(r"(?<![\w.])font\.(pixelSize|pointSize|weight|bold|family|families|letterSpacing|italic"
                            r"|features|variableAxes|capitalization|wordSpacing)\s*:"),
         "a font part set on its own: take the whole font from a Theme.type style"),
)

POPUP_RULES = (
    Rule("POPUP", re.compile(r"\bCloseOn(Press|Release)Outside"),
         "Qt's outside close swallows a later right press in Qt 6.12.1: set PopupFollower.pressOutside (ADR-0165)",
         code_only=True),
)
POPUP_ELEMENT = re.compile(r"(?<![\w.])T\.(?:Popup|Menu|Dialog|Drawer|ToolTip)\s*\{")
CLOSE_POLICY = re.compile(r"(?<![\w.])closePolicy\s*:")


@dataclass(frozen=True)
class Violation:
    path: str
    line: int
    rule: str
    message: str

    def __str__(self) -> str:
        return f"{self.path}:{self.line}: [{self.rule}] {self.message}"


def reason_is_missing(reason: str | None) -> bool:
    return reason is None or len(reason.strip()) < MIN_REASON


def check_text(path: str, text: str, rules: tuple[Rule, ...]) -> list[Violation]:
    violations: list[Violation] = []
    for number, line in enumerate(text.splitlines(), start=1):
        allowed: set[str] = set()
        allow = ALLOW.search(line)
        if allow:
            if reason_is_missing(allow.group("reason")):
                violations.append(Violation(path, number, allow.group("rule"),
                                            f"allow marker without a reason of {MIN_REASON} characters"))
            allowed.add(allow.group("rule"))
        for rule in rules:
            if rule.name in allowed:
                continue
            if rule.strings_only:
                haystacks = STRING_LITERAL.findall(line)
            elif rule.code_only:
                haystacks = [LINE_COMMENT.sub("", SCRIPT_STRING.sub('""', line))]
            else:
                haystacks = [line]
            if any(rule.pattern.search(h) for h in haystacks):
                violations.append(Violation(path, number, rule.name, rule.message))
    return violations


def check_timer_polls(path: str, text: str) -> list[Violation]:
    violations: list[Violation] = []
    lines = text.splitlines()
    single_shot: dict[str, set[int]] = {}
    for number, line in enumerate(lines, start=1):
        for match in SINGLE_SHOT.finditer(line):
            single_shot.setdefault(match.group("timer"), set()).add(number)
    for number, line in enumerate(lines, start=1):
        if marker_is("R9", line):
            continue
        for match in POLL.finditer(line):
            timer = match.group("timer")
            if timer and any(abs(number - other) <= 3 for other in single_shot.get(timer, ())):
                continue
            violations.append(Violation(path, number, "R9",
                                        "setInterval on a repeating timer: wait for the signal instead"))
        timer = QML_TIMER.search(line)
        if timer is None:
            continue
        block, start = timer_block(lines, number - 1, timer)
        if REPEAT_TRUE.search(block) and not any(marker_is("R9", block_line) for block_line in block.splitlines()):
            violations.append(Violation(path, start, "R9", "a repeating Timer: wait for the signal instead"))
    return violations


def marker_is(rule: str, line: str) -> bool:
    allow = ALLOW.search(line)
    return allow is not None and allow.group("rule") == rule


def timer_block(lines: list[str], number: int, match: re.Match[str]) -> tuple[str, int]:
    depth = 0
    block = []
    for index in range(number, len(lines)):
        segment = lines[index][match.end() - 1:] if index == number else lines[index]
        block.append(segment)
        depth += segment.count("{") - segment.count("}")
        if depth <= 0:
            break
    return "\n".join(block), number + 1


def check_text_formats(path: str, text: str) -> list[Violation]:
    violations: list[Violation] = []
    lines = text.splitlines()
    for number, line in enumerate(lines):
        match = TEXT_ELEMENT.search(line)
        if not match:
            continue
        allow = ALLOW.search(line)
        if allow and allow.group("rule") == "TEXTFORMAT":
            if reason_is_missing(allow.group("reason")):
                violations.append(Violation(path, number + 1, "TEXTFORMAT",
                                            f"allow marker without a reason of {MIN_REASON} characters"))
            continue
        depth = 0
        block = []
        for index in range(number, len(lines)):
            segment = lines[index][match.end() - 1:] if index == number else lines[index]
            block.append(segment)
            depth += segment.count("{") - segment.count("}")
            if depth <= 0:
                break
        if not TEXT_FORMAT.search("\n".join(block)):
            violations.append(Violation(path, number + 1, "TEXTFORMAT",
                                        "Text without textFormat: set Text.PlainText unless markup is intended"))
    return violations


def check_close_policies(path: str, text: str) -> list[Violation]:
    violations: list[Violation] = []
    lines = [LINE_COMMENT.sub("", SCRIPT_STRING.sub('""', line)) for line in text.splitlines()]
    for number, line in enumerate(lines):
        for match in POPUP_ELEMENT.finditer(line):
            depth = 0
            own = []
            for index in range(number, len(lines)):
                segment = lines[index][match.end() - 1:] if index == number else lines[index]
                for character in segment:
                    if character == "{":
                        depth += 1
                    elif character == "}":
                        depth -= 1
                    elif depth == 1:
                        own.append(character)
                    if depth <= 0:
                        break
                own.append("\n")
                if depth <= 0:
                    break
            if not CLOSE_POLICY.search("".join(own)):
                violations.append(Violation(path, number + 1, "POPUP",
                                            "popup without its own closePolicy: the template closes on a press "
                                            "outside; write closePolicy and set PopupFollower.pressOutside "
                                            "(ADR-0165)"))
    return violations


def product_files(root: Path) -> list[Path]:
    files: set[Path] = set()
    for pattern in PRODUCT_GLOBS:
        files.update(p for p in root.glob(pattern) if p.is_file())
    return sorted(files)


def all_files(root: Path) -> list[Path]:
    files = []
    for directory, subdirectories, names in os.walk(root):
        relative = Path(directory).relative_to(root).as_posix()
        prefix = "" if relative == "." else relative + "/"
        subdirectories[:] = [d for d in subdirectories if not (prefix + d + "/").startswith(EVERYWHERE_SKIP)]
        files += [Path(directory) / n for n in names if Path(n).suffix in EVERYWHERE_SUFFIXES]
    return sorted(files)


def check_test_qml_warnings(relative: str, text: str) -> list[Violation]:
    if "failOnWarning(" in text:
        return []
    return [Violation(relative, 1, "TESTWARN", "this QML test must call failOnWarning so a binding warning fails it")]


def check_tree(root: Path) -> list[Violation]:
    this_file = Path(__file__).resolve()
    violations: list[Violation] = []
    for path in product_files(root):
        text = path.read_text(encoding="utf-8")
        relative = path.relative_to(root).as_posix()
        violations += check_text(relative, text, R5_RULES + R9_RULES)
        violations += check_timer_polls(relative, text)
    for path in sorted(root.glob("src/**/i18n/*.ts")):
        violations += check_text(path.relative_to(root).as_posix(), path.read_text(encoding="utf-8"), I18N_RULES)
    for path in sorted({p for pattern in SOURCE_TEXT_GLOBS for p in root.glob(pattern)}):
        violations += check_text(path.relative_to(root).as_posix(), path.read_text(encoding="utf-8"),
                                 SOURCE_TEXT_RULES)
    for path in sorted({p for pattern in TOKEN_GLOBS for p in root.glob(pattern)}):
        violations += check_text(path.relative_to(root).as_posix(), path.read_text(encoding="utf-8"), TOKEN_RULES)
    for path in sorted(root.glob("src/**/*.qml")):
        violations += check_text_formats(path.relative_to(root).as_posix(), path.read_text(encoding="utf-8"))
        relative = path.relative_to(root).as_posix()
        violations += check_text(relative, path.read_text(encoding="utf-8"), POPUP_RULES)
        violations += check_close_policies(relative, path.read_text(encoding="utf-8"))
        if not relative.startswith(TYPE_SKIP):
            violations += check_text(relative, path.read_text(encoding="utf-8"), TYPE_RULES)
    for path in sorted({p for pattern in SCRIPT_GLOBS for p in root.glob(pattern)}):
        violations += check_text(path.relative_to(root).as_posix(), path.read_text(encoding="utf-8"), DELETE_RULES)
    for path in all_files(root):
        if path.resolve() == this_file:
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        violations += check_text(path.relative_to(root).as_posix(), text, SCREENSHOT_RULES)
    for path in sorted(root.glob("tests/**/tst_*.qml")):
        violations += check_test_qml_warnings(path.relative_to(root).as_posix(), path.read_text(encoding="utf-8"))
    return violations


def self_test() -> int:
    product = R5_RULES + R9_RULES
    flagged = [
        'run("dumpsys window displays");',
        'shell("wm size");',
        "std::this_thread::sleep_for(100ms);",
        "Sleep(50);",
        "QThread::msleep(10);",
        "QTimer::singleShot(200, this, &X::retry);",
        "QTimer::singleShot(std::chrono::milliseconds(300), [] {});",
        "timer.setSingleShot(true);",
        "Thread.sleep(100);",
        "SystemClock.sleep(5);",
        "TimeUnit.MILLISECONDS.sleep(10);",
        "handler.postDelayed(task, 500);",
        "delay(100)",
        "QTimer::singleShot(200, f); // source-rule-allow R9:",
        "QTimer::singleShot(200, f); // source-rule-allow R9: too short",
    ]
    clean = [
        "// We never parse dumpsys output (R5).",
        'getprop("ro.serialno");',
        "QTimer::singleShot(0, this, &X::later);",
        "QTimer::singleShot(std::chrono::milliseconds(0), f);",
        "QTimer::singleShot(300, this, &X::hideTip); // source-rule-allow R9: tooltip delay is the behaviour",
        "m_wake.wait_for(lock, stop, backoff, pred);",
        "cv.wait_until(lock, deadline);",
        "int delayMs = config.delay(5);",
        "auto sleeping = isSleeping();",
    ]
    failures = 0
    for line in flagged:
        if not check_text("t", line, product):
            print(f"self-test: not flagged: {line}")
            failures += 1
    for line in clean:
        if found := check_text("t", line, product):
            print(f"self-test: wrongly flagged: {line} -> {found[0]}")
            failures += 1
    poll_flagged = [
        "m_timer.setInterval(100);",
        "setInterval(function () { poll(); }, 500);",
        "Timer {\n    interval: 250\n    repeat: true\n    onTriggered: check()\n}",
    ]
    poll_clean = [
        "m_settle.setInterval(100);\n    m_settle.setSingleShot(true);",
        "m_clipGuard.setInterval(100); // source-rule-allow R9: Windows drops the clip by itself",
        "Timer {\n    interval: 250\n    // source-rule-allow R9: the clock is the behaviour\n    repeat: true\n}",
        "Timer {\n    interval: 250\n    repeat: false\n}",
    ]
    for snippet in poll_flagged:
        if not check_timer_polls("t", snippet):
            print(f"self-test: not flagged: {snippet!r}")
            failures += 1
    for snippet in poll_clean:
        if found := check_timer_polls("t", snippet):
            print(f"self-test: wrongly flagged: {snippet!r} -> {found[0]}")
            failures += 1
    if not check_text("t", "bitmap = g.CopyFromScreen(x, y)", SCREENSHOT_RULES):
        print("self-test: CopyFromScreen not flagged")
        failures += 1
    if not check_text("t", "leave(); // source-rule-allow R9: a reason long enough here bitmap.CopyFromScreen(x, y)",
                      R5_RULES + R9_RULES + SCREENSHOT_RULES):
        print("self-test: an allow marker hid code after it on the same line")
        failures += 1
    if not check_text("t", '<translation type="unfinished"></translation>', I18N_RULES):
        print("self-test: an unfinished translation not flagged")
        failures += 1
    if check_text("t", "<translation>版本 %1</translation>", I18N_RULES):
        print("self-test: a finished translation wrongly flagged")
        failures += 1
    source_flagged = [
        'text: qsTr("设置")',
        'title: qsTr("Volume %1 · 音量")',
        'QCoreApplication::translate("Commands", "静音")',
        '.title = GS_TRANSLATE_NOOP("Settings", "语言"),',
    ]
    source_clean = [
        'text: qsTr("Settings")',
        'labels: ({ zh_CN: "简体中文", en: "English" })',
        'QCoreApplication::translate("Commands", command.title)',
        'text: qsTr("Version %1 · %2").arg(AppInfo.version).arg(AppInfo.revision)',
    ]
    for line in source_flagged:
        if not check_text("t", line, SOURCE_TEXT_RULES):
            print(f"self-test: not flagged: {line}")
            failures += 1
    for line in source_clean:
        if found := check_text("t", line, SOURCE_TEXT_RULES):
            print(f"self-test: wrongly flagged: {line} -> {found[0]}")
            failures += 1
    token_flagged = [
        'color: "#FF6B3D"',
        "color: Qt.rgba(1, 1, 1, 0.1)",
        "border.color: Qt.darker(Theme.colors.accent, 1.2)",
        "duration: 120",
        "interval: 500",
        "delay: 500",
        "blur: 64",
        "offset.y: 24",
        "font.pixelSize: 13",
        "radius: 6",
        "implicitHeight: 32",
        "border.width: 1 // hairline",
        "spacing: 8",
        "leftPadding: 12",
        "anchors.margins: 4",
        "opacity: 0.4",
    ]
    token_clean = [
        "color: Theme.colors.accent",
        'color: "transparent"',
        "// The accent was #FF6B3D before the redesign.",
        "duration: Theme.motion.fast",
        "delay: Theme.motion.tooltipDelay",
        "offset.y: Theme.shadow.keyOffset",
        "radius: height / 2",
        "border.width: control.checked ? 0 : Theme.size.stroke",
        "border.width: 0",
        "width: Theme.size.switchKnob",
        "x: 0",
        "anchors.margins: -2 * gap",
        "opacity: enabled ? 1 : Theme.disabledOpacity",
        "to: 1",
    ]
    for line in token_flagged:
        if not check_text("t", line, TOKEN_RULES):
            print(f"self-test: not flagged: {line}")
            failures += 1
    for line in token_clean:
        if found := check_text("t", line, TOKEN_RULES):
            print(f"self-test: wrongly flagged: {line} -> {found[0]}")
            failures += 1
    format_flagged = [
        "Text {\n    text: entry.name\n}",
        "contentItem: Text {\n    text: control.displayText\n}",
        "component Caption: Text {\n    color: Theme.colors.textTertiary\n}",
        "Label { text: name }",
        "Text {\n    Behavior on opacity { NumberAnimation {} }\n    text: name\n}",
    ]
    format_clean = [
        "Text {\n    textFormat: Text.PlainText\n    text: entry.name\n}",
        "Text { textFormat: Text.StyledText; text: marked(title) }",
        "TextField {\n    text: value\n}",
        "TextInput { text: value }",
        "wrapMode: Text.Wrap",
        "Text { text: name } // source-rule-allow TEXTFORMAT: a test fixture without theme text",
    ]
    for snippet in format_flagged:
        if not check_text_formats("t", snippet):
            print(f"self-test: not flagged: {snippet!r}")
            failures += 1
    for snippet in format_clean:
        if found := check_text_formats("t", snippet):
            print(f"self-test: wrongly flagged: {snippet!r} -> {found[0]}")
            failures += 1
    delete_flagged = [
        "                delete items[item.key]",
        "        delete copy.x",
        "if (gone) delete faq.rows[row.modelData.anchor]",
        "delete (state.pending)",
    ]
    delete_clean = [
        'text: qsTr("Pick one up again or delete them.")',
        "text: qsTr('Press Delete to delete it')",
        "items.delete(item.key)",
        "onDeleteRequested: remove()",
        "const deleted = true",
        "function deleteRow(index: int) {",
        "faq.rows.delete(anchor) // delete faq.rows[anchor] is what Qt 6.10 cannot take",
    ]
    for line in delete_flagged:
        if not check_text("t", line, DELETE_RULES):
            print(f"self-test: not flagged: {line}")
            failures += 1
    for line in delete_clean:
        if found := check_text("t", line, DELETE_RULES):
            print(f"self-test: wrongly flagged: {line} -> {found[0]}")
            failures += 1
    type_flagged = [
        "font.pixelSize: Theme.type.cap.size",
        "                font.weight: row.hot ? Font.DemiBold : Font.Normal",
        "font.family: Theme.type.monoFamily",
        "font.italic: true",
    ]
    type_clean = [
        "font: Theme.type.cap.font",
        "font: row.hot ? Theme.type.capStrong.font : Theme.type.cap.font",
        "compare(select.font.pixelSize, Theme.type.text13.size)",
        "readonly property font face: Theme.type.label.font",
    ]
    for line in type_flagged:
        if not check_text("t", line, TYPE_RULES):
            print(f"self-test: not flagged: {line}")
            failures += 1
    for line in type_clean:
        if found := check_text("t", line, TYPE_RULES):
            print(f"self-test: wrongly flagged: {line} -> {found[0]}")
            failures += 1
    popup_flagged = [
        "closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside",
        "closePolicy: creating ? T.Popup.CloseOnPressOutsideParent : T.Popup.CloseOnEscape",
        "closePolicy: T.Popup.CloseOnReleaseOutside",
    ]
    popup_clean = [
        "closePolicy: T.Popup.CloseOnEscape",
        "pressOutside: PopupFollower.Closes",
        'text: qsTr("Not CloseOnPressOutside")',
        "closePolicy: T.Popup.NoAutoClose // CloseOnPressOutside swallows a right press",
    ]
    for line in popup_flagged:
        if not check_text("t", line, POPUP_RULES):
            print(f"self-test: not flagged: {line}")
            failures += 1
    for line in popup_clean:
        if found := check_text("t", line, POPUP_RULES):
            print(f"self-test: wrongly flagged: {line} -> {found[0]}")
            failures += 1
    policy_flagged = [
        "T.Popup {\n    modal: true\n}",
        "T.Menu { id: menu }",
        "T.Dialog {\n    contentItem: Item {\n        property int closePolicy: 0\n    }\n}",
        "T.Popup {\n    Component.onCompleted: { closePolicy: 1 }\n}",
        'T.ToolTip {\n    text: "closePolicy: T.Popup.NoAutoClose"\n}',
        "T.Drawer {\n    // closePolicy: T.Popup.CloseOnEscape\n}",
        "T.Popup {\n    closePolicy: T.Popup.CloseOnEscape\n}\nT.Popup {\n    modal: true\n}",
    ]
    policy_clean = [
        "T.Popup {\n    closePolicy: T.Popup.CloseOnEscape\n}",
        "T.Menu { closePolicy: T.Popup.CloseOnEscape }",
        "T.Dialog {\n    contentItem: Item {}\n    closePolicy: T.Popup.NoAutoClose\n}",
        "Popup {\n    modal: true\n}",
        "required property T.Popup popup",
    ]
    for snippet in policy_flagged:
        if not check_close_policies("t", snippet):
            print(f"self-test: not flagged: {snippet!r}")
            failures += 1
    for snippet in policy_clean:
        if found := check_close_policies("t", snippet):
            print(f"self-test: wrongly flagged: {snippet!r} -> {found[0]}")
            failures += 1
    warn_flagged = [
        "TestCase {\n    function init() {}\n}",
        "TestCase {\n    name: \"X\"\n}",
    ]
    warn_clean = [
        "TestCase {\n    function init() { failOnWarning(/.?/) }\n}",
    ]
    for snippet in warn_flagged:
        if not check_test_qml_warnings("t", snippet):
            print(f"self-test: not flagged: {snippet!r}")
            failures += 1
    for snippet in warn_clean:
        if found := check_test_qml_warnings("t", snippet):
            print(f"self-test: wrongly flagged: {snippet!r} -> {found[0]}")
            failures += 1
    cases = (len(flagged) + len(clean) + len(poll_flagged) + len(poll_clean) + 3 + len(source_flagged)
             + len(source_clean) + len(token_flagged) + len(token_clean) + len(format_flagged) + len(format_clean)
             + len(delete_flagged) + len(delete_clean) + len(type_flagged) + len(type_clean) + len(warn_flagged)
             + len(warn_clean) + len(popup_flagged) + len(popup_clean) + len(policy_flagged) + len(policy_clean))
    print("self-test:", "FAILED" if failures else "ok", f"({cases} cases)")
    return 1 if failures else 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parent.parent)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    violations = check_tree(args.root.resolve())
    for violation in violations:
        print(violation)
    print(f"source rules: {len(violations)} violation(s)")
    return 1 if violations else 0


if __name__ == "__main__":
    sys.exit(main())
