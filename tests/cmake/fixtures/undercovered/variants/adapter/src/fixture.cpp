#include "ms/fixture/fixture.h"

int fixtureUsed(int x) { return x + 1; }

int fixtureBranch(int x) { return x > 0 ? 1 : 2; }
