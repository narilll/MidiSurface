#pragma once

int fixtureUsed(int x);
int fixtureBranch(int x);

#if FIXTURE_CASE == 6 || FIXTURE_CASE == 7
int fixtureChecked(int a, int b);
#endif

#if FIXTURE_CASE == 8 || FIXTURE_CASE == 9
// clang maps a defaulted hidden-friend comparison to one branch per member whose false side is
// "Folded" (it has no counter, so no test can reach it)
struct FixturePair {
    int a;
    int b;
    friend bool operator==(const FixturePair&, const FixturePair&) = default;
};
#endif

#if FIXTURE_CASE == 10
// each instantiation folds the other side; pick<2> is instantiated but never runs
template <int N> int pick(int x) { if (N > 1) { return x; } return -x; }
#endif
