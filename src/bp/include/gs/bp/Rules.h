#pragma once

#include "gs/bp/Asset.h"
#include "gs/bp/Context.h"

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gs::bp {

enum class Severity : std::uint8_t { Error, Warning };

struct Diagnostic {
    Severity severity = Severity::Error;
    std::string code;
    std::string graph;
    std::string node;
    std::string pin;
    std::string text;
    std::vector<std::string> args;
    std::string title;
    std::string pageTitle;
};

enum class Join : std::uint8_t { Refused, Plain, Convert };

struct Connection {
    Join join = Join::Refused;
    std::string reason;
    PinRef from;
    PinRef to;
    std::string fromType;
    std::string toType;
    std::optional<Wire> replaced;
    std::string notice;
};

[[nodiscard]] Connection checkConnection(const Asset& asset, const Graph& graph, const Context& context, const PinRef& a,
                                         const PinRef& b);

struct Analysis {
    std::map<std::string, std::set<std::string>, std::less<>> eventsOf;
    std::set<std::string, std::less<>> reachable;
    std::set<std::pair<std::string, std::string>> maybeUncomputed;
};

[[nodiscard]] Analysis analyse(const Asset& asset, const Graph& graph, const Context& context);
[[nodiscard]] std::vector<Diagnostic> validate(const Asset& asset, const Context& context);
[[nodiscard]] bool hasErrors(const std::vector<Diagnostic>& diagnostics) noexcept;

void nameDiagnostics(const Asset& asset, const Context& context, std::vector<Diagnostic>& diagnostics);

}
