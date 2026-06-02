#ifndef TEST_ASSERT_H
#define TEST_ASSERT_H
#include <stdio.h>
#include <math.h>
static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond) do { g_checks++; if (!(cond)) { \
  g_failures++; printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while(0)
#define CHECK_NEAR(a,b,tol) do { g_checks++; double _d=fabs((double)(a)-(double)(b)); \
  if (_d > (tol)) { g_failures++; \
  printf("  FAIL %s:%d: |%g - %g|=%g > %g\n", __FILE__, __LINE__, (double)(a),(double)(b),_d,(double)(tol)); } } while(0)
#define RUN(test) do { printf("RUN  %s\n", #test); test(); } while(0)
#define TEST_MAIN_END() do { \
  printf("\n%d checks, %d failures\n", g_checks, g_failures); \
  return g_failures ? 1 : 0; } while(0)
#endif
