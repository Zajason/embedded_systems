#ifndef _SW_REFERENCE_H_
#define _SW_REFERENCE_H_

// Floating-point software model of the generator (golden reference).
// Shared by the HLS testbench and the standalone A53 application.

#include <math.h>
#include "software_weight_definitions.h"   // W1_sw[30][392], W2_sw[50][30], W3_sw[392][50]

#define SW_N1 392
#define SW_M1 30
#define SW_N2 30
#define SW_M2 50
#define SW_N3 50
#define SW_M3 392

static inline float sw_relu(float v) { return (v < 0.0f) ? 0.0f : v; }

static void sw_forward_propagation(const float *input, float *output)
{
	float layer_1_out[SW_M1];
	float layer_2_out[SW_M2];

	for (int i = 0; i < SW_M1; i++) {
		float acc = 0.0f;
		for (int j = 0; j < SW_N1; j++)
			acc += input[j] * W1_sw[i][j];
		layer_1_out[i] = sw_relu(acc);
	}

	for (int i = 0; i < SW_M2; i++) {
		float acc = 0.0f;
		for (int j = 0; j < SW_N2; j++)
			acc += layer_1_out[j] * W2_sw[i][j];
		layer_2_out[i] = sw_relu(acc);
	}

	for (int i = 0; i < SW_M3; i++) {
		float acc = 0.0f;
		for (int j = 0; j < SW_N3; j++)
			acc += layer_2_out[j] * W3_sw[i][j];
		output[i] = tanhf(acc);
	}
}

// Quality metrics, identical to the ones of the Jupyter notebook:
// pixels are mapped from [-1, 1] to integers in [0, 255] before comparing.
static inline int to_u8(float v) { return (int)(v * 127.5f + 127.5f); }

typedef struct {
	int    max_err;   // max |sw - hw| in 0..255 units
	double mse;       // mean squared error in 0..255 units
	double psnr;      // dB (100 when identical, as in the notebook)
} quality_t;

static quality_t compare_outputs(const float *ref, const float *dut, long n)
{
	quality_t q = {0, 0.0, 100.0};
	double acc = 0.0;
	for (long k = 0; k < n; k++) {
		int d = to_u8(ref[k]) - to_u8(dut[k]);
		if (d < 0) d = -d;
		if (d > q.max_err) q.max_err = d;
		acc += (double)d * (double)d;
	}
	q.mse = acc / (double)n;
	if (q.mse > 0.0)
		q.psnr = 20.0 * log10(255.0 / sqrt(q.mse));
	return q;
}

#endif
