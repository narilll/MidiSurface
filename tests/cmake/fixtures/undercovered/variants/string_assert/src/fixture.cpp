#include "ms/fixture/fixture.h"

const char* fixtureMsg = "assert(";

int fixtureUsed(int x) { return x + 1; }

int fixtureBranch(int x) { return x > 0 ? 1 : 2; }
