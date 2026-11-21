#include <gs/bp/Types.h>

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <vector>

using gs::bp::Base;
using gs::bp::Container;
using gs::bp::Fit;
using gs::bp::Type;

namespace {

gs::bp::Fit of(std::string_view from, std::string_view to)
{
    return gs::bp::fit(from, to);
}

}

TEST_CASE("R10: every type string reads and writes back unchanged")
{
    const std::vector<std::string_view> texts{
        "bool",  "int",   "float", "text",          "point",         "region",        "image",
        "color", "key",   "duration", "component",  "any",           "struct:t1",     "enum:t2",
        "object:Finger", "list<int>", "set<text>",  "dict<text,float>", "list<struct:t1>", "list<any>",
        "set<object:Finger>", "dict<text,struct:t1>",
    };
    for (const std::string_view text : texts) {
        const std::optional<Type> parsed = gs::bp::parseType(text);
        REQUIRE(parsed.has_value());
        CHECK(gs::bp::formatType(*parsed) == text);
    }
}

TEST_CASE("R10: a type string keeps its base, name and container apart")
{
    const std::optional<Type> dict = gs::bp::parseType("dict<text,float>");
    REQUIRE(dict.has_value());
    CHECK(dict->base == Base::Float);
    CHECK(dict->container == Container::Dict);
    CHECK(dict->name.empty());
    const std::optional<Type> list = gs::bp::parseType("list<enum:t2>");
    REQUIRE(list.has_value());
    CHECK(list->base == Base::Enum);
    CHECK(list->name == "t2");
    CHECK(list->container == Container::List);
    CHECK(gs::bp::isContainer(*list));
    const Type element = gs::bp::elementOf(*list);
    CHECK(element.base == Base::Enum);
    CHECK(element.name == "t2");
    CHECK(element.container == Container::None);
    CHECK(gs::bp::formatType(gs::bp::listOf(element)) == "list<enum:t2>");
    CHECK_FALSE(gs::bp::isContainer(element));
}

TEST_CASE("R10: type strings outside the grammar are refused")
{
    for (const std::string_view text : {"", "unknown", "list<>", "list", "list<list<int>>", "dict<int,text>",
                                        "dict<text>", "set<dict<text,int>>", "struct:", "enum:", "object:",
                                        "int x", "bool>", "list<int", "Int"}) {
        CHECK_FALSE(gs::bp::parseType(text).has_value());
    }
    CHECK(gs::bp::parseType("list< int >").has_value());
    CHECK(gs::bp::parseType(" dict<text, float> ").has_value());
}

TEST_CASE("R10: the conversion table of the specification holds")
{
    struct Case {
        std::string_view from;
        std::string_view to;
        Fit expected;
    };
    const std::vector<Case> cases{
        {"int", "int", Fit::Same},
        {"list<int>", "list<int>", Fit::Same},
        {"struct:t1", "struct:t1", Fit::Same},
        {"enum:t2", "enum:t2", Fit::Same},
        {"any", "int", Fit::Wildcard},
        {"int", "any", Fit::Wildcard},
        {"list<int>", "list<any>", Fit::Wildcard},
        {"int", "float", Fit::Convert},
        {"int", "text", Fit::Convert},
        {"float", "text", Fit::Convert},
        {"bool", "text", Fit::Convert},
        {"point", "text", Fit::Convert},
        {"enum:t2", "text", Fit::Convert},
        {"key", "text", Fit::Convert},
        {"duration", "float", Fit::Convert},
        {"float", "duration", Fit::Convert},
        {"int", "duration", Fit::Convert},
        {"region", "point", Fit::Convert},
        {"list<int>", "text", Fit::Convert},
        {"component", "text", Fit::Convert},
        {"text", "int", Fit::Convert},
        {"text", "float", Fit::Convert},
        {"text", "enum:t2", Fit::Convert},
        {"enum:t2", "int", Fit::Convert},
        {"bool", "float", Fit::None},
        {"float", "int", Fit::None},
        {"text", "bool", Fit::None},
        {"text", "point", Fit::None},
        {"duration", "int", Fit::None},
        {"region", "text", Fit::None},
        {"image", "text", Fit::None},
        {"color", "text", Fit::None},
        {"point", "region", Fit::None},
        {"list<int>", "list<float>", Fit::None},
        {"set<int>", "list<int>", Fit::None},
        {"dict<text,int>", "text", Fit::None},
        {"struct:t1", "struct:t2", Fit::None},
        {"object:Finger", "object:CapturedImage", Fit::None},
        {"text", "list<text>", Fit::None},
        {"component", "any", Fit::Wildcard},
    };
    for (const Case& item : cases) {
        CAPTURE(item.from);
        CAPTURE(item.to);
        CHECK(of(item.from, item.to) == item.expected);
    }
    CHECK(of("not a type", "int") == Fit::None);
    CHECK(of("int", "") == Fit::None);
}

TEST_CASE("R10: the Convert block offers the automatic conversions and truncating a float")
{
    CHECK(gs::bp::explicitConvert("text", "int"));
    CHECK(gs::bp::explicitConvert("text", "float"));
    CHECK(gs::bp::explicitConvert("float", "int"));
    CHECK(gs::bp::explicitConvert("enum:t2", "int"));
    CHECK(gs::bp::explicitConvert("enum:t2", "text"));
    CHECK(gs::bp::explicitConvert("text", "enum:t2"));
    CHECK(gs::bp::explicitConvert("int", "text"));
    CHECK(gs::bp::explicitConvert("list<int>", "text"));
    CHECK_FALSE(gs::bp::explicitConvert("int", "int"));
    CHECK_FALSE(gs::bp::explicitConvert("bool", "float"));
    CHECK_FALSE(gs::bp::explicitConvert("point", "region"));
    CHECK_FALSE(gs::bp::explicitConvert("image", "text"));
    CHECK_FALSE(gs::bp::explicitConvert("list<int>", "int"));
    CHECK_FALSE(gs::bp::explicitConvert("not a type", "int"));
    CHECK_FALSE(gs::bp::explicitConvert("int", ""));
    CHECK_FALSE(gs::bp::converts(gs::bp::parseType("float").value(), gs::bp::parseType("int").value()));
    CHECK(gs::bp::converts(gs::bp::parseType("text").value(), gs::bp::parseType("int").value()));
}
