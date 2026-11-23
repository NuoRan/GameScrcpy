#include "Store.h"

#include "unit/ext/TestFiles.h"

#include <doctest/doctest.h>

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

using gs::exthost::detail::ModuleStore;
using gs::exthost::detail::StoreResult;
using namespace gs::ext::test;

TEST_CASE("R11: extension storage that cannot be read says so instead of starting empty, and nothing is written over it")
{
    Scratch scratch;
    const std::filesystem::path file = scratch / "store.json";
    writeFile(file, "not json");

    ModuleStore store(file);
    CHECK_FALSE(store.get("colour").has_value());
    CHECK(store.unreadable());
    CHECK(store.set("colour", std::string_view("\"red\"")) == StoreResult::Unreadable);
    CHECK(readFile(file) == "not json");
}

TEST_CASE("R11: extension storage keeps what a module wrote, and a file that is not a JSON object is left alone")
{
    Scratch scratch;
    const std::filesystem::path file = scratch / "store.json";
    {
        ModuleStore store(file);
        CHECK(store.set("colour", std::string_view("\"red\"")) == StoreResult::Ok);
        CHECK(store.get("colour") == std::optional<std::string>("\"red\""));
        CHECK_FALSE(store.unreadable());
    }
    {
        const ModuleStore again(file);
        CHECK(again.get("colour") == std::optional<std::string>("\"red\""));
    }

    writeFile(file, "[1, 2, 3]");
    ModuleStore broken(file);
    CHECK(broken.unreadable());
    CHECK(broken.set("size", std::string_view("3")) == StoreResult::Unreadable);
    CHECK(readFile(file) == "[1, 2, 3]");
}