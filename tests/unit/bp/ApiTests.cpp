#include <gs/bp/Api.h>

#include <doctest/doctest.h>

#include <string>

TEST_CASE("R10: an API description that cannot be read is an error rather than an empty API")
{
    const gs::bp::ApiLoad empty = gs::bp::loadApi("", "");
    CHECK(empty.api == nullptr);
    CHECK(empty.error == "the API description is empty");

    const gs::bp::ApiLoad broken = gs::bp::loadApi("{\n  \"globals\": [\n", "");
    CHECK(broken.api == nullptr);
    CHECK(broken.error.find("parse error") != std::string::npos);

    const gs::bp::ApiLoad list = gs::bp::loadApi("[]\n", "");
    CHECK(list.api == nullptr);
    CHECK(list.error == "the API description is not a JSON object");

    const gs::bp::ApiLoad good =
        gs::bp::loadApi(R"({"globals":[{"name":"sleep","signature":"sleep(ms: number): Promise<void>"}]})", "");
    REQUIRE(good.api != nullptr);
    CHECK(good.error.empty());
    REQUIRE(good.api->global("sleep") != nullptr);
    CHECK(good.api->global("sleep")->label == "sleep");
}
