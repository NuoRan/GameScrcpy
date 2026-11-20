#include "Families.h"

namespace gs::bp::detail {

const Family& objectsFamily()
{
    static const Family family{};
    return family;
}

}
