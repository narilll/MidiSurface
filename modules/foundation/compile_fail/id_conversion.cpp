// Must NOT compile: ids of different tags are different types (T-010 AC2).
#include "ms/foundation/Id.h"

// NOLINTBEGIN(misc-use-internal-linkage): the fixture must fail for the assignment only
struct A {};
struct B {};

void assign(ms::foundation::Id<A>& a, const ms::foundation::Id<B>& b) { a = b; }
// NOLINTEND(misc-use-internal-linkage)
