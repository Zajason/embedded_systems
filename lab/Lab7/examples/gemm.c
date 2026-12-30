/* GEMM example for the fully connected TTA view of the architecture (tcecc → ttasim): C = A × B,
 * int32, N × N. Plain scalar C: it does not use the vector units (see simd_dot.c for that).
 *
 * Two knobs, set in the Defines field of Compile & simulate:
 *   VEC     output columns computed together (1, 2, 4 or 8). Each lane has its own accumulator,
 *           so the lanes are independent multiply-accumulate chains the scheduler can spread over
 *           the architecture's multipliers and ALUs. A is read once per VEC columns.
 *   UNROLL  k-loop unroll factor (1, 2, 4 or 8). Fewer loop compares and branches per MAC and a
 *           longer basic block to schedule. The studio compiles with --unroll-threshold=0, so this
 *           manual unroll is the only unrolling.
 *   REPEAT  run the kernel this many times (default 1). cycles(REPEAT=2) - cycles(REPEAT=1) is the
 *           kernel alone, without the checksum and start-up code.
 *   N       matrix size: 8, 16 (default) or 32 (inputs come from gemm_data.h). The matrices are in
 *           the default data space (the SPM when the architecture has AGUs): N=32 needs an SPM of
 *           at least 16 KiB.
 */
#include "qprintf.h"

#ifndef N
#define N 16
#endif
#ifndef VEC
#define VEC 4
#endif
#ifndef UNROLL
#define UNROLL 2
#endif
#ifndef REPEAT
#define REPEAT 1
#endif

#if VEC != 1 && VEC != 2 && VEC != 4 && VEC != 8
#error "VEC must be 1, 2, 4 or 8"
#endif
#if UNROLL != 1 && UNROLL != 2 && UNROLL != 4 && UNROLL != 8
#error "UNROLL must be 1, 2, 4 or 8"
#endif
#if N % VEC != 0 || N % UNROLL != 0
#error "N must be a multiple of VEC and UNROLL"
#endif

#include "gemm_data.h"

/* LANES(X) repeats X(l) for every lane l < VEC, STEPS(X) repeats X(u) for every step u < UNROLL.
 * Two families, because a macro cannot expand inside its own expansion (STEP uses LANES). */
#define LANES1(X) X(0)
#define LANES2(X) LANES1(X) X(1)
#define LANES4(X) LANES2(X) X(2) X(3)
#define LANES8(X) LANES4(X) X(4) X(5) X(6) X(7)
#define STEPS1(X) X(0)
#define STEPS2(X) STEPS1(X) X(1)
#define STEPS4(X) STEPS2(X) X(2) X(3)
#define STEPS8(X) STEPS4(X) X(4) X(5) X(6) X(7)
#define CAT_(a, b) a##b
#define CAT(a, b) CAT_(a, b)
#define LANES(X) CAT(LANES, VEC)(X)
#define STEPS(X) CAT(STEPS, UNROLL)(X)

static int C[N][N];

#define DECLARE(l) int acc##l = 0;
#define MAC(l) acc##l += a * B[k + u][j + l];
#define STORE(l) C[i][j + l] = acc##l;
#define STEP(u_) { const int u = (u_); const int a = A[i][k + u]; LANES(MAC) }

static void gemm(void) {
    for (int i = 0; i < N; ++i) {
        for (int j = 0; j < N; j += VEC) {
            LANES(DECLARE)
            for (int k = 0; k < N; k += UNROLL) {
                STEPS(STEP)
            }
            LANES(STORE)
        }
    }
}

static int checksum(void) {
    int sum = 0;
    for (int i = 0; i < N; ++i)
        for (int j = 0; j < N; ++j)
            sum += (i * N + j + 1) * C[i][j];
    return sum;
}

int main(void) {
    for (int r = 0; r < REPEAT; ++r)
        gemm();
    const int sum = checksum();
    /* printfd converts digits with software division (about 500 cycles per number), so a passing run prints
     * a constant string only and the cycle count stays the kernel's. */
    if (sum == GEMM_EXPECTED_CHECKSUM) {
        printfs("gemm ok");
        return 0;
    }
    printfs("gemm MISMATCH checksum=");
    printfd(sum);
    return 1;
}
