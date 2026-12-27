/* Verify the actual C vowel pair selector and rewrite. The caller has
 * already excluded the onset (e.g. qu) from the two-vowel nucleus. */
#include "compose.c"
#include <assert.h>

extern unsigned nondet_unsigned(void);

int main(void)
{
    unsigned a = nondet_unsigned(), b = nondet_unsigned();
    unsigned tone = nondet_unsigned(), closed = nondet_unsigned();
    unsigned modern = nondet_unsigned();
    __CPROVER_assume(a < 144 && b < 144 && tone < 6 && closed < 2 && modern < 2);
    uint32_t p[3] = { forms[a], forms[b], 'n' };
    const nucleus pair = {0, 2};
    const unsigned x = a / 12, y = b / 12;
    /* Independent specification. Rightmost vowel with a priority
     * diacritic wins, then syllable ending, then orthographic preference. */
    const unsigned priority = (1u << BREVE) | (1u << A_HAT) | (1u << E_HAT) |
                              (1u << O_HAT) | (1u << O_HORN);
    const int special = x * 12 + y == O * 12 + A ||
                        x * 12 + y == O * 12 + E ||
                        x * 12 + y == U * 12 + Y;
    unsigned expected = (priority >> y) & 1u ? 1u :
                        (priority >> x) & 1u ? 0u :
                        (closed || (modern && special)) ? 1u : 0u;
    assert(tone_position(p, pair, 2 + closed, modern) == expected);
    place_tone(p, pair, 2 + closed, tone, modern);
    assert(p[0] == forms[a / 6 * 6 + (expected ? 0 : tone)]);
    assert(p[1] == forms[b / 6 * 6 + (expected ? tone : 0)]);
    assert(p[2] == 'n');
}
