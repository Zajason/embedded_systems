/* cgra_sqrt.h -- integer square roots for the CGRA, which has no divider and no floating point.
 *
 *   cgra_isqrt32(x)       floor(sqrt(x)) for any 32-bit x. Shift and subtract: 16 rounds, a few
 *                         hundred cycles, no memory.
 *   cgra_sqrt_q7(n)       floor(128 * sqrt(n)) for n = 0..CGRA_SQRT_LUT_MAX (3200): one table
 *                         load. The square root with 7 fractional bits; cgra_sqrt_q7(n) >> 7 is
 *                         floor(sqrt(n)).
 *
 * The table (cgra_sqrt_lut.h, 3201 ints, 12.5 KiB) trades memory for time. It lives in the SPM; to
 * keep it in the global memory instead (no SPM, a 2-cycle load per lookup), #define CGRA_SQRT_LUT_AS
 * AS_GM before including this header. Its range fits the kNN exercise (S <= 3200, where
 * dist_q8(S) = cgra_sqrt_q7(S)).
 */
#pragma once

#include "cgra_sqrt_lut.h"

static inline unsigned cgra_isqrt32(unsigned x)
{
	unsigned root = 0, bit = 1u << 30;
	while (bit > x) bit >>= 2;
	while (bit != 0) {
		if (x >= root + bit) {
			x -= root + bit;
			root = (root >> 1) + bit;
		} else {
			root >>= 1;
		}
		bit >>= 2;
	}
	return root;
}

/* n must be <= CGRA_SQRT_LUT_MAX: there is no range check (it would cost a compare per call). */
static inline int cgra_sqrt_q7(unsigned n)
{
	return cgra_sqrt_lut[n];
}
