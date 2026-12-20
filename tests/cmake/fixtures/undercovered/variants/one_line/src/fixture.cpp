#include "ms/fixture/fixture.h"

#include <cassert>

int fixtureUsed(int x) { return x + 1; }

int fixtureBranch(int x) { assert(x != 99); return x > 0 ? 1 : 2; }
