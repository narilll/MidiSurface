// the exported include path and definition reach consumers of ms_fixture_a
#include <fake.h>
static_assert(FAKE_DEF == 7 && FAKE_HDR == 1);
