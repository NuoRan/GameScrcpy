#include "ServerLines.h"

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <vector>

using namespace gs::session::detail;

namespace {

std::vector<std::string> linesOf(std::vector<std::string_view> chunks)
{
    ServerLineSplitter splitter;
    std::vector<std::string> lines;
    for (const std::string_view chunk : chunks) {
        splitter.feed(chunk, [&lines](std::string_view line) { lines.emplace_back(line); });
    }
    splitter.flush([&lines](std::string_view line) { lines.emplace_back(line); });
    return lines;
}

}

TEST_CASE("a server line without a newline arrives once the connection ends")
{
    CHECK(linesOf({"hello"}) == std::vector<std::string>{"hello"});
    CHECK(linesOf({"hel", "lo"}) == std::vector<std::string>{"hello"});
    CHECK(linesOf({"a\r\nb\n"}) == std::vector<std::string>{"a", "b"});
}

TEST_CASE("R11: a server line longer than the limit is marked as cut instead of passing as a whole line")
{
    const std::string longLine(kMaxServerLine + 1, 'x');
    const std::vector<std::string> lines = linesOf({longLine, "\nnext\n"});
    REQUIRE(lines.size() == 2);
    CHECK(lines[0].size() == kMaxServerLine + kTruncatedLineMark.size());
    CHECK(lines[0].starts_with(std::string(kMaxServerLine, 'x')));
    CHECK(lines[0].ends_with(kTruncatedLineMark));
    CHECK(lines[1] == "next");
}

TEST_CASE("R11: what is left of an over-long server line is dropped up to its newline")
{
    std::string longLine(kMaxServerLine + 10, 'x');
    longLine += "tail\nnext\n";
    const std::vector<std::string> lines = linesOf({longLine});
    REQUIRE(lines.size() == 2);
    CHECK(lines[0].ends_with(kTruncatedLineMark));
    CHECK_FALSE(lines[0].find("tail") != std::string::npos);
    CHECK(lines[1] == "next");
}

TEST_CASE("a line exactly at the limit is passed whole")
{
    const std::string atLimit(kMaxServerLine, 'y');
    const std::vector<std::string> lines = linesOf({atLimit, "\n"});
    REQUIRE(lines.size() == 1);
    CHECK(lines[0] == atLimit);
}