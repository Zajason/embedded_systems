// calcDist.cpp -- hardware kernel (top function: calcDistancesHW)
// Q4: faster than Q2 by changing the architecture and the clock, not only directives.
//
// After Q1C/Q2 the kernel is limited by memory, not by arithmetic: of ~9.6k cycles,
// 8192 are the load of 128 KB through one 128-bit AXI port, and the distance loop only
// starts after the whole 1 Mbit buffer is full. Q4 therefore:
//   1. Streams: each 128-bit beat (4 ratings) goes straight into the distance datapath,
//      so loading and computing overlap and the 32x1024 on-chip buffer disappears
//      (no BRAM for data, 8,535 cycles instead of 9,556 for Q2).
//   2. Keeps the exact 12-bit fixed-point datapath of Q2 (short, fast adders: it closes
//      timing at a much higher clock than the float version).
//   3. Runs at 250 MHz (clock=4ns in hls_config.cfg, PL0 = 250 MHz in Vivado) instead of
//      100 MHz: the same number of cycles takes 2.5x less time.
// Interface and top-function signature are unchanged, so host/main.cpp is unchanged.

#include <math.h>
#include "calcDist.h"

#define BEAT 4                                        // floats per 128-bit AXI beat
#define BEATS_PER_MOVIE (USERS_NUM / BEAT)            // 8
#define TOTAL_BEATS (MOVIES_NUM * BEATS_PER_MOVIE)    // 8192

static DTYPE1 absdiff(DTYPE1 a, DTYPE1 b)
{
#pragma HLS INLINE
	return (a > b) ? (DTYPE1)(a - b) : (DTYPE1)(b - a);
}

void calcDistancesHW(float *data_hw, float *dists_hw)
{

//  the depth below fixes that so C/RTL co-simulation transfers the whole array)
#pragma HLS INTERFACE mode=m_axi port=data_hw  offset=slave bundle=gmem depth=32768 max_widen_bitwidth=128
#pragma HLS INTERFACE mode=m_axi port=dists_hw offset=slave bundle=gmem depth=1024  max_widen_bitwidth=128
#pragma HLS INTERFACE mode=s_axilite port=return

	DTYPE1 movie_tmp[USERS_NUM];
#pragma HLS ARRAY_PARTITION variable=movie_tmp type=complete dim=1
	float dists_hw_tmp[MOVIES_NUM];
#pragma HLS ARRAY_PARTITION variable=dists_hw_tmp type=cyclic factor=4 dim=1

	// Row of the query movie first (8 beats): it is needed by every distance.
LOAD_MOVIE_TMP:
	for (int j = 0; j < USERS_NUM; j++) {
#pragma HLS PIPELINE II=1
#pragma HLS UNROLL factor=4
		movie_tmp[j] = data_hw[MOVIE_ID * USERS_NUM + j];
	}

	// One beat per cycle: 4 squared differences are added to the running sum of the
	// current movie; after its 8th beat the movie's distance is ready.
	DTYPE1 sum = 0;
STREAM_DISTS:
	for (int k = 0; k < TOTAL_BEATS; k++) {
#pragma HLS PIPELINE II=1
		int movie = k / BEATS_PER_MOVIE;
		int beat  = k % BEATS_PER_MOVIE;
		DTYPE1 part = 0;
	BEAT_USERS:
		for (int u = 0; u < BEAT; u++) {
			DTYPE1 r = data_hw[k * BEAT + u];
			DTYPE1 d = absdiff(r, movie_tmp[beat * BEAT + u]);
			part += d * d;
		}
		sum = (beat == 0) ? part : (DTYPE1)(sum + part);
		if (beat == BEATS_PER_MOVIE - 1)
			dists_hw_tmp[movie] = sqrt(sum.to_float());
	}

WRITE_DISTS:
	for (int i = 0; i < MOVIES_NUM; i++) {
#pragma HLS PIPELINE II=1
#pragma HLS UNROLL factor=4
		dists_hw[i] = dists_hw_tmp[i];
	}
}
