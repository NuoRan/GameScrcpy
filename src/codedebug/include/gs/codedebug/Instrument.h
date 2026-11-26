#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace gs::codedebug {

struct Probe {
    std::string position;
    std::string kind;
    bool async = false;
};

struct Instrumented {
    std::string javascript;
    std::vector<Probe> probes;
    std::vector<std::string> problems;
};

struct EventEntries {
    std::span<const std::string> globals;
    std::span<const std::string> members;
};

[[nodiscard]] Instrumented instrument(std::string_view typescript, const EventEntries& events, bool namedSteps = false);

}
