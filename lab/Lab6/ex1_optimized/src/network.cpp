#include "network.h"
#include "weight_definitions.h"
#include "tanh_lut.h"

// ---------------------------------------------------------------------------
// Optimized generator (Exercise 1C). Same arithmetic as the baseline, operation
// for operation, so the output is bit-identical to it; only the schedule changes.
//
//   layer_1 : reads the input pixels straight from DDR, 4 per cycle (one 128-bit
//             AXI beat), and does their 4 x 30 = 120 multiply-adds in the same
//             cycle (outer loop pipelined II=1 and unrolled x4, inner loop fully
//             unrolled). The separate read_input loop and xbuf are gone, so the
//             transfer of x overlaps the first layer.
//   layer_2 : one neuron per cycle (outer loop pipelined II=1, its 30 products
//             summed by an adder tree; fixed-point adds are exact, so the order
//             does not change the result).
//   layer_3 : four generated pixels per cycle (4 x 50 products, 4 tanh look-ups),
//             written straight to DDR (one 128-bit beat per cycle), so the output
//             transfer overlaps the last layer. HLS builds the tanh table as a
//             multi-port ROM (rom_np) for the 4 look-ups per cycle.
//
// Both ends are now limited by the AXI port (one 128-bit beat per cycle, 98 beats per
// image each way); layer_2 (50 cycles) sits in between.
// ARRAY_PARTITION splits the weights into banks so that every multiplication of a
// cycle gets its weight in parallel (each bank is a dual-port ROM: two reads per cycle,
// hence the extra cyclic factor 2 on the dimension that is unrolled by 4).
// The INTERFACE pragmas are unchanged (the host code and the notebook rely on them).
// ---------------------------------------------------------------------------

static l_quantized_type relu_hw(l_quantized_type res)
{
	if (res < 0)
		return 0;
	return res;
}

static l_quantized_type tanh_hw(l_quantized_type res)
{
	if (res >= 2)
		return 1;
	else if (res < -2)
		return -1;
	else
	{
		ap_int<BITS + 2> i = res.range();   // keep the bits that index the LUT
		return tanh_vals[(BITS_EXP / 2) + i.to_int()];
	}
}

void forward_propagation(const float x[N1], float y[M3])
{
#pragma HLS INTERFACE mode=m_axi     port=x offset=slave bundle=gmem depth=392
#pragma HLS INTERFACE mode=m_axi     port=y offset=slave bundle=gmem depth=392
#pragma HLS INTERFACE mode=s_axilite port=x      bundle=control
#pragma HLS INTERFACE mode=s_axilite port=y      bundle=control
#pragma HLS INTERFACE mode=s_axilite port=return bundle=control

	l_quantized_type layer_1_out[M1];
	l_quantized_type layer_2_out[M2];

#pragma HLS ARRAY_PARTITION variable=layer_1_out type=complete dim=1
#pragma HLS ARRAY_PARTITION variable=layer_2_out type=complete dim=1
#pragma HLS ARRAY_PARTITION variable=W1 type=complete dim=2
#pragma HLS ARRAY_PARTITION variable=W1 type=cyclic factor=2 dim=1
#pragma HLS ARRAY_PARTITION variable=W2 type=complete dim=1
#pragma HLS ARRAY_PARTITION variable=W3 type=complete dim=1
#pragma HLS ARRAY_PARTITION variable=W3 type=cyclic factor=2 dim=2

	layer_1:
	for (int i = 0; i < N1; i++) {
#pragma HLS PIPELINE II=1
#pragma HLS UNROLL factor=4
		quantized_type xi = x[i];           // input pixel, float -> fixed point
		layer_1_inner:
		for (int j = 0; j < M1; j++) {
			l_quantized_type last = (i == 0) ? (l_quantized_type)0 : layer_1_out[j];
			quantized_type term = xi * W1[i][j];
			layer_1_out[j] = last + term;
		}
	}

	layer_1_act:
	for (int i = 0; i < M1; i++) {
#pragma HLS UNROLL
		layer_1_out[i] = relu_hw(layer_1_out[i]);
	}

	layer_2:
	for (int i = 0; i < M2; i++) {
#pragma HLS PIPELINE II=1
		l_quantized_type result = 0;
		layer_2_inner:
		for (int j = 0; j < N2; j++) {
			l_quantized_type term = layer_1_out[j] * W2[j][i];
			result += term;
		}
		layer_2_out[i] = relu_hw(result);
	}

	layer_3:
	for (int i = 0; i < M3; i++) {
#pragma HLS PIPELINE II=1
#pragma HLS UNROLL factor=4
		l_quantized_type result = 0;
		layer_3_inner:
		for (int j = 0; j < N3; j++) {
			l_quantized_type term = layer_2_out[j] * W3[j][i];
			result += term;
		}
		y[i] = tanh_hw(result).to_float();
	}
}
