/* SIMD GEMM for the studio's vector units (tcecc → ttasim): C = A × B, int32, N × N.
 *
 * Same inputs and check as gemm.c, written with C vector types so the vector units do the
 * work. C is computed in blocks of MR rows × NB·LANES columns, held in MR·NB vector
 * accumulators (register blocking):
 *
 *   for every k:  b[v]     = B[k][j + v·LANES … +LANES-1]        NB vector loads (vector AGU)
 *                 a        = A[i + r][k]                         MR scalar loads (scalar AGU)
 *                 acc[r][v] += b[v] · a                          MR·NB vector multiply-adds
 *
 * Each B vector is loaded once and used MR times, each A element once and used NB times.
 * Knobs (Defines field of Compile & simulate):
 *   LANES    4 (int4, Vector 4) or 8 (int8, Vector 8).
 *   MR       rows per block: 1, 2, 4 or 8.
 *   NB       vectors per block row: 1, 2, 4 or 8 (NB·LANES ≤ N).
 *   UNROLL   k-loop unroll: 1, 2, 4 or 8.
 *   MULSAME  0 (default): plain C `b * a`; the compiler selects the vector × scalar operation
 *            (MULSAME32X4/X8) itself and schedules it freely.
 *            1: the explicit intrinsic _TCE_MULSAME32X4/X8, usually a few % slower.
 *
 * Best found (presets with one VALU, VMUL, VLSU and two VRFs; -O3, compiler unroll threshold 50):
 *   Vector 4: N=16 MR=2 NB=4 UNROLL=1 → 1 926 cycles;  N=32 MR=2 NB=4 UNROLL=1 → 13 195 cycles.
 *   Vector 8: N=16 MR=2 NB=2 UNROLL=2 →   968 cycles;  N=32 MR=4 NB=4 UNROLL=1 →  6 779 cycles.
 * Both vector RFs are busy every cycle: more vector RFs (and a second VMUL) are the next step.
 *   VCHECK   1: vectorized checksum; 0: the scalar checksum loop of gemm.c.
 *   REPEAT   run the kernel this many times; cycles(REPEAT=2) - cycles(REPEAT=1) is the kernel alone.
 *   N        8, 16 (default) or 32.
 *
 * Prints "gemm ok" or the wrong checksum.
 */
#include "qprintf.h"
#include "vec_ops.h"

#ifndef N
#define N 16
#endif
#ifndef LANES
#define LANES 4
#endif
#ifndef MR
#define MR 2
#endif
#ifndef NB
#define NB 2
#endif
#ifndef UNROLL
#define UNROLL 2
#endif
#ifndef MULSAME
#define MULSAME 0
#endif
#ifndef VCHECK
#define VCHECK 1
#endif
#ifndef REPEAT
#define REPEAT 1
#endif

#if LANES == 4
typedef int4 vec_t;
#define TCE_MULSAME _TCE_MULSAME32X4
#elif LANES == 8
typedef int8 vec_t;
#define TCE_MULSAME _TCE_MULSAME32X8
#else
#error "LANES must be 4 or 8"
#endif
#define NR (NB * LANES)
#if N % NR != 0 || N % MR != 0 || N % UNROLL != 0
#error "N must be a multiple of NB*LANES, MR and UNROLL"
#endif

#include "gemm_data.h"

static int C[N][N] GEMM_ALIGN;

/* ROWS(X) → X(0) … X(MR-1); VECS(X, a) → X(a, 0) … X(a, NB-1); STEPS(X) → X(0) … X(UNROLL-1).
 * Separate families because a macro cannot expand inside its own expansion. */
#define ROWS1(X) X(0)
#define ROWS2(X) ROWS1(X) X(1)
#define ROWS4(X) ROWS2(X) X(2) X(3)
#define ROWS8(X) ROWS4(X) X(4) X(5) X(6) X(7)
#define VECS1(X, a) X(a, 0)
#define VECS2(X, a) VECS1(X, a) X(a, 1)
#define VECS4(X, a) VECS2(X, a) X(a, 2) X(a, 3)
#define VECS8(X, a) VECS4(X, a) X(a, 4) X(a, 5) X(a, 6) X(a, 7)
#define STEPS1(X) X(0)
#define STEPS2(X) STEPS1(X) X(1)
#define STEPS4(X) STEPS2(X) X(2) X(3)
#define STEPS8(X) STEPS4(X) X(4) X(5) X(6) X(7)
#define CAT_(a, b) a##b
#define CAT(a, b) CAT_(a, b)
#define ROWS(X) CAT(ROWS, MR)(X)
#define VECS(X, a) CAT(VECS, NB)(X, a)
#define STEPS(X) CAT(STEPS, UNROLL)(X)

#define VEC_AT(matrix, row, col) (*(vec_t *)&(matrix)[row][col])
#define CVEC_AT(matrix, row, col) (*(const vec_t *)&(matrix)[row][col])

#if MULSAME
#define MAC(r, v) { vec_t p; TCE_MULSAME(b##v, a, p); acc##r##_##v += p; }
#else
#define MAC(r, v) acc##r##_##v += b##v * a;
#endif
#define ZERO(r, v) vec_t acc##r##_##v = (vec_t)(0);
#define ZERO_ROW(r) VECS(ZERO, r)
#define LOAD_B(kk, v) const vec_t b##v = CVEC_AT(B, kk, j + (v) * LANES);
#define ROW_MAC(r) { const int a = A[i + (r)][kk]; VECS(MAC, r) }
#define STEP(u) { const int kk = k + (u); VECS(LOAD_B, kk) ROWS(ROW_MAC) }
#define STORE(r, v) VEC_AT(C, i + (r), j + (v) * LANES) = acc##r##_##v;
#define STORE_ROW(r) VECS(STORE, r)

static void gemm(void) {
    for (int i = 0; i < N; i += MR) {
        for (int j = 0; j < N; j += NR) {
            ROWS(ZERO_ROW)
            for (int k = 0; k < N; k += UNROLL) {
                STEPS(STEP)
            }
            ROWS(STORE_ROW)
        }
    }
}

#if VCHECK
static vec_t partial[1] GEMM_ALIGN;

/* sum of (i·N + j + 1) · C[i][j]: the weights of one vector are w, w+1, …, so keep them in a
 * vector and add LANES after every vector of C. */
static int checksum(void) {
#if LANES == 4
    vec_t weight = {1, 2, 3, 4};
#else
    vec_t weight = {1, 2, 3, 4, 5, 6, 7, 8};
#endif
    vec_t sum = (vec_t)(0);
    for (int i = 0; i < N; ++i) {
        for (int j = 0; j < N; j += LANES) {
            sum += weight * VEC_AT(C, i, j);
            weight += LANES;
        }
    }
    partial[0] = sum; /* vector store, then a scalar reduction: vector → scalar moves are not wired */
    const int *lane = (const int *)partial;
    int total = 0;
    /* Kept as a loop: unrolled, LLVM forwards the store into vector-element extracts, which the
     * backend cannot select (no vector → scalar path). */
#pragma nounroll
    for (int l = 0; l < LANES; ++l)
        total += lane[l];
    return total;
}
#else
static int checksum(void) {
    int sum = 0;
    for (int i = 0; i < N; ++i)
        for (int j = 0; j < N; ++j)
            sum += (i * N + j + 1) * C[i][j];
    return sum;
}
#endif

int main(void) {
    for (int r = 0; r < REPEAT; ++r)
        gemm();
    const int sum = checksum();
    if (sum == GEMM_EXPECTED_CHECKSUM) {
        printfs("gemm ok");
        return 0;
    }
    printfs("gemm MISMATCH checksum=");
    printfd(sum);
    return 1;
}
