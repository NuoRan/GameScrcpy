#include "gs/script/EventEntries.h"

#include "Api.h"

#include <algorithm>
#include <string_view>

namespace gs::script {

namespace {

using namespace detail::api;

std::string_view trimmed(std::string_view text)
{
    while (!text.empty() && text.front() == ' ') {
        text.remove_prefix(1);
    }
    while (!text.empty() && text.back() == ' ') {
        text.remove_suffix(1);
    }
    return text;
}

bool handlerResult(std::string_view result)
{
    const std::string_view text = trimmed(result);
    return text == "void" || text == "void | Promise<void>";
}

bool handlerParam(std::string_view params)
{
    std::size_t at = 0;
    while ((at = params.find("=>", at)) != std::string_view::npos) {
        const std::string_view rest = params.substr(at + 2);
        const std::size_t comma = rest.find(',');
        const std::size_t close = rest.find(')');
        std::size_t end = rest.size();
        if (comma != std::string_view::npos) {
            end = std::min(end, comma);
        }
        if (close != std::string_view::npos) {
            end = std::min(end, close);
        }
        if (handlerResult(rest.substr(0, end))) {
            return true;
        }
        at += 2;
    }
    return false;
}

bool subscription(std::string_view returns)
{
    return returns == "Subscription" || returns == "Promise<Subscription>";
}

bool eventFunction(const Function& function)
{
    if (!subscription(function.returns)) {
        return false;
    }
    return std::ranges::any_of(function.params, [](const Param& param) { return handlerParam(param.type); });
}

bool eventMember(const Member& member)
{
    const std::string_view text = member.declaration;
    const std::size_t open = text.find('(');
    const std::size_t close = text.rfind(')');
    if (open == std::string_view::npos || close == std::string_view::npos || close < open) {
        return false;
    }
    std::string_view returns = trimmed(text.substr(close + 1));
    if (returns.starts_with(':')) {
        returns = trimmed(returns.substr(1));
    }
    return subscription(returns) && handlerParam(text.substr(open + 1, close - open - 1));
}

void addName(std::vector<std::string>& names, std::string_view name)
{
    if (std::ranges::find(names, name) == names.end()) {
        names.emplace_back(name);
    }
}

}

EventEntryNames eventEntryNames()
{
    EventEntryNames names;
    for (const Function& function : globals()) {
        if (eventFunction(function)) {
            addName(names.globals, function.name);
        }
    }
    for (const Namespace& space : namespaces()) {
        for (const Function& function : space.functions) {
            if (eventFunction(function)) {
                addName(names.members, function.name);
            }
        }
    }
    for (const Namespace& space : attached()) {
        for (const Function& function : space.functions) {
            if (eventFunction(function)) {
                addName(names.members, function.name);
            }
        }
    }
    for (const Interface& shape : interfaces()) {
        for (const Member& member : shape.members) {
            if (eventMember(member)) {
                addName(names.members, member.name);
            }
        }
    }
    return names;
}

}
