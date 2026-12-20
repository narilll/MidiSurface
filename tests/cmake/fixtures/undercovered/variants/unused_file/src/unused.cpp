// Nothing references this file: the linker drops it from the test executable.
int fixtureNeverLinked(int x)
{
    int a = x + 1;
    if (a > 3) return a;
    int b = a * 2;
    int c = b - 3;
    return c;
}
