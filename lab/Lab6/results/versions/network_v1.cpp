#include "network.h"
#include "weight_definitions.h"
#include "tanh_lut.h"

// ---------------------------------------------------------------------------
// Optimized generator (Exercise 1C). Same arithmetic as the baseline, operation
// for operation, so the output is bit-identical to it; only the schedule changes:
//
//   read_input   : 4 floats (one 128-bit AXI beat) per cycle
//   layer_1      : outer loop pipelined II=1, inner (30 neurons) fully unrolled,
//                  2 input pixels per cycle -> 60 multiply-adds per cycle
//   layer_2      : outer loop pipelined II=1, inner (30 inputs) unrolled -> one
//                  neuron per cycle, adder tree (fixed-point adds are exact, so
//                  their order does not change the result)
//   layer_3      : outer loop pipelined II=1, inner (50 inputs) unrolled,
//                  2 output pixels per cycle (dual-port W3 banks and tanh ROM)
//   write_output : 4 floats per cycle back to DDR (the generated pixels are
//                  first kept in ybuf, so the AXI writes become full beats)
//
// The weight matrices are split into banks (ARRAY_PARTITION) so that all the
// multiplications of one cycle get their weights in parallel.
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

	quantized_type   xbuf[N1];
	l_quantized_type layer_1_out[M1];
	l_quantized_type layer_2_out[M2];
	float            ybuf[M3];

#pragma HLS ARRAY_PARTITION variable=xbuf        type=cyclic factor=4 dim=1
#pragma HLS ARRAY_PARTITION variable=ybuf        type=cyclic factor=4 dim=1
#pragma HLS ARRAY_PARTITION variable=layer_1_out type=complete dim=1
#pragma HLS ARRAY_PARTITION variable=layer_2_out type=complete dim=1
#pragma HLS ARRAY_PARTITION variable=W1          type=complete dim=2
#pragma HLS ARRAY_PARTITION variable=W2          type=complete dim=1
#pragma HLS ARRAY_PARTITION variable=W3          type=complete dim=1

	read_input:
	for (int i = 0; i < N1; i++) {
#pragma HLS PIPELINE II=1
#pragma HLS UNROLL factor=4
		xbuf[i] = x[i];
	}

	layer_1:
	for (int i = 0; i < N1; i++) {
#pragma HLS PIPELINE II=1
#pragma HLS UNROLL factor=2
		layer_1_inner:
		for (int j = 0; j < M1; j++) {
			l_quantized_type last = (i == 0) ? (l_quantized_type)0 : layer_1_out[j];
			quantized_type term = xbuf[i] * W1[i][j];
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
#pragma HLS UNROLL factor=2
		l_quantized_type result = 0;
		layer_3_inner:
		for (int j = 0; j < N3; j++) {
			l_quantized_type term = layer_2_out[j] * W3[j][i];
			result += term;
		}
		ybuf[i] = tanh_hw(result).to_float();
	}

	write_output:
	for (int i = 0; i < M3; i++) {
#pragma HLS PIPELINE II=1
#pragma HLS UNROLL factor=4
		y[i] = ybuf[i];
	}
}
