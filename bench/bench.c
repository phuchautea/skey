/* Aggregate cost per input, including validation, edit generation and state
 * adoption. All clock calls are outside the hot loop. */
#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "skey.h"
#ifdef _WIN32
#include <windows.h>
static double seconds(void)
{
    LARGE_INTEGER now, freq;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart / (double)freq.QuadPart;
}
#else
#include <time.h>
static double seconds(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) abort();
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}
#endif

static void measure(const char *name, uint8_t method, const char *input)
{
    const size_t n = strlen(input);
    const unsigned rounds = (unsigned)(300000 / n);
    double samples[11];
    uint32_t sum = 0;
    for (int pass = -1; pass < 11; ++pass) {
        sk_state state;
        sk_init(&state, method);
        double start = seconds();
        for (unsigned r = 0; r < rounds; ++r) {
            for (size_t i = 0; i < n; ++i) {
                sk_transition t;
                if (!sk_step(&state, (uint8_t)input[i], &t)) abort();
                sum = sum * 33u + t.edit.insert[0] + t.edit.erase_count + t.action;
                state = t.next;
            }
        }
        double elapsed = (seconds()-start)*1e9 / ((double)rounds*(double)n);
        if (pass < 0) continue;
        int at = pass;
        while (at && samples[at-1] > elapsed) {
            samples[at] = samples[at-1];
            --at;
        }
        samples[at] = elapsed;
    }
    printf("%-12s %7.2f ns/key  [%.2f, %.2f]   %08x\n",
           name, samples[5], samples[0], samples[10], (unsigned)sum);
}

int main(void)
{
    puts("Core only, median of 11 batch averages [min, max], checksum");
    measure("Boundary", SK_TELEX, " .,!\t ");
    measure("Telex", SK_TELEX, "Tooi yeeu tieengs Vieetj! truowngf dduowcj ");
    measure("VNI", SK_VNI, "To6i ye6u tie61ng Vie65t! truo7ng2 d9uo7c5 ");
    measure("Undo", SK_TELEX, "iaw\b\b as\033 ddawngj\b\b tieengs\033 ");
    measure("Overflow", SK_TELEX, "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbas ");
    return 0;
}
