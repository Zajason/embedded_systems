// calcDist.h -- Lab 5 (KNN movie recommender)
// Vitis Unified IDE 2026.2 HLS component flow, part xczu3eg-sfvc784-2-e (AUP-ZU3).
#pragma once

#define MOVIES_NUM 1024
#define USERS_NUM  32
#define ITERATIONS 1024   // used only by the on-board / host timing loop
#define MOVIE_ID   0


void calcDistancesHW(float *data_hw, float *dists_hw);
