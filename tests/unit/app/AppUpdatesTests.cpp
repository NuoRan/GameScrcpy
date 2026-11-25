#include "AppUpdates.h"

#include <gs/base/BuildInfo.h>

#include <doctest/doctest.h>

#include <QByteArray>
#include <QString>

#include <string>
#include <string_view>

using gs::app::AppRelease;
using gs::app::AppUpdates;

namespace {

QByteArray releaseJson(std::string_view tag, std::string_view page, std::string_view body)
{
    QByteArray json = R"({"tag_name":")";
    json += QByteArray::fromStdString(std::string(tag));
    json += R"(","html_url":")";
    json += QByteArray::fromStdString(std::string(page));
    json += R"(","body":")";
    json += QByteArray::fromStdString(std::string(body));
    json += R"("})";
    return json;
}

}

TEST_CASE("R12: the release page gives a newer version with one line of what changed")
{
    const QByteArray body = releaseJson("v2.3.0", "https://github.com/NuoRan/GameScrcpy/releases/tag/v2.3.0",
                                        "## Mirroring\\n- 4 ms less delay\\n- Settings sorted by task");
    const std::optional<AppRelease> found = AppUpdates::readLatest(body, "2.2.1");
    REQUIRE(found.has_value());
    CHECK(found->version == "2.3.0");
    CHECK(found->note == "Mirroring");
    CHECK(found->url == "https://github.com/NuoRan/GameScrcpy/releases/tag/v2.3.0");
}

TEST_CASE("R12: a release the running version already has, or an older one, is no update")
{
    const std::string current = std::string(gs::buildInfo().version);
    CHECK_FALSE(AppUpdates::readLatest(releaseJson("v" + current, "https://github.com/NuoRan/GameScrcpy/releases/tag/v" + current, "notes"),
                                       current)
                    .has_value());
    CHECK_FALSE(AppUpdates::readLatest(releaseJson("v0.0.1", "https://github.com/NuoRan/GameScrcpy/releases/tag/v0.0.1", "notes"),
                                       "2.2.1")
                    .has_value());
    CHECK_FALSE(AppUpdates::readLatest(releaseJson("v2.2.10", "https://github.com/NuoRan/GameScrcpy/releases/tag/v2.2.10", "notes"),
                                       "2.2.9")
                    .has_value());
    CHECK(AppUpdates::readLatest(releaseJson("v2.2.10", "https://github.com/NuoRan/GameScrcpy/releases/tag/v2.2.10", "notes"),
                                 "2.2.8")
              .has_value());
}

TEST_CASE("R12: a release page that points anywhere but the https project page is not used")
{
    CHECK_FALSE(AppUpdates::readLatest(releaseJson("v9.9.9", "http://github.com/NuoRan/GameScrcpy/releases/tag/v9.9.9", "notes"),
                                       "2.2.1")
                    .has_value());
    CHECK_FALSE(AppUpdates::readLatest(releaseJson("v9.9.9", "https://example.test/GameScrcpy.exe", "notes"), "2.2.1")
                    .has_value());
    CHECK_FALSE(AppUpdates::readLatest("{}", "2.2.1").has_value());
    CHECK_FALSE(AppUpdates::readLatest("not json at all", "2.2.1").has_value());
}

TEST_CASE("R12: a long change note is cut to one line that fits a notification")
{
    std::string body(400, 'x');
    const std::optional<AppRelease> found =
        AppUpdates::readLatest(releaseJson("v9.9.9", "https://github.com/NuoRan/GameScrcpy/releases/tag/v9.9.9", body),
                               "2.2.1");
    REQUIRE(found.has_value());
    CHECK(found->note.size() == 96);
}