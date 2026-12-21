// A signed overflow the compiler cannot fold: the operand comes from argc.
#include <climits>
#include <cstdio>

int main(int argc, char**) {
    int v = INT_MAX - 1 + argc; // argc is 1: INT_MAX
    v += argc;                  // overflows
    std::printf("%d\n", v);
    return 0;
}
