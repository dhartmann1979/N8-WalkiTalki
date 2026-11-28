// Tests ohne Hardware:  build/sim/n8test test/fixtures
#include <stdio.h>

#include "test.h"

int test_fail, test_count;

void test_gsm(const char *fixtures);
void test_frn(void);

int main(int argc, char **argv) {
    const char *fx = argc > 1 ? argv[1] : "test/fixtures";
    printf("GSM 06.10:\n");
    test_gsm(fx);
    printf("FRN-Protokoll:\n");
    test_frn();
    printf("%d von %d Prüfungen bestanden\n", test_count - test_fail, test_count);
    return test_fail ? 1 : 0;
}
