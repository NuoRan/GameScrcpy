#include "Families.h"

namespace gs::bp::detail {

const Family& delegatesFamily()
{
    static const Family family{};
    return family;
}

}
