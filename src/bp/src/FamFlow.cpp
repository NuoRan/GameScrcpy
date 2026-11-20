#include "Families.h"

namespace gs::bp::detail {

const Family& flowFamily()
{
    static const Family family{};
    return family;
}

}
