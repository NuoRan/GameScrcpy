#include "Families.h"

namespace gs::bp::detail {

const Family& compareFamily()
{
    static const Family family{};
    return family;
}

}
