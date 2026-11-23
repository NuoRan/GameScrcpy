#pragma once

#include <string>
#include <vector>

namespace gs::script {

struct EventEntryNames {
    std::vector<std::string> globals;
    std::vector<std::string> members;
};

[[nodiscard]] EventEntryNames eventEntryNames();

}
