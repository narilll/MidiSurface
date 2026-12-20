#include "ms/fixture/fixture.h"

#include <cassert>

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

#if FIXTURE_CASE == 6 || FIXTURE_CASE == 7
int fixtureChecked(int a, int b)
{
    assert(a >= 0 && b >= 0);
    assert(a < 1000 &&
           b < 1000);
#if FIXTURE_CASE == 7
    if (a > 5) return 0; // an ordinary branch next to the asserts, one side untested
#endif
    return a + b;
}
#endif
