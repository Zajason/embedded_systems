// ---------------------------------------------------------------------------
// HLS testbench: C simulation and C/RTL co-simulation of forward_propagation
//   - reads the first TB_IMAGES images from data.txt
//   - runs the HW function (fixed point) and the float SW reference
//   - prints max pixel error and PSNR, writes tb_output.txt ("sw;hw" per line)
//   - returns 0 (PASS) when PSNR >= TB_MIN_PSNR. For BITS < 8 the quality loss
//     is expected (it is studied in Part 2), so the check only reports it.
// Keep TB_IMAGES small for co-simulation.
// ---------------------------------------------------------------------------
#include <stdio.h>
#include <stdlib.h>
#include "../src/network.h"
#include "sw_reference.h"

#ifndef TB_IMAGES
#define TB_IMAGES 20
#endif

#ifndef TB_MIN_PSNR
#define TB_MIN_PSNR 30.0   // dB, generated pixels vs float reference (BITS >= 8)
#endif

static float x[TB_IMAGES][N1];
static float y_hw[TB_IMAGES][M3];
static float y_sw[TB_IMAGES][M3];

static int load_dataset(const char *path, int n_images)
{
	FILE *fp = fopen(path, "r");
	if (!fp) {
		printf("ERROR: cannot open %s\n", path);
		return -1;
	}
	for (int i = 0; i < n_images; i++) {
		for (int j = 0; j < N1; j++) {
			if (fscanf(fp, "%f", &x[i][j]) != 1) {
				printf("ERROR: %s ended at image %d, pixel %d\n", path, i, j);
				fclose(fp);
				return -1;
			}
			fgetc(fp);  // consume ';' or '\n'
		}
	}
	fclose(fp);
	return 0;
}

int main(int argc, char **argv)
{
	const char *path = (argc > 1) ? argv[1] : "data.txt";

	printf("BITS = %d, LUT size = %d, images = %d\n", BITS, BITS_EXP, TB_IMAGES);
	if (load_dataset(path, TB_IMAGES) != 0)
		return 1;

	for (int i = 0; i < TB_IMAGES; i++) {
		forward_propagation(x[i], y_hw[i]);
		sw_forward_propagation(x[i], y_sw[i]);
	}

	quality_t q = compare_outputs(&y_sw[0][0], &y_hw[0][0], (long)TB_IMAGES * M3);
	printf("Max pixel error (0..255) : %d\n", q.max_err);
	printf("MSE (0..255)             : %.3f\n", q.mse);
	printf("PSNR (generated pixels)  : %.2f dB\n", q.psnr);

	FILE *fo = fopen("tb_output.txt", "w");
	if (fo) {
		fprintf(fo, "Software Results;Hardware Results\n");
		for (int i = 0; i < TB_IMAGES; i++)
			for (int k = 0; k < M3; k++)
				fprintf(fo, "%f;%f\n", y_sw[i][k], y_hw[i][k]);
		fclose(fo);
	}

	if (BITS < 8) {
		printf("NOTE: BITS < 8, quality check reported only (expected degradation)\n");
		printf("TEST PASSED\n");
		return 0;
	}
	if (q.psnr >= TB_MIN_PSNR) {
		printf("TEST PASSED\n");
		return 0;
	}
	printf("TEST FAILED (PSNR below %.1f dB)\n", TB_MIN_PSNR);
	return 1;
}
