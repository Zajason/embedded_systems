// calcDist.cpp -- hardware kernel (top function: calcDistancesHW)
// Q1C: same C code as the baseline, plus HLS directives. This is design point
// d08_ii1_load4_write4 of the Q1D exploration (dse/d08_ii1_load4_write4.dir), written
// as pragmas so the file can be handed in. Every loop is pipelined with II=1:
//   LOAD   8192 iterations, 4 floats (one 128-bit AXI beat) per iteration
//   COMPUTE 1024 iterations, one movie (all 32 users in parallel) per cycle
//   WRITE   256 iterations, 4 distances per beat

#include <math.h>
#include "calcDist.h"

void calcDistancesHW(float *data_hw, float *dists_hw)
{

//  the depth below fixes that so C/RTL co-simulation transfers the whole array)
#pragma HLS INTERFACE mode=m_axi port=data_hw  offset=slave bundle=gmem depth=32768 max_widen_bitwidth=128
#pragma HLS INTERFACE mode=m_axi port=dists_hw offset=slave bundle=gmem depth=1024  max_widen_bitwidth=128
#pragma HLS INTERFACE mode=s_axilite port=return

	float data_hw_tmp[MOVIES_NUM][USERS_NUM];
	float movie_tmp[USERS_NUM];
	float dists_hw_tmp[MOVIES_NUM];
	// One BRAM bank per user column: COMPUTE reads a whole row (32 values) per cycle.
#pragma HLS ARRAY_PARTITION variable=data_hw_tmp  type=complete dim=2
	// The query movie's row lives in registers.
#pragma HLS ARRAY_PARTITION variable=movie_tmp    type=complete dim=1
	// 4 banks so WRITE can read 4 distances per cycle.
#pragma HLS ARRAY_PARTITION variable=dists_hw_tmp type=cyclic factor=4 dim=1

LOAD_DATA_HW_TMP:
	for (int i = 0; i < MOVIES_NUM; i++) {
	LOAD_DATA_USERS:
		for (int j = 0; j < USERS_NUM; j++) {
#pragma HLS PIPELINE II=1
#pragma HLS UNROLL factor=4
			data_hw_tmp[i][j] = data_hw[i * USERS_NUM + j];
		}
	}

LOAD_MOVIE_TMP:
	for (int i = 0; i < USERS_NUM; i++){
#pragma HLS PIPELINE II=1
		movie_tmp[i] = data_hw_tmp[MOVIE_ID][i];
	}

COMPUTE_DISTS:
	for (int i = 0; i < MOVIES_NUM; i++) {
		// Pipelining this loop fully unrolls COMPUTE_USERS: 32 subtractors,
		// 32 multipliers and an adder chain, a new movie every cycle.
#pragma HLS PIPELINE II=1
		float sum = 0.0, diff = 0.0;
	COMPUTE_USERS:
		for (int j = 0; j < USERS_NUM; j++){
			diff = data_hw_tmp[i][j] - movie_tmp[j];
			sum += diff * diff;
		}
		dists_hw_tmp[i] = sqrt(sum);
	}

WRITE_DISTS:
	for (int i = 0; i < MOVIES_NUM; i++) {
#pragma HLS PIPELINE II=1
#pragma HLS UNROLL factor=4
		dists_hw[i] = dists_hw_tmp[i];
	}
}
