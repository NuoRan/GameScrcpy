#include "Families.h"

namespace gs::bp::detail {

const Family& makeFamily()
{
    static const Family family{};
    return family;
}

}
