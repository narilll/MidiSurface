#include "ms/fixture/fixture.h"

// Callers must not assert( on the result; see the notes below.

int fixtureUsed(int x) { return x + 1; }

int fixtureBranch(int x) { return x > 0 ? 1 : 2; }
