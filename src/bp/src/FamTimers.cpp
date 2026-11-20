#include "Families.h"

namespace gs::bp::detail {

const Family& timersFamily()
{
    static const Family family{};
    return family;
}

}
