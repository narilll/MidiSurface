#include "ms/fixture/fixture.h"

#include <cassert>

int fixtureUsed(int x)
{
    assert(x < 1'000);
    return x + 1;
}

int fixtureBranch(int x) { return x > 0 ? 1 : 2; }
