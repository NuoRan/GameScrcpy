#include "Families.h"

#include <array>

namespace gs::bp::detail {

namespace {

const std::array<const Family*, 13>& families()
{
    static const std::array<const Family*, 13> all{
        &objectsFamily(), &makeFamily(),  &validFamily(), &timersFamily(), &delegatesFamily(), &compareFamily(),
        &textFamily(),    &collectionsFamily(), &pointsFamily(), &flowFamily(), &mathFamily(), &timeFamily(),
        &codeEventsFamily()};
    return all;
}

}

bool familySpec(const Asset& asset, const Graph& graph, const Node& node, const Context& context, NodeSpec& spec)
{
    for (const Family* family : families()) {
        if (family->spec != nullptr && family->spec(asset, graph, node, context, spec)) {
            return true;
        }
    }
    return false;
}

void familyCatalog(const Asset& asset, const Graph& graph, const Context& context, std::vector<FamilyEntry>& entries)
{
    for (const Family* family : families()) {
        if (family->catalog != nullptr) {
            family->catalog(asset, graph, context, entries);
        }
    }
}

void familyFields(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                  nlohmann::ordered_json& fields, FamilyNames& named)
{
    for (const Family* family : families()) {
        if (family->fields != nullptr) {
            family->fields(asset, graph, node, context, fields, named);
        }
    }
}

FamilyEdit familyEdit(Asset& asset, Graph& graph, Node& node, const std::string& field, const nlohmann::json& value,
                      const Context& context)
{
    for (const Family* family : families()) {
        if (family->edit == nullptr) {
            continue;
        }
        FamilyEdit result = family->edit(asset, graph, node, field, value, context);
        if (result.handled) {
            return result;
        }
    }
    return {};
}

bool familyPure(Build& b, const Graph& graph, const Node& node)
{
    for (const Family* family : families()) {
        if (family->pure != nullptr && family->pure(b, graph, node)) {
            return true;
        }
    }
    return false;
}

bool familyExec(Build& b, const Graph& graph, const Node& node, std::string_view runner)
{
    for (const Family* family : families()) {
        if (family->exec != nullptr && family->exec(b, graph, node, runner)) {
            return true;
        }
    }
    return false;
}

bool familyHidesApi(std::string_view member)
{
    for (const Family* family : families()) {
        if (family->hidesApi != nullptr && family->hidesApi(member)) {
            return true;
        }
    }
    return false;
}

void familyCheck(const Asset& asset, const Graph& graph, const Node& node, const Context& context,
                 std::vector<Diagnostic>& out)
{
    for (const Family* family : families()) {
        if (family->check != nullptr) {
            family->check(asset, graph, node, context, out);
        }
    }
}

std::string fieldLabel(const Context& context, std::string_view owner, std::string_view name)
{
    if (context.labels != nullptr) {
        if (!owner.empty()) {
            const std::string made =
                context.labels->text("param:" + std::string(owner) + "." + std::string(name));
            if (!made.empty()) {
                return made;
            }
        }
        const std::string made = context.labels->text("param:" + std::string(name));
        if (!made.empty()) {
            return made;
        }
    }
    return std::string(name);
}

}
