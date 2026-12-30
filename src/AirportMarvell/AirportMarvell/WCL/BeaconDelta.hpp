// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stdint.h>
namespace AirportWCL {
struct BeaconDelta {
    uint32_t epoch, rx, missed;
    uint64_t stamp;
    // GET_LOG is cumulative. A new session, restart or stale sample must
    // establish a fresh baseline. Do not infer beacons from elapsed time.
    uint32_t push(uint32_t id, uint64_t when, uint64_t now,
                  uint32_t received, uint32_t lost, uint32_t &scheduled) {
        scheduled = 0;
        if (!id || !when || now < when || now - when > 5000) return 0;
        if (id == epoch && when <= stamp) return 0;
        const uint32_t n = received - rx, m = lost - missed;
        bool good = id == epoch && stamp && when - stamp <= 6500 &&
                    received >= rx && lost >= missed &&
                    n <= 8192 && m <= 8192;
        epoch = id; stamp = when; rx = received; missed = lost;
        if (!good || !n) return 0;
        scheduled = n + m;
        return n;
    }
};
}

