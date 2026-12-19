// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>

#ifndef RTBT_OMIT_EMPTY_CONFIG
#define RTBT_OMIT_EMPTY_CONFIG 0
#endif

namespace RTBT {
// Only the six-byte, zero-payload Realtek config on the tested USB adapter.
// Never discard calibration data, a mandatory resource or an unknown format.
inline bool omitConfig(uint16_t vid, uint16_t pid, uint8_t rom, int project,
                       bool required, const uint8_t *cfg, uint32_t length)
{
    return RTBT_OMIT_EMPTY_CONFIG && vid == 0x0bda && pid == 0xc822 &&
           rom == 3 && project == 13 && !required && cfg && length == 6 &&
           cfg[0] == 0x55 && cfg[1] == 0xab && cfg[2] == 0x23 &&
           cfg[3] == 0x87 && cfg[4] == 0 && cfg[5] == 0;
}
}
