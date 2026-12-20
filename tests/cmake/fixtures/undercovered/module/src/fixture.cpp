#include "ms/fixture/fixture.h"

int fixtureUsed(int x) { return x + 1; }

int fixtureBranch(int x) { return x > 0 ? 1 : 2; }

#if FIXTURE_CASE == 1
// Nothing calls this: every line of it is untested.
int fixtureUnused(int x)
{
    int a = x + 1;
    int b = a * 2;
    int c = b - 3;
    int d = c / 4;
    int e = d + a;
    int f = e * b;
    int g = f - c;
    int h = g + d;
    return h + e;
}
#endif
