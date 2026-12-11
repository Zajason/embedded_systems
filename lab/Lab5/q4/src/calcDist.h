// calcDist.h -- Lab 5 (KNN movie recommender)
// Vitis Unified IDE 2026.2 HLS component flow, part xczu3eg-sfvc784-2-e (AUP-ZU3).
#pragma once

#define MOVIES_NUM 1024
#define USERS_NUM  32
#define ITERATIONS 1024   // used only by the on-board / host timing loop
#define MOVIE_ID   0

// ---- Exercise 2: fixed-point datapath --------------------------------------

#include <ap_fixed.h>

// One type holds the ratings, |differences|, their squares and the running sum.
//   ratings and |diff|  : 0 .. 5 in steps of 0.5     -> 1 fractional bit
//   diff^2              : multiples of 0.25 (0.5^2)  -> 2 fractional bits
//   sum of 32 squares   : at most 32 * 5^2 = 800     -> 10 integer bits (2^10 = 1024)
// So ap_ufixed<12,10> holds every intermediate value exactly: the sum, and therefore
// sqrt(sum), is bit-identical to the float version. Fewer bits lose precision
// (DEC_BITS=1 rounds the .25 of each square) or overflow (INT_BITS=9 wraps above 512).
#define INT_BITS 10
#define DEC_BITS 2
typedef ap_ufixed<INT_BITS + DEC_BITS, INT_BITS, AP_RND> DTYPE1;


void calcDistancesHW(float *data_hw, float *dists_hw);
