/* Repeat the Linux comparison workload without measuring startup or I/O.
 * Build this file unchanged against both versions. The optional variant
 * (-DSK_OPTIONAL) exercises the same key stream with non-default rules. */
#define _POSIX_C_SOURCE 200809L
#include "skey.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static unsigned char keys[1024 * 1024];
static size_t count;

static uint32_t batch(unsigned rounds, uint8_t flags)
{
    uint32_t sum = 0;
    for (unsigned j = 0; j < rounds; ++j) {
        sk_state state;
        if (!sk_init(&state, SK_TELEX)) abort();
        for (size_t i = 0; i < count; ++i) {
            sk_transition t;
            const uint32_t k = keys[i] == '\n' ? ' ' : keys[i];
#ifdef SK_OPTIONAL
            if (!sk_step_rules(&state, k, flags, &t)) abort();
#else
            (void)flags;
            if (!sk_step(&state, k, &t)) abort();
#endif
            sum = sum * 33u + t.edit.erase_count + t.edit.insert_count;
            state = t.next;
            if (keys[i] == '\n' && !sk_init(&state, SK_TELEX)) abort();
        }
    }
    return sum;
}

static double seconds(clockid_t clock)
{
    struct timespec now;
    if (clock_gettime(clock, &now)) abort();
    return now.tv_sec + now.tv_nsec * 1e-9;
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    const unsigned long mask = strtoul(argv[1], NULL, 10);
    if (mask > 63) return 2;
    uint8_t flags = (uint8_t)mask;
    count = fread(keys, 1, sizeof keys, stdin);
    if (!count || !feof(stdin) || ferror(stdin) || keys[count - 1] != '\n') return 2;
    uint32_t warm = batch(1, flags);
    const unsigned rounds = 20;
    double start = seconds(CLOCK_MONOTONIC);
    double cpu = seconds(CLOCK_PROCESS_CPUTIME_ID);
    uint32_t checksum = batch(rounds, flags);
    cpu = seconds(CLOCK_PROCESS_CPUTIME_ID) - cpu;
    double elapsed = seconds(CLOCK_MONOTONIC) - start;
    printf("%zu,%u,%u,%.6f,%.6f\n", count * rounds, warm, checksum,
           1e9 * elapsed / (count * rounds), 1e9 * cpu / (count * rounds));
    return 0;
}
