// dist_table.h -- dist_q8(S) as one table lookup instead of the bit-by-bit square root.
//
// dist_q8(S) = floor(256 * sqrt(S / 4)) = floor(128 * sqrt(S)): the square root with 7 fractional
// bits, which is the studio's square-root table, cgra_sqrt_lut in cgra_sqrt.h (lib/), for every S
// in 0..3200. dist_q8_table[S] == dist_q8(S). The table takes 12.5 KiB of the SPM.
#pragma once

#include "calcDist.h"
#include "cgra_sqrt.h"

#if CGRA_SQRT_LUT_MAX < MAX_SUM_SQ || CGRA_SQRT_LUT_FRAC_BITS != 7
#error "cgra_sqrt_lut must cover S = 0..MAX_SUM_SQ with 7 fractional bits"
#endif

#define dist_q8_table cgra_sqrt_lut
