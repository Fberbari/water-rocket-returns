#pragma once

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(c) do { if (!(c)) { \
    fprintf(stderr, "%s:%d: FAILED: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)
#define CHECK_NEAR(a, b, tol) do { double a_ = (a), b_ = (b); if (!(fabs(a_ - b_) <= (tol))) { \
    fprintf(stderr, "%s:%d: FAILED: %s = %g, expected %g\n", __FILE__, __LINE__, #a, a_, b_); \
    exit(1); } } while (0)
