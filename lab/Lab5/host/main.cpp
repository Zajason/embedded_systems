// main.cpp -- PS application (bare metal, Cortex-A53) for the kNN accelerator.
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "xparameters.h"
#include "xil_cache.h"
#include "xil_printf.h"
#include "xstatus.h"
#if __has_include("xiltimer.h")
#include "xiltimer.h"   // Vitis Unified (SDT) BSP: XTime, XTime_GetTime, COUNTS_PER_SECOND
#else
#include "xtime_l.h"    // classic Vitis BSP
#endif
#include "xcalcdistanceshw.h"   // HLS-generated driver (in the BSP once the IP is in the XSA)

#include "calcDist.h"
#include "dataset.h"

// Base address of the accelerator's s_axi_control port (from xparameters.h).
#if defined(XPAR_XCALCDISTANCESHW_0_BASEADDR)
#define KNN_BASEADDR XPAR_XCALCDISTANCESHW_0_BASEADDR
#elif defined(XPAR_CALCDISTANCESHW_0_BASEADDR)
#define KNN_BASEADDR XPAR_CALCDISTANCESHW_0_BASEADDR
#else
#define KNN_BASEADDR 0xA0000000UL   // fallback: copy the value from Vivado's Address Editor
#endif

#define K 10

static XCalcdistanceshw knn;   // driver instance

// Buffers shared with the PL: static (the default bare-metal heap is tiny) and
// aligned to the 64-byte cache line so cache maintenance never touches neighbours.
static float data_hw[MOVIES_NUM * USERS_NUM] __attribute__((aligned(64)));
static float dists_hw[MOVIES_NUM]            __attribute__((aligned(64)));
static float dists_sw[MOVIES_NUM];

// ---------------------------------------------------------------- software version
static void calcDistances(const float *data_in, float *dists)
{
	for (int i = 0; i < MOVIES_NUM; i++) {
		float sum = 0.0f, diff = 0.0f;
		for (int j = 0; j < USERS_NUM; j++) {
			diff = data_in[MOVIE_ID * USERS_NUM + j] - data_in[i * USERS_NUM + j];
			sum += diff * diff;
		}
		dists[i] = sqrtf(sum);
	}
}

// ---------------------------------------------------------------- hardware version
void calcDistancesHW(float *data_in, float *dists)
{
	Xil_DCacheFlushRange((UINTPTR)data_in, MOVIES_NUM * USERS_NUM * sizeof(float)); // input -> DDR
	Xil_DCacheFlushRange((UINTPTR)dists, MOVIES_NUM * sizeof(float));               // no dirty lines over the output

	XCalcdistanceshw_Set_data_hw(&knn, (u64)(UINTPTR)data_in);   // physical = virtual on bare metal
	XCalcdistanceshw_Set_dists_hw(&knn, (u64)(UINTPTR)dists);
	XCalcdistanceshw_Start(&knn);
	while (!XCalcdistanceshw_IsDone(&knn)) { }

	Xil_DCacheInvalidateRange((UINTPTR)dists, MOVIES_NUM * sizeof(float));          // DDR -> CPU
}

static void printRecommendations(const float *dists)
{
	int ids[K];
	printf("Recommendations for movie with id %d (%s):\n", MOVIE_ID, nameIdMapping[MOVIE_ID]);
	for (int n = 0; n < K; n++) {
		float best = FLT_MAX; int idx = -1;
		for (int j = 0; j < MOVIES_NUM; j++) {
			bool used = false;
			for (int m = 0; m < n; m++) used |= (ids[m] == j);
			if (!used && dists[j] < best) { best = dists[j]; idx = j; }
		}
		ids[n] = idx;
		printf("  %d. %s, with distance of %f\n", n, nameIdMapping[idx], best);
	}
}

static double to_us(XTime t) { return 1e6 * (double)t / (double)COUNTS_PER_SECOND; }

int main()
{
	printf("\n=== kNN on AUP-ZU3: %d iterations ===\n", ITERATIONS);

	if (XCalcdistanceshw_Initialize(&knn, KNN_BASEADDR) != XST_SUCCESS) {
		printf("Driver init failed at 0x%lx - check KNN_BASEADDR\n", (unsigned long)KNN_BASEADDR);
		return -1;
	}
	memcpy(data_hw, data, sizeof(data_hw));

	XTime t0, t1;
	XTime_GetTime(&t0);
	for (int it = 0; it < ITERATIONS; it++) calcDistances(data, dists_sw);
	XTime_GetTime(&t1);
	double sw_us = to_us(t1 - t0);

	XTime_GetTime(&t0);
	for (int it = 0; it < ITERATIONS; it++) calcDistancesHW(data_hw, dists_hw);
	XTime_GetTime(&t1);
	double hw_us = to_us(t1 - t0);

	dists_sw[MOVIE_ID] = FLT_MAX;   // never recommend the query movie itself
	dists_hw[MOVIE_ID] = FLT_MAX;
	printRecommendations(dists_hw);

	int correct = 0;
	for (int i = 0; i < MOVIES_NUM; i++)
		if (i == MOVIE_ID || fabsf(dists_sw[i] - dists_hw[i]) < 0.001f) correct++;

	printf("SW total: %.1f us  (%.2f us per call)\n", sw_us, sw_us / ITERATIONS);
	printf("HW total: %.1f us  (%.2f us per call)\n", hw_us, hw_us / ITERATIONS);
	printf("Speedup : %.2fx\n", sw_us / hw_us);
	printf("Correct = %d, Score = %f\n", correct, (float)correct / MOVIES_NUM);
	return 0;
}
