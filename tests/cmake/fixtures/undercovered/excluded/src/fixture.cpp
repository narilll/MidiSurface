#include "ms/fixture/fixture.h"

int fixtureUsed(int x) { return x + 1; }

// coverage-exclude: the other side cannot be reached from a test
int fixtureBranch(int x) { return x > 0 ? 1 : 2; }
// coverage-exclude-end
