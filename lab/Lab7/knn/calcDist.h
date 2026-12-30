// calcDist.h -- kNN movie recommender, CGRA edition of the HLS lab (Lab 5).
//
// On the board, calcDistancesHW read float ratings from DDR over m_axi and wrote float distances
// back. On the CGRA the same arrays live in the global memory (GM): a GM access costs 2 cycles
// (the LSUs), an SPM access 1 (the AGUs). The CGRA has no floating-point units, so the kernel uses
// fixed point, like Exercise 2 of the lab:
//
//   input   data_hw[m * USERS_NUM + u]  rating of movie m by user u in half stars: rating x 2, one
//           byte, 0..10 (exact: every rating is a multiple of 0.5). Four ratings per 32-bit word.
//   output  dists_hw[m]  Euclidean distance between movie m and movie MOVIE_ID in Q.8 fixed point
//           (8 fractional bits, as ap_ufixed<24,16> in Exercise 2): with
//           S = sum_u (h[MOVIE_ID][u] - h[m][u])^2 in half stars,
//           dists_hw[m] = dist_q8(S) = floor(256 * sqrt(S / 4)).
//
#pragma once

#define MOVIES_NUM 1024
#define USERS_NUM  32
#define ITERATIONS 1024   // host timing loop only
#define MOVIE_ID   0
#define K          10     // recommendations printed by the host run

#if defined(HOST_RUN) && HOST_RUN
#define AS_GM               // host build: ordinary memory
#else
#define AS_GM __attribute__((address_space(1)))   // CGRA build: the global memory
#endif

// floor(sqrt(s)), shift-and-subtract (the CGRA has no divider). Same code on the host and the CGRA,
// so both produce the same bits. dist_table.h gives dist_q8 of every possible S as a table lookup
// (the studio's cgra_sqrt.h).
static inline unsigned isqrt32(unsigned s)
{
	unsigned root = 0, bit = 1u << 30;
	while (bit > s) bit >>= 2;
	while (bit != 0) {
		if (s >= root + bit) {
			s -= root + bit;
			root = (root >> 1) + bit;
		} else {
			root >>= 1;
		}
		bit >>= 2;
	}
	return root;
}

// Q.8 distance from the sum of squared half-star differences S (S <= 32 * 10^2 = 3200):
// sqrt(S / 4) * 256 = sqrt(S * 16384).
#define MAX_SUM_SQ (USERS_NUM * 10 * 10)   // largest S: every user 10 half stars apart
static inline int dist_q8(unsigned sum_sq_halves)
{
	return (int)isqrt32(sum_sq_halves << 14);
}

// The kernel is C (calcDist.c); main.cpp is C++.
#ifdef __cplusplus
extern "C" {
#endif
void calcDistancesHW(const AS_GM unsigned char *data_hw, AS_GM int *dists_hw);
#ifdef __cplusplus
}
#endif
