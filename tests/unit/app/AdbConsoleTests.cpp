#include "AdbConsole.h"

#include <doctest/doctest.h>

#include <QString>

#include <string>
#include <vector>

using gs::app::AdbLogModel;
using gs::app::DangerKind;
using gs::app::dangerOf;
using gs::app::LogcatLine;
using gs::app::logLevelFromLetter;
using gs::app::LogLevel;
using gs::app::parseLogcatLine;

namespace {

LogcatLine lineOf(const char* level, const char* tag, const char* message)
{
    LogcatLine line;
    line.time = QStringLiteral("11-25 07:03:12.345");
    line.level = logLevelFromLetter(QString::fromLatin1(level).front());
    line.tag = QString::fromUtf8(tag);
    line.message = QString::fromUtf8(message);
    return line;
}

}

TEST_CASE("R12: the commands that lose data or restart the phone are known before they run")
{
    CHECK(dangerOf(u"reboot") == DangerKind::Reboot);
    CHECK(dangerOf(u"reboot recovery") == DangerKind::Reboot);
    CHECK(dangerOf(u"getprop ro.build.version.release") == DangerKind::None);
    CHECK(dangerOf(u"ls /sdcard") == DangerKind::None);
    CHECK(dangerOf(QString()) == DangerKind::None);
}

TEST_CASE("R12: rm is dangerous only with -r or -f, in any spelling or order")
{
    CHECK(dangerOf(u"rm -rf /sdcard/Download") == DangerKind::Remove);
    CHECK(dangerOf(u"rm -fr /sdcard/Download") == DangerKind::Remove);
    CHECK(dangerOf(u"rm -r /sdcard/Download") == DangerKind::Remove);
    CHECK(dangerOf(u"rm -f /sdcard/note.txt") == DangerKind::Remove);
    CHECK(dangerOf(u"rm --recursive /sdcard/old") == DangerKind::Remove);
    CHECK(dangerOf(u"rm --force /sdcard/old") == DangerKind::Remove);
    CHECK(dangerOf(u"rm /sdcard/note.txt") == DangerKind::None);
    CHECK(dangerOf(u"rm -v /sdcard/note.txt") == DangerKind::None);
    CHECK(dangerOf(u"echo rm -rf /sdcard") == DangerKind::Remove);
    CHECK(dangerOf(u"sh -c 'rm -rf /sdcard/old'") == DangerKind::Remove);
    CHECK(dangerOf(u"cd /sdcard;rm -rf old") == DangerKind::Remove);
}

TEST_CASE("R12: clearing data, uninstalling, wiping, formatting, writing a disk, a persistent property and the "
          "power service are dangerous, and the same words in another place are not")
{
    CHECK(dangerOf(u"pm clear com.example.game") == DangerKind::ClearData);
    CHECK(dangerOf(u"pm uninstall com.example.game") == DangerKind::Uninstall);
    CHECK(dangerOf(u"pm uninstall --user 0 com.example.game") == DangerKind::Uninstall);
    CHECK(dangerOf(u"wipe /data") == DangerKind::Wipe);
    CHECK(dangerOf(u"wipe_aboot /dev/block/sde1") == DangerKind::Wipe);
    CHECK(dangerOf(u"format /dev/block/sda1") == DangerKind::Format);
    CHECK(dangerOf(u"dd if=/dev/zero of=/dev/block/sda") == DangerKind::DiskWrite);
    CHECK(dangerOf(u"setprop persist.sys.timezone Asia/Shanghai") == DangerKind::Persist);
    CHECK(dangerOf(u"setprop debug.hwui.renderer vulkan") == DangerKind::None);
    CHECK(dangerOf(u"svc power stayon true") == DangerKind::Power);
    CHECK(dangerOf(u"svc data enable") == DangerKind::None);
    CHECK(dangerOf(u"pm list packages") == DangerKind::None);
    CHECK(dangerOf(u"clear") == DangerKind::None);
}

TEST_CASE("R12: a logcat line in the thread time format gives its time, level, tag and message")
{
    const std::optional<LogcatLine> line = parseLogcatLine(u"11-25 07:03:12.345  1234  5678 I ActivityManager: Start proc");
    REQUIRE(line.has_value());
    CHECK(line->time == QStringLiteral("11-25 07:03:12.345"));
    REQUIRE(line->level.has_value());
    CHECK(*line->level == LogLevel::Info);
    CHECK(line->tag == QStringLiteral("ActivityManager"));
    CHECK(line->message == QStringLiteral("Start proc"));
    CHECK(logLevelFromLetter(u'I') == LogLevel::Info);
}

TEST_CASE("R12: every level letter is read, and a letter that is none of them means the line is not a log line")
{
    CHECK(logLevelFromLetter(u'V') == LogLevel::Verbose);
    CHECK(logLevelFromLetter(u'D') == LogLevel::Debug);
    CHECK(logLevelFromLetter(u'I') == LogLevel::Info);
    CHECK(logLevelFromLetter(u'W') == LogLevel::Warn);
    CHECK(logLevelFromLetter(u'E') == LogLevel::Error);
    CHECK(logLevelFromLetter(u'F') == LogLevel::Fatal);
    CHECK_FALSE(logLevelFromLetter(u'X').has_value());
    CHECK_FALSE(parseLogcatLine(u"11-25 07:03:12.345  1234  5678 X Tag: message").has_value());
}

TEST_CASE("R12: a tag with a colon in it keeps the colon, and the message after the last separator may be empty")
{
    const std::optional<LogcatLine> line = parseLogcatLine(u"11-25 07:03:12.345  1234  5678 E net:http: the request failed");
    REQUIRE(line.has_value());
    CHECK(line->tag == QStringLiteral("net:http"));
    CHECK(line->message == QStringLiteral("the request failed"));
    CHECK(*line->level == LogLevel::Error);

    const std::optional<LogcatLine> empty = parseLogcatLine(u"11-25 07:03:12.345  1234  5678 W Tag: ");
    REQUIRE(empty.has_value());
    CHECK(empty->tag == QStringLiteral("Tag"));
    CHECK(empty->message.isEmpty());
    CHECK(*empty->level == LogLevel::Warn);
}

TEST_CASE("R12: a line that is not in the thread time format is not a log line")
{
    CHECK_FALSE(parseLogcatLine(QString()).has_value());
    CHECK_FALSE(parseLogcatLine(u"--------- beginning of main").has_value());
    CHECK_FALSE(parseLogcatLine(u"11-25 07:03:12.345  1234  5678 I NoTagHere").has_value());
    CHECK_FALSE(parseLogcatLine(u"11-25 07:03 1234 5678 I Tag: message").has_value());
    CHECK_FALSE(parseLogcatLine(u"2026-11-25 07:03:12.345  1234  5678 I Tag: message").has_value());
}

TEST_CASE("R12: the log keeps the newest 20000 lines and drops the oldest")
{
    AdbLogModel model;
    std::vector<LogcatLine> lines;
    lines.reserve(static_cast<std::size_t>(AdbLogModel::kMostLines) + 10);
    for (int i = 0; i < AdbLogModel::kMostLines + 10; ++i) {
        lines.push_back(lineOf("I", "Tag", "line"));
    }
    model.append(std::move(lines));
    CHECK(model.total() == AdbLogModel::kMostLines);
    CHECK(model.rowCount() == AdbLogModel::kMostLines);
}

TEST_CASE("R12: a paused log takes no new lines, and the lines that came while it was paused are not shown later")
{
    AdbLogModel model;
    model.append({lineOf("I", "Tag", "before")});
    CHECK(model.rowCount() == 1);

    model.setPaused(true);
    CHECK(model.paused());
    model.append({lineOf("I", "Tag", "while paused")});
    CHECK(model.rowCount() == 1);
    CHECK(model.total() == 1);

    model.setPaused(false);
    model.append({lineOf("I", "Tag", "after")});
    CHECK(model.rowCount() == 2);
    CHECK(model.data(model.index(1, 0), AdbLogModel::MessageRole).toString() == QStringLiteral("after"));
}

TEST_CASE("R12: the level and the text filter hide lines without dropping them, and clearing forgets them")
{
    AdbLogModel model;
    model.append({lineOf("V", "Alpha", "a verbose line"), lineOf("E", "Beta", "the failure"),
                  lineOf("W", "Alpha", "a warning with failure")});
    CHECK(model.rowCount() == 3);

    model.setMinimumLevel(static_cast<int>(LogLevel::Error));
    CHECK(model.rowCount() == 1);
    model.setMinimumLevel(0);
    CHECK(model.rowCount() == 3);

    model.setTextFilter(QStringLiteral("failure"));
    CHECK(model.rowCount() == 2);
    model.setTextFilter(QStringLiteral("alpha"));
    CHECK(model.rowCount() == 2);

    model.setTextFilter(QString());
    model.clear();
    CHECK(model.rowCount() == 0);
    CHECK(model.total() == 0);
}