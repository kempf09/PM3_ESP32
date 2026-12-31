// PC self-check: cc -Wall -Wextra -fsanitize=address,undefined test.c -o t && ./t
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "csafe.h"

int main(void) {
    uint8_t out[256], c[256];
    // Example from the Concept2 specification: work time 2:30.85.
    const uint8_t cmd[] = {0x1A, 0x01, 0xA0}, want[] = {0xF1, 0x1A, 0x01, 0xA0, 0xBB, 0xF2};
    assert(csafe_build(cmd, 3, out, sizeof out) == 6 && !memcmp(out, want, 6));
    const uint8_t reply[] = {0xF1, 0x81, 0x1A, 0x07, 0xA0, 0x05, 0x98, 0x3A, 0, 0, 0x55, 0x4F, 0xF2, 0, 0};
    pm_t m;
    memset(&m, 0xFF, sizeof m);
    int n = csafe_unpack(reply, sizeof reply, c);
    assert(n == 10);
    csafe_decode(c, n, &m);
    assert(m.disp_time_cs == 15085 && m.status == 0x81 && m.time_s == -1);

    // Every byte value survives stuffing, also in the checksum.
    for (int a = 0; a < 256; a++) for (int b = 0; b < 256; b++) {
        uint8_t in[2] = {a, b};
        size_t l = csafe_build(in, 2, out, sizeof out);
        assert(csafe_unpack(out, l, c) == 2 && c[0] == a && c[1] == b);
    }

    // Standard values: 0:02:05, 500 m, pace 240 s/km, 150 W.
    const uint8_t body[] = {0x01, 0xA0, 3, 0, 2, 5, 0xA1, 3, 0xF4, 0x01, 36, 0xA6, 3, 240, 0, 57, 0xB4, 3, 150, 0, 88};
    n = csafe_unpack(out, csafe_build(body, sizeof body, out, sizeof out), c);
    csafe_decode(c, n, &m);
    assert(m.time_s == 125 && m.dist_m == 500 && m.pace_s_per_km == 240 && m.watts == 150);

    // Damaged, cut and empty input.
    size_t l = csafe_build(body, sizeof body, out, sizeof out);
    out[3] ^= 0x10;
    assert(csafe_unpack(out, l, c) == -2);
    assert(csafe_unpack(out, l - 1, c) == -1 && csafe_unpack(out, 0, c) == -1);
    assert(csafe_build(body, sizeof body, out, 10) == 0);
    memset(&m, 0xFF, sizeof m);
    csafe_decode(body, 4, &m);  // block says 3 bytes, but only 1 is there
    assert(m.time_s == -1);
    puts("csafe self-check OK");
}
