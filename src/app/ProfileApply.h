#pragma once

#include <QString>

namespace gs::app {

struct ProfileApplyResult {
    bool ok = false;
    QString previous;
};

}