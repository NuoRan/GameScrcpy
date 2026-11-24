#include "LogFile.h"

#include <doctest/doctest.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <windows.h>

using gs::app::LogFile;

namespace {

std::vector<std::string> lines(const std::filesystem::path& file)
{
    std::vector<std::string> result;
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);) {
        result.push_back(line);
    }
    return result;
}

std::filesystem::path freshDirectory()
{
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    auto directory = std::filesystem::temp_directory_path() / ("gs_logfile_test_" + std::to_string(stamp));
    std::filesystem::remove_all(directory);
    return directory;
}

}

TEST_CASE("log lines reach the file in order, and earlier runs are appended to")
{
    const auto directory = freshDirectory();
    {
        LogFile log(directory, "app");
        log.append("first");
        log.append("second");
    }
    {
        LogFile log(directory, "app");
        log.append("third");
    }
    CHECK(lines(directory / "app.log") == std::vector<std::string>{"first", "second", "third"});
    std::filesystem::remove_all(directory);
}

TEST_CASE("R10: Qt's clipboard retry warnings become one debug line and the retries are dropped")
{
    using gs::app::clipboardLogLine;
    using gs::app::ClipboardLogLine;
    CHECK(clipboardLogLine("Retrying to obtain clipboard.") == ClipboardLogLine::Retry);
    CHECK(clipboardLogLine("Unable to obtain clipboard.") == ClipboardLogLine::GiveUp);
    CHECK(clipboardLogLine("QML ListView: Binding loop detected") == ClipboardLogLine::Other);
    CHECK(clipboardLogLine("") == ClipboardLogLine::Other);
    CHECK(clipboardLogLine("unable to obtain clipboard.") == ClipboardLogLine::Other);
}

TEST_CASE("the file rotates by size and keeps only the newest files")
{
    const auto directory = freshDirectory();
    {
        LogFile log(directory, "app", 30, 2);
        for (int i = 0; i < 10; ++i) {
            log.append("line " + std::to_string(i) + "...");
        }
        log.flush();
    }
    CHECK(lines(directory / "app.log") == std::vector<std::string>{"line 9..."});
    CHECK(lines(directory / "app.1.log") == std::vector<std::string>{"line 6...", "line 7...", "line 8..."});
    CHECK(lines(directory / "app.2.log") == std::vector<std::string>{"line 3...", "line 4...", "line 5..."});
    CHECK_FALSE(std::filesystem::exists(directory / "app.3.log"));
    std::filesystem::remove_all(directory);
}

TEST_CASE("R11: a log file that cannot be rotated keeps writing to the file it has, and says once that it could not")
{
    const auto directory = freshDirectory();
    std::filesystem::create_directories(directory);
    std::ofstream(directory / "app.1.log") << "the file that cannot be replaced";
    const HANDLE held = ::CreateFileW((directory / "app.1.log").wstring().c_str(), GENERIC_READ, 0, nullptr,
                                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    REQUIRE(held != INVALID_HANDLE_VALUE);
    {
        LogFile log(directory, "app", 40, 2);
        for (int i = 0; i < 6; ++i) {
            log.append("line " + std::to_string(i) + "...");
        }
        log.flush();
        CHECK(log.problem().starts_with("app.1.log cannot be replaced"));
    }
    ::CloseHandle(held);
    const std::vector<std::string> kept = lines(directory / "app.log");
    REQUIRE(kept.size() == 7);
    CHECK(kept[3] == "line 3...");
    CHECK(kept[4].starts_with("[log] app.1.log cannot be replaced"));
    CHECK(kept.back() == "line 5...");
    CHECK(lines(directory / "app.1.log") == std::vector<std::string>{"the file that cannot be replaced"});
    std::filesystem::remove_all(directory);
}

TEST_CASE("R11: logging goes on once the folder can be written again, and the lines lost meanwhile are counted")
{
    const auto directory = freshDirectory();
    std::filesystem::create_directories(directory);
    std::ofstream(directory / "in the way") << "x";
    const std::filesystem::path folder = directory / "in the way" / "logs";
    {
        LogFile log(folder, "app");
        log.append("while the folder is a file");
        log.flush();
        CHECK_FALSE(std::filesystem::exists(folder / "app.log"));
        CHECK(log.problem().starts_with("the log file"));
        std::filesystem::remove(directory / "in the way");
        log.append("after the folder is back");
        log.flush();
    }
    const std::vector<std::string> written = lines(folder / "app.log");
    REQUIRE(written.size() == 2);
    CHECK(written[0] == "[log] 1 lines could not be written before the log file could be written again");
    CHECK(written[1] == "after the folder is back");
    std::filesystem::remove_all(directory);
}
