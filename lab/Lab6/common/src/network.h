#ifndef _NETWORK_H_
#define _NETWORK_H_

// ---------------------------------------------------------------------------
// GAN generator (dense -> relu -> dense -> relu -> dense -> tanh)
// Target: AUP-ZU3 (XCZU3EG-2SFVC784E), Vitis HLS 2026.2, Vivado IP flow
// ---------------------------------------------------------------------------

#include <ap_fixed.h>

#define N1 392      // input : upper half of a 28x28 image (14x28 pixels)
#define M1 30

#define N2 30
#define M2 50

#define N3 50
#define M3 392      // output: lower half of the image (14x28 pixels)

// Fractional bit-width of the fixed-point datapath.
#ifndef GAN_BITS
#define GAN_BITS 8
#endif
#define BITS GAN_BITS

// Size of the tanh look-up table: 2^(BITS+2) entries covering [-2, 2).
#define BITS_EXP (1 << (BITS + 2))


typedef ap_fixed<BITS + 2, 2, AP_RND> quantized_type;    // weights / multipliers
typedef ap_fixed<BITS + 9, 9, AP_RND> l_quantized_type;  // accumulators / intermediate

// Top-level function of the HLS component (one image per call).
//   x : 392 input pixels (float, -1..1), read from DDR through m_axi
//   y : 392 generated pixels (float, -1..1), written to DDR through m_axi
void forward_propagation(const float x[N1], float y[M3]);

#endif
