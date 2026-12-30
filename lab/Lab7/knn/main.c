// main.cpp -- kNN movie recommender: initialization on the CGRA, baseline on the host.
//
// CGRA build (CGRA Studio / tcecc): plays the part of the lab's PS application. The arrays the
// accelerator works on are in the global memory (GM), as they were in DDR on the board: the input
// ratings (dataset_q.h, initialized data: loading it costs no cycles) and the output distances.


#include "calcDist.h"
// ------------------------------------------------------------------------------------------ CGRA
#include "qprintf.h"

// Output first: the first object in GM. `used` keeps it even though the program never reads it.
AS_GM int dists_hw[MOVIES_NUM] __attribute__((used));

#include "dataset_q.h"   // const AS_GM unsigned char data_hw[MOVIES_NUM * USERS_NUM]

int main()
{
	calcDistancesHW(data_hw, dists_hw);
	printfs("knn done");
	return 0;
}