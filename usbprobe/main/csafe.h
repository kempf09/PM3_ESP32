// THROWAWAY. CSAFE framing and decoding for the PM3 USB test. Plain C, also compiled on a PC by test.c.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define CSAFE_MAX 120  // payload of USB report 2

// F1 | contents + XOR checksum, with F0-F3 written as F3 00-03 | F2. Returns 0 if it does not fit.
static inline size_t csafe_build(const uint8_t *cmd, size_t n, uint8_t *out, size_t cap) {
    size_t o = 0;
    uint8_t sum = 0;
    if (cap < 1) return 0;
    out[o++] = 0xF1;
    for (size_t i = 0; i <= n; i++) {
        uint8_t b = i < n ? cmd[i] : sum;
        sum ^= b;
        bool stuff = b >= 0xF0 && b <= 0xF3;
        if (o + (stuff ? 2 : 1) + 1 > cap) return 0;
        if (stuff) { out[o++] = 0xF3; b &= 0x03; }
        out[o++] = b;
    }
    out[o++] = 0xF2;
    return o;
}

// Finds one standard frame in `in`. Writes status byte + reply blocks to `out` (at least `len` bytes).
// Returns their length, or -1 (no complete frame) or -2 (bad checksum).
// The Concept2 examples leave the status byte out of the checksum. Known drivers include it. Accept both.
static inline int csafe_unpack(const uint8_t *in, size_t len, uint8_t *out) {
    size_t i = 0, o = 0;
    uint8_t sum = 0;
    while (i < len && in[i] != 0xF1) i++;
    for (i++; i < len && in[i] != 0xF2; i++) {
        uint8_t b = in[i];
        if (b == 0xF3) {
            if (++i >= len) return -1;
            b = 0xF0 | (in[i] & 0x03);
        }
        out[o++] = b;
        sum ^= b;
    }
    if (i >= len || o < 2) return -1;
    return sum == 0 || sum == out[0] ? (int)o - 1 : -2;
}

// -1 = the PM3 has not sent this value.
typedef struct {
    int status, time_s, dist_m, kcal, pace_s_per_km, spm, watts, hr;
    int state, stroke, type, drag, interval_type, interval_count, rest_s;
    int disp_time_cs, disp_dist_dm;  // values on the PM3 screen, 0.01 s and 0.1 m
} pm_t;

static inline uint32_t csafe_le(const uint8_t *p, int n) {
    uint32_t v = 0;
    while (n-- > 0) v = v << 8 | p[n];
    return v;
}

static inline void csafe_blocks(const uint8_t *p, int len, bool pm, pm_t *m) {
    for (int i = 0; i + 2 <= len;) {
        uint8_t id = p[i], n = p[i + 1];
        const uint8_t *d = p + i + 2;
        i += 2 + n;
        if (i > len) return;  // truncated
        if (!pm) switch (id) {
            case 0x1A: csafe_blocks(d, n, true, m); break;
            case 0xA0: if (n >= 3) m->time_s = d[0] * 3600 + d[1] * 60 + d[2]; break;
            case 0xA1: if (n >= 2) m->dist_m = csafe_le(d, 2); break;
            case 0xA3: if (n >= 2) m->kcal = csafe_le(d, 2); break;
            case 0xA6: if (n >= 2) m->pace_s_per_km = csafe_le(d, 2); break;
            case 0xA7: if (n >= 2) m->spm = csafe_le(d, 2); break;
            case 0xB0: if (n >= 1) m->hr = d[0]; break;
            case 0xB4: if (n >= 2) m->watts = csafe_le(d, 2); break;
        } else switch (id) {
            case 0x8D: if (n >= 1) m->state = d[0]; break;
            case 0xBF: if (n >= 1) m->stroke = d[0]; break;
            case 0x89: if (n >= 1) m->type = d[0]; break;
            case 0xC1: if (n >= 1) m->drag = d[0]; break;
            case 0x8E: if (n >= 1) m->interval_type = d[0]; break;
            case 0x9F: if (n >= 1) m->interval_count = d[0]; break;
            case 0xCF: if (n >= 2) m->rest_s = csafe_le(d, 2); break;
            case 0xA0: if (n >= 5) m->disp_time_cs = csafe_le(d, 4) + d[4]; break;
            case 0xA3: if (n >= 5) m->disp_dist_dm = csafe_le(d, 4) + d[4]; break;
        }
    }
}

static inline void csafe_decode(const uint8_t *c, int len, pm_t *m) {
    if (len < 1) return;
    m->status = c[0];
    csafe_blocks(c + 1, len - 1, false, m);
}
