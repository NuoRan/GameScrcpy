#include "Families.h"

namespace gs::bp::detail {

const Family& mathFamily()
{
    static const Family family{};
    return family;
}

}
