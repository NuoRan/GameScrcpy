#include "Families.h"

namespace gs::bp::detail {

const Family& validFamily()
{
    static const Family family{};
    return family;
}

}
