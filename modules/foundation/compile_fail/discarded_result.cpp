// Must NOT compile: a discarded Result is an error (ARCHITECTURE.md §11, [[nodiscard]] + -Werror).
#include "ms/foundation/Result.h"

static ms::foundation::Result<int> compute() { return 1; }

static void caller() { compute(); }
