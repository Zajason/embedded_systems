#ifndef _TANH_LUT_H_
#define _TANH_LUT_H_

// Selects the pre-computed tanh table that matches BITS (see network.h).

#include "network.h"

#if   BITS == 3
#include "tanh/tanh_3.h"
#elif BITS == 4
#include "tanh/tanh_4.h"
#elif BITS == 5
#include "tanh/tanh_5.h"
#elif BITS == 6
#include "tanh/tanh_6.h"
#elif BITS == 7
#include "tanh/tanh_7.h"
#elif BITS == 8
#include "tanh/tanh_8.h"
#elif BITS == 9
#include "tanh/tanh_9.h"
#elif BITS == 10
#include "tanh/tanh_10.h"
#else
#error "No tanh table for this BITS value (supported: 3..10)"
#endif

#endif
