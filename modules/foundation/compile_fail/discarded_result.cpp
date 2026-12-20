// Must NOT compile: a discarded Result is an error (ARCHITECTURE.md §11, [[nodiscard]] + -Werror).
#include "ms/foundation/Result.h"

ms::foundation::Result<int> compute() { return 1; }

void caller() { compute(); }
