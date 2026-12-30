/* cgra_mem.h -- copy and fill data between the global memory (GM) and the scratchpad (SPM).
 *
 * The CGRA has two data memories: the GM (LSUs, 2 cycles per access, AS_GM pointers) and the SPM
 * (AGUs, 1 cycle; your own arrays and the stack). Vector loads and stores reach only the SPM, so data
 * in GM is usually copied into an SPM buffer first. A plain C copy loop spends most of its time on
 * address arithmetic; these helpers use the units' auto-increment ports instead: the program sets an
 * address and a step once, then every load or store moves the address on by itself.
 *
 *   One-shot copies (bytes: a multiple of 4 and both pointers 4-byte aligned for the fast path;
 *   anything else is still copied correctly, in plain C):
 *     cgra_memcpy_gm_to_spm(dst, src, bytes)      GM -> SPM: 32 KiB in about 9 200 cycles (1.1 per
 *                                                 word); a plain C loop takes about 49 000
 *     cgra_memcpy_spm_to_gm(dst, src, bytes)      SPM -> GM, as fast
 *     cgra_memcpy_spm_to_spm(dst, src, bytes)
 *     cgra_memcpy_gm_to_gm(dst, src, bytes)       about 1 word per 2 cycles
 *     cgra_memcpy2d_gm_to_spm(dst, dst_pitch, src, src_pitch, rows, row_bytes)   a tile, row by row
 *     cgra_memcpy2d_spm_to_gm(dst, dst_pitch, src, src_pitch, rows, row_bytes)
 *     cgra_memset_spm(dst, byte, bytes), cgra_memset_gm(dst, byte, bytes)
 *
 *   A stream (GM -> SPM) copies a few words at a time inside your own loop, so that the copy of the
 *   next block overlaps the computation on the current one (double buffering):
 *     cgra_stream_t s = cgra_stream_gm_to_spm(dst, dst_step, src, src_step);   steps in bytes
 *     cgra_stream_copy(n)                  copy the next n words (n: an even constant)
 *     cgra_stream_set_src(s, src)          continue from another address; the steps stay
 *     cgra_stream_set_dst(s, dst)
 *   One stream at a time (it uses the same ports as the one-shot copies).
 *   Put cgra_stream_copy AFTER the loop body's own loads: the scheduler cannot tell which SPM words
 *   the stream writes, so no load below it can move above it. After the loads, the copy overlaps
 *   the arithmetic; before them, the loop waits for the copy.
 *
 * Example: stage a GM array in the SPM, then compute on it with vector loads.
 *     static int buffer[256];                                    // in the SPM
 *     cgra_memcpy_gm_to_spm(buffer, data_gm, sizeof buffer);
 *
 * How it works: CGRA Studio names the ports of the first LSU and AGU of your architecture
 * (-DCGRA_GM_PORT0=..., see the job log). The ports are the units' "out0"/"out1" function units in
 * the ADF, each with its own address registers (operations SRM_R0..R3, ILD32 and IST32 of tceops.h).
 * Without those defines (an architecture without AGUs, or HOST_RUN for a host build) every helper is
 * plain C with the same results. -DCGRA_MEM_PLAIN_C forces plain C, for comparisons.
 */
#pragma once

#if defined(HOST_RUN) && HOST_RUN
#define CGRA_MEM_HOST 1
#endif

#ifndef AS_GM
#ifdef CGRA_MEM_HOST
#define AS_GM
#else
#define AS_GM __attribute__((address_space(1)))
#endif
#endif

#ifndef CGRA_MEM_HOST
#include "tceops.h"
#endif

#define CGRA_STR_(x) #x
#define CGRA_STR(x) CGRA_STR_(x)

#if !defined(CGRA_MEM_HOST) && !defined(CGRA_MEM_PLAIN_C) && defined(CGRA_GM_PORT0) && \
	defined(CGRA_SPM_PORT0) && defined(_TCEFU_IST32)
#define CGRA_MEM_FAST 1
#define CGRA_GM0 CGRA_STR(CGRA_GM_PORT0)
#define CGRA_SPM0 CGRA_STR(CGRA_SPM_PORT0)
#if defined(CGRA_GM_PORT1) && defined(CGRA_SPM_PORT1)
#define CGRA_MEM_TWO_PORTS 1
#define CGRA_GM1 CGRA_STR(CGRA_GM_PORT1)
#define CGRA_SPM1 CGRA_STR(CGRA_SPM_PORT1)
#endif
#endif

#define CGRA_MEM_FN static __attribute__((noinline, unused))
#ifdef __clang__   /* plain copy loops must stay scalar: vector loads do not reach the GM */
#define CGRA_PLAIN_LOOP _Pragma("clang loop vectorize(disable) interleave(disable)")
#else
#define CGRA_PLAIN_LOOP
#endif

/* ---- plain C (host, no SPM, tails) --------------------------------------------------------------- */

#define CGRA_PLAIN_COPY(DST_T, SRC_T, dst, src, from, bytes) {                                        \
	DST_T unsigned char *d_ = (DST_T unsigned char *)(dst);                                       \
	const SRC_T unsigned char *s_ = (const SRC_T unsigned char *)(src);                           \
	unsigned i_ = (from);                                                                         \
	if (((((unsigned long)d_) | ((unsigned long)s_)) & 3) == 0) {                                 \
		CGRA_PLAIN_LOOP                                                                       \
		for (; i_ + 4 <= (bytes); i_ += 4)                                                    \
			*(DST_T unsigned *)(d_ + i_) = *(const SRC_T unsigned *)(s_ + i_);            \
	}                                                                                             \
	CGRA_PLAIN_LOOP                                                                               \
	for (; i_ < (bytes); i_++)                                                                    \
		d_[i_] = s_[i_];                                                                      \
}

/* ---- auto-increment copies ------------------------------------------------------------------------ */

#ifdef CGRA_MEM_FAST
/* One word from load port LD to store port ST (both with their addresses and steps set). ILD32 ignores
 * its operand, which only triggers it: T is a value already in a register (a loop counter), because a
 * constant would occupy the immediate unit, which can issue only one immediate per cycle. */
#define CGRA_MOVE_WORD(LD, ST, T) { int w_; _TCEFU_ILD32(LD, T, w_); _TCEFU_IST32(ST, w_); }

/* The loops below move 8 words (one port pair) or 16 words (two pairs) per iteration: a long loop
 * body hides the 2-cycle GM latency and the loop's own compare and branch. */
#define CGRA_FAST_COPY_1(LD, ST, words) {                                                             \
	unsigned n_ = (words);                                                                        \
	while (n_ >= 8) {                                                                             \
		_Pragma("clang loop unroll(full)")                                                    \
		for (int k_ = 0; k_ < 8; k_++) CGRA_MOVE_WORD(LD, ST, n_)                             \
		n_ -= 8;                                                                              \
	}                                                                                             \
	while (n_ != 0) { CGRA_MOVE_WORD(LD, ST, n_) n_--; }                                          \
}

/* Copy 2 * pairs words: port 0 moves the even words, port 1 the odd ones (each with step 8). */
#define CGRA_FAST_COPY_2(LD0, LD1, ST0, ST1, pairs) {                                                 \
	unsigned n_ = (pairs);                                                                        \
	while (n_ >= 8) {                                                                             \
		_Pragma("clang loop unroll(full)")                                                    \
		for (int k_ = 0; k_ < 8; k_++) { CGRA_MOVE_WORD(LD0, ST0, n_) CGRA_MOVE_WORD(LD1, ST1, n_) } \
		n_ -= 8;                                                                              \
	}                                                                                             \
	while (n_ != 0) { CGRA_MOVE_WORD(LD0, ST0, n_) CGRA_MOVE_WORD(LD1, ST1, n_) n_--; }           \
}

#define CGRA_ALIGNED(dst, src) (((((unsigned)(dst)) | ((unsigned)(src))) & 3) == 0)

/* Two loads ports and two store ports when both exist, else one of each; returns the bytes copied. */
#ifdef CGRA_MEM_TWO_PORTS
#define CGRA_FAST_COPY(LD0, LD1, ST0, ST1, dst, src, bytes, done) {                                   \
	unsigned pairs_ = (bytes) >> 3;                                                               \
	_TCEFU_SRM_R2(LD0, (src)); _TCEFU_SRM_R0(LD0, 8);                                             \
	_TCEFU_SRM_R2(LD1, (unsigned)(src) + 4); _TCEFU_SRM_R0(LD1, 8);                               \
	_TCEFU_SRM_R3(ST0, (dst)); _TCEFU_SRM_R1(ST0, 8);                                             \
	_TCEFU_SRM_R3(ST1, (unsigned)(dst) + 4); _TCEFU_SRM_R1(ST1, 8);                               \
	CGRA_FAST_COPY_2(LD0, LD1, ST0, ST1, pairs_)                                                  \
	done = pairs_ << 3;                                                                           \
}
#else
#define CGRA_FAST_COPY(LD0, LD1, ST0, ST1, dst, src, bytes, done) {                                   \
	unsigned words_ = (bytes) >> 2;                                                               \
	_TCEFU_SRM_R2(LD0, (src)); _TCEFU_SRM_R0(LD0, 4);                                             \
	_TCEFU_SRM_R3(ST0, (dst)); _TCEFU_SRM_R1(ST0, 4);                                             \
	CGRA_FAST_COPY_1(LD0, ST0, words_)                                                            \
	done = words_ << 2;                                                                           \
}
#endif
#endif

/* ---- one-shot copies ------------------------------------------------------------------------------ */

CGRA_MEM_FN void cgra_memcpy_gm_to_spm(void *dst, const AS_GM void *src, unsigned bytes)
{
	unsigned done = 0;
#ifdef CGRA_MEM_FAST
	if (CGRA_ALIGNED(dst, src))
		CGRA_FAST_COPY(CGRA_GM0, CGRA_GM1, CGRA_SPM0, CGRA_SPM1, dst, src, bytes, done)
#endif
	CGRA_PLAIN_COPY(, AS_GM, dst, src, done, bytes)
}

CGRA_MEM_FN void cgra_memcpy_spm_to_gm(AS_GM void *dst, const void *src, unsigned bytes)
{
	unsigned done = 0;
#ifdef CGRA_MEM_FAST
	if (CGRA_ALIGNED(dst, src))
		CGRA_FAST_COPY(CGRA_SPM0, CGRA_SPM1, CGRA_GM0, CGRA_GM1, dst, src, bytes, done)
#endif
	CGRA_PLAIN_COPY(AS_GM, , dst, src, done, bytes)
}

CGRA_MEM_FN void cgra_memcpy_spm_to_spm(void *dst, const void *src, unsigned bytes)
{
	unsigned done = 0;
#ifdef CGRA_MEM_FAST
	if (CGRA_ALIGNED(dst, src)) {   /* load on port 0, store on port 1 */
		_TCEFU_SRM_R2(CGRA_SPM0, src); _TCEFU_SRM_R0(CGRA_SPM0, 4);
#ifdef CGRA_MEM_TWO_PORTS
		_TCEFU_SRM_R3(CGRA_SPM1, dst); _TCEFU_SRM_R1(CGRA_SPM1, 4);
		CGRA_FAST_COPY_1(CGRA_SPM0, CGRA_SPM1, bytes >> 2)
#else
		_TCEFU_SRM_R3(CGRA_SPM0, dst); _TCEFU_SRM_R1(CGRA_SPM0, 4);
		CGRA_FAST_COPY_1(CGRA_SPM0, CGRA_SPM0, bytes >> 2)
#endif
		done = bytes & ~3u;
	}
#endif
	CGRA_PLAIN_COPY(, , dst, src, done, bytes)
}

CGRA_MEM_FN void cgra_memcpy_gm_to_gm(AS_GM void *dst, const AS_GM void *src, unsigned bytes)
{
	unsigned done = 0;
#ifdef CGRA_MEM_FAST
	if (CGRA_ALIGNED(dst, src)) {   /* load on port 0, store on port 1 */
		_TCEFU_SRM_R2(CGRA_GM0, src); _TCEFU_SRM_R0(CGRA_GM0, 4);
#ifdef CGRA_MEM_TWO_PORTS
		_TCEFU_SRM_R3(CGRA_GM1, dst); _TCEFU_SRM_R1(CGRA_GM1, 4);
		CGRA_FAST_COPY_1(CGRA_GM0, CGRA_GM1, bytes >> 2)
#else
		_TCEFU_SRM_R3(CGRA_GM0, dst); _TCEFU_SRM_R1(CGRA_GM0, 4);
		CGRA_FAST_COPY_1(CGRA_GM0, CGRA_GM0, bytes >> 2)
#endif
		done = bytes & ~3u;
	}
#endif
	CGRA_PLAIN_COPY(AS_GM, AS_GM, dst, src, done, bytes)
}

/* A tile: `rows` rows of `row_bytes` bytes; row r starts at dst + r * dst_pitch and src + r * src_pitch. */
CGRA_MEM_FN void cgra_memcpy2d_gm_to_spm(void *dst, unsigned dst_pitch, const AS_GM void *src, unsigned src_pitch,
                                         unsigned rows, unsigned row_bytes)
{
	unsigned char *d = (unsigned char *)dst;
	const AS_GM unsigned char *s = (const AS_GM unsigned char *)src;
	for (unsigned r = 0; r < rows; r++, d += dst_pitch, s += src_pitch)
		cgra_memcpy_gm_to_spm(d, s, row_bytes);
}

CGRA_MEM_FN void cgra_memcpy2d_spm_to_gm(AS_GM void *dst, unsigned dst_pitch, const void *src, unsigned src_pitch,
                                         unsigned rows, unsigned row_bytes)
{
	AS_GM unsigned char *d = (AS_GM unsigned char *)dst;
	const unsigned char *s = (const unsigned char *)src;
	for (unsigned r = 0; r < rows; r++, d += dst_pitch, s += src_pitch)
		cgra_memcpy_spm_to_gm(d, s, row_bytes);
}

/* ---- fills (like memset: every byte gets `byte`) ---------------------------------------------------- */

#define CGRA_PLAIN_FILL(T, dst, byte, from, bytes) {                                                  \
	T unsigned char *d_ = (T unsigned char *)(dst);                                               \
	unsigned i_ = (from);                                                                         \
	CGRA_PLAIN_LOOP                                                                               \
	for (; i_ < (bytes); i_++)                                                                    \
		d_[i_] = (unsigned char)(byte);                                                       \
}

#ifdef CGRA_MEM_FAST
#define CGRA_FAST_FILL(ST, dst, byte, bytes, done) {                                                  \
	unsigned v_ = (unsigned char)(byte) * 0x01010101u, n_ = (bytes) >> 2;                         \
	_TCEFU_SRM_R3(ST, (dst)); _TCEFU_SRM_R1(ST, 4);                                               \
	while (n_ >= 8) {                                                                             \
		_Pragma("clang loop unroll(full)")                                                    \
		for (int k_ = 0; k_ < 8; k_++) _TCEFU_IST32(ST, v_);                                  \
		n_ -= 8;                                                                              \
	}                                                                                             \
	while (n_ != 0) { _TCEFU_IST32(ST, v_); n_--; }                                               \
	done = (bytes) & ~3u;                                                                         \
}
#endif

CGRA_MEM_FN void cgra_memset_spm(void *dst, int byte, unsigned bytes)
{
	unsigned done = 0;
#ifdef CGRA_MEM_FAST
	if (((unsigned)dst & 3) == 0)
		CGRA_FAST_FILL(CGRA_SPM0, dst, byte, bytes, done)
#endif
	CGRA_PLAIN_FILL(, dst, byte, done, bytes)
}

CGRA_MEM_FN void cgra_memset_gm(AS_GM void *dst, int byte, unsigned bytes)
{
	unsigned done = 0;
#ifdef CGRA_MEM_FAST
	if (((unsigned)dst & 3) == 0)
		CGRA_FAST_FILL(CGRA_GM0, dst, byte, bytes, done)
#endif
	CGRA_PLAIN_FILL(AS_GM, dst, byte, done, bytes)
}

/* ---- stream: GM -> SPM, a few words at a time inside your loop -------------------------------------- */
/* Word-aligned addresses, steps in bytes (multiples of 4; 4 = the next word). cgra_stream_copy is
 * inline: give it a constant, even n, so that the copy becomes straight-line code that the scheduler
 * interleaves with your work. With two GM and SPM ports, port 0 moves words 0, 2, 4, ... of the
 * stream and port 1 words 1, 3, 5, ...: two loads in flight, as the GM allows. */

typedef struct { int dst_step, src_step; } cgra_stream_t;

#ifdef CGRA_MEM_FAST
#ifdef CGRA_MEM_TWO_PORTS
static inline cgra_stream_t cgra_stream_gm_to_spm(void *dst, int dst_step, const AS_GM void *src, int src_step)
{
	_TCEFU_SRM_R2(CGRA_GM0, src); _TCEFU_SRM_R0(CGRA_GM0, 2 * src_step);
	_TCEFU_SRM_R2(CGRA_GM1, (unsigned)src + src_step); _TCEFU_SRM_R0(CGRA_GM1, 2 * src_step);
	_TCEFU_SRM_R3(CGRA_SPM0, dst); _TCEFU_SRM_R1(CGRA_SPM0, 2 * dst_step);
	_TCEFU_SRM_R3(CGRA_SPM1, (unsigned)dst + dst_step); _TCEFU_SRM_R1(CGRA_SPM1, 2 * dst_step);
	return (cgra_stream_t){dst_step, src_step};
}
static inline void cgra_stream_set_src(cgra_stream_t s, const AS_GM void *src)
{
	_TCEFU_SRM_R2(CGRA_GM0, src); _TCEFU_SRM_R2(CGRA_GM1, (unsigned)src + s.src_step);
}
static inline void cgra_stream_set_dst(cgra_stream_t s, void *dst)
{
	_TCEFU_SRM_R3(CGRA_SPM0, dst); _TCEFU_SRM_R3(CGRA_SPM1, (unsigned)dst + s.dst_step);
}
static inline __attribute__((always_inline)) void cgra_stream_copy(int n)
{
#pragma clang loop unroll(full)
	for (int i = 0; i < n / 2; i++) { CGRA_MOVE_WORD(CGRA_GM0, CGRA_SPM0, 0) CGRA_MOVE_WORD(CGRA_GM1, CGRA_SPM1, 0) }
}
#else
static inline cgra_stream_t cgra_stream_gm_to_spm(void *dst, int dst_step, const AS_GM void *src, int src_step)
{
	_TCEFU_SRM_R2(CGRA_GM0, src); _TCEFU_SRM_R0(CGRA_GM0, src_step);
	_TCEFU_SRM_R3(CGRA_SPM0, dst); _TCEFU_SRM_R1(CGRA_SPM0, dst_step);
	return (cgra_stream_t){dst_step, src_step};
}
static inline void cgra_stream_set_src(cgra_stream_t s, const AS_GM void *src) { (void)s; _TCEFU_SRM_R2(CGRA_GM0, src); }
static inline void cgra_stream_set_dst(cgra_stream_t s, void *dst) { (void)s; _TCEFU_SRM_R3(CGRA_SPM0, dst); }
static inline __attribute__((always_inline)) void cgra_stream_copy(int n)
{
#pragma clang loop unroll(full)
	for (int i = 0; i < n; i++) CGRA_MOVE_WORD(CGRA_GM0, CGRA_SPM0, 0)
}
#endif
#else
static unsigned char *cgra_stream_dst_ __attribute__((unused));
static const AS_GM unsigned char *cgra_stream_src_ __attribute__((unused));
static int cgra_stream_dst_step_ __attribute__((unused)), cgra_stream_src_step_ __attribute__((unused));
static inline cgra_stream_t cgra_stream_gm_to_spm(void *dst, int dst_step, const AS_GM void *src, int src_step)
{
	cgra_stream_dst_ = (unsigned char *)dst; cgra_stream_dst_step_ = dst_step;
	cgra_stream_src_ = (const AS_GM unsigned char *)src; cgra_stream_src_step_ = src_step;
	return (cgra_stream_t){dst_step, src_step};
}
static inline void cgra_stream_set_src(cgra_stream_t s, const AS_GM void *src)
{
	(void)s; cgra_stream_src_ = (const AS_GM unsigned char *)src;
}
static inline void cgra_stream_set_dst(cgra_stream_t s, void *dst) { (void)s; cgra_stream_dst_ = (unsigned char *)dst; }
static inline void cgra_stream_copy(int n)
{
	CGRA_PLAIN_LOOP
	for (int i = 0; i < n; i++) {
		*(unsigned *)cgra_stream_dst_ = *(const AS_GM unsigned *)cgra_stream_src_;
		cgra_stream_dst_ += cgra_stream_dst_step_;
		cgra_stream_src_ += cgra_stream_src_step_;
	}
}
#endif
