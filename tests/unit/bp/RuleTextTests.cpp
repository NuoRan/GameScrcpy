#include <gs/bp/RuleText.h>
#include <gs/bp/Rules.h>

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace {

std::size_t placeholders(std::string_view pattern)
{
    std::size_t highest = 0;
    for (std::size_t index = 0; index < 9; ++index) {
        const std::string mark = "{" + std::to_string(index) + "}";
        if (pattern.find(mark) != std::string_view::npos) {
            highest = index + 1;
        }
    }
    return highest;
}

}

TEST_CASE("R12: every blueprint rule code has one English template whose placeholders match its arguments")
{
    const std::vector<std::string_view> codes = gs::bp::ruleCodes();
    REQUIRE_FALSE(codes.empty());
    for (const std::string_view code : codes) {
        CAPTURE(code);
        const std::string_view english = gs::bp::ruleTemplate(code);
        REQUIRE_FALSE(english.empty());
        const int arguments = gs::bp::ruleArgumentCount(code);
        REQUIRE(arguments >= 0);
        CHECK(placeholders(english) == static_cast<std::size_t>(arguments));
    }
}

TEST_CASE("R12: rule templates fill their arguments in the order the code passes them")
{
    CHECK(gs::bp::fillRuleText("x {0} y {1}", {"A", "B"}) == "x A y B");
    CHECK(gs::bp::fillRuleText("{1} then {0}", {"A", "B"}) == "B then A");
    CHECK(gs::bp::fillRuleText("no marks", {"A", "B"}) == "no marks");
    CHECK(gs::bp::ruleSentence("bp.requiredPin", {"Image"}) == "“Image” needs a value or a wire");
    CHECK(gs::bp::ruleSentence("bp.countRange", {"2", "16"}) == "The count must be from 2 to 16");
    CHECK(gs::bp::ruleSentence("bp.duplicateImplementation", {"fire", "onFire"})
          == "“onFire” of the blueprint interface “fire” is implemented twice");
}

TEST_CASE("R12: a rule problem carries its code's arguments and the sentence the table gives")
{
    const gs::bp::Diagnostic made =
        gs::bp::ruleProblem(gs::bp::Severity::Error, "bp.missingControl", "g1", "n2", {}, {"ghost"});
    CHECK(made.code == "bp.missingControl");
    CHECK(made.graph == "g1");
    CHECK(made.node == "n2");
    CHECK(made.args.size() == std::size_t{1});
    CHECK(made.args.front() == "ghost");
    CHECK(made.text == "The component “ghost” does not exist");
}