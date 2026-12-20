#pragma once

int fixtureUsed(int x);
int fixtureBranch(int x);

#if FIXTURE_CASE == 6 || FIXTURE_CASE == 7
int fixtureChecked(int a, int b);
#endif
