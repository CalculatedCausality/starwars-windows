// Run with check_clones.py motion.
#include <assert.h>
#include <limits.h>
#include "common.h"
#include "clones/motion_math.h"

int main(void) {
    for (int from = 0; from < 4096; ++from) {
        for (int to = 0; to < 4096; ++to) {
            int delta = computeShortestAngleDelta(from, to);
            assert(delta >= -2048 && delta <= 2048);
            assert(((from + delta) & 4095) == to);
            if (delta == 2048 || delta == -2048) assert(delta == to - from);
        }
    }
    assert(computeShortestAngleDelta(-1, 4097) == 2);
    assert(computeShortestAngleDelta(INT_MIN, INT_MAX) == -1);
    assert(computeShortestAngleDelta(4096, -2048) == 2048);

    // Snap at two units and round negative steps down, including across zero.
    assert(smoothTowardTarget(4096, 12, 10) == 10);
    assert(smoothTowardTarget(4096, 8, 10) == 10);
    assert(smoothTowardTarget(2048, 13, 10) == 11);
    assert(smoothTowardTarget(2048, 7, 10) == 8);
    assert(smoothTowardTarget(819, 0, 100) == 80);
    assert(smoothTowardTarget(0, -1024, 10) == 10);
    // Wrap to 32 bits before the fixed-point shift.
    assert(smoothTowardTarget(4096, 524288, 0) == -524288);
    assert(smoothTowardTarget(4096, INT_MAX, INT_MIN) == INT_MIN);
    assert(smoothTowardTarget(4096, INT_MIN + 2, INT_MAX) == INT_MIN + 2);
}
