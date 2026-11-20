#include "Families.h"

namespace gs::bp::detail {

const Family& collectionsFamily()
{
    static const Family family{};
    return family;
}

}
