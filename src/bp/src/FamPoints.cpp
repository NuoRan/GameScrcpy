#include "Families.h"

namespace gs::bp::detail {

const Family& pointsFamily()
{
    static const Family family{};
    return family;
}

}
