/* Inspect the actual compiled tables, with no public ABI for test hooks. */
#include <stdio.h>
#include "../src/phonology.c"

static void dump(unsigned states, const uint8_t edges[][SK_COLUMNS], const uint8_t *accept)
{
    printf("%u\n", states);
    for (unsigned q = 0; q < states; ++q) {
        printf("%u", (unsigned)accept[q]);
        for (unsigned c = 0; c < SK_COLUMNS; ++c) printf(" %u", (unsigned)edges[q][c]);
        putchar('\n');
    }
}

int main(void)
{
    dump(SK_PREFIX_STATES, prefix_edges, prefix_accept);
    dump(SK_FINAL_STATES, final_edges, final_accept);
    for (uint32_t c = 0; c <= 0x1ef9; ++c) {
        unsigned tone = 0;
        unsigned letter = symbol(c, 1, &tone);
        printf("%u %u %u\n", symbol(c, 0, &tone), letter, tone);
    }
    return ferror(stdout);
}
