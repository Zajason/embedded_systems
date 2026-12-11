// tb_calcDist.cpp -- C testbench, adapted from the SDSoC main.cpp.
//  * sds_alloc / sds_free      -> malloc / free  (the HLS tool models the AXI memory)
//  * sds_clock_counter()       -> std::chrono    (host timing only; HW cycles now come
//                                                  from the C-synthesis / co-sim reports
//                                                  or from the board, see pynq/)
// Returns non-zero when any distance differs by >= 0.001, so C simulation and
// C/RTL co-simulation report PASS/FAIL automatically.
#include <algorithm>
#include <chrono>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "../src/calcDist.h"   // relative includes: no -I flags needed in the config
#include "../src/dataset.h"

#ifndef TB_ITERATIONS
#define TB_ITERATIONS 1   // keep 1 for C/RTL co-simulation; raise for host timing runs
#endif
#define K 10

static void calcDistances(const float *data_in, float *dists)   // software reference
{
	for (int i = 0; i < MOVIES_NUM; i++) {
		float sum = 0.0f, diff = 0.0f;
		for (int j = 0; j < USERS_NUM; j++) {
			diff = data_in[MOVIE_ID * USERS_NUM + j] - data_in[i * USERS_NUM + j];
			sum += diff * diff;
		}
		dists[i] = std::sqrt(sum);
	}
}

static void printRecommendations(const float *dists)
{
	std::vector<int> ids;
	printf("Recommendations for movie with id %d (%s):\n", MOVIE_ID, nameIdMapping[MOVIE_ID]);
	for (int n = 0; n < K; n++) {
		float best = FLT_MAX; int idx = -1;
		for (int j = 0; j < MOVIES_NUM; j++)
			if (dists[j] < best && std::find(ids.begin(), ids.end(), j) == ids.end()) { best = dists[j]; idx = j; }
		ids.push_back(idx);
		printf("  %d. %s, with distance of %g\n", n, nameIdMapping[idx], best);
	}
}

int main()
{
	float *dists_sw = (float *)malloc(MOVIES_NUM * sizeof(float));
	float *data_hw  = (float *)malloc(MOVIES_NUM * USERS_NUM * sizeof(float));
	float *dists_hw = (float *)malloc(MOVIES_NUM * sizeof(float));
	if (!dists_sw || !data_hw || !dists_hw) return 2;
	std::copy(data, data + MOVIES_NUM * USERS_NUM, data_hw);

	using clk = std::chrono::steady_clock;
	auto t0 = clk::now();
	for (int it = 0; it < TB_ITERATIONS; it++) calcDistances(data, dists_sw);
	auto t1 = clk::now();
	for (int it = 0; it < TB_ITERATIONS; it++) calcDistancesHW(data_hw, dists_hw);
	auto t2 = clk::now();

	dists_sw[MOVIE_ID] = FLT_MAX;   // never recommend the input movie
	dists_hw[MOVIE_ID] = FLT_MAX;
	printRecommendations(dists_hw);

	int correct = 0, shown = 0; double max_err = 0.0;
	for (int i = 0; i < MOVIES_NUM; i++) {
		double d = std::fabs((double)dists_sw[i] - (double)dists_hw[i]);
		if (i == MOVIE_ID) d = 0.0;
		max_err = std::max(max_err, d);
		if (d < 0.001) correct++;
		else if (shown++ < 10) printf("dists[%d]: sw=%f hw=%f\n", i, dists_sw[i], dists_hw[i]);
	}
	double sw_us = std::chrono::duration<double, std::micro>(t1 - t0).count() / TB_ITERATIONS;
	double hw_us = std::chrono::duration<double, std::micro>(t2 - t1).count() / TB_ITERATIONS;
	printf("Host time per call: reference %.1f us, kernel C model %.1f us (not hardware time)\n", sw_us, hw_us);
	printf("Correct = %d, Score = %f, MaxAbsError = %g\n", correct, (float)correct / MOVIES_NUM, max_err);

	free(dists_sw); free(data_hw); free(dists_hw);
	return (correct == MOVIES_NUM) ? 0 : 1;
}
