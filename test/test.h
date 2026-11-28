#pragma once
#include <stdio.h>
extern int test_fail, test_count;
#define CHECK(cond, name)                                                         \
    do {                                                                          \
        test_count++;                                                             \
        if (cond) printf("  ok    %s\n", name);                                  \
        else { test_fail++; printf("  FEHLER %s  (%s:%d)\n", name, __FILE__, __LINE__); } \
    } while (0)
