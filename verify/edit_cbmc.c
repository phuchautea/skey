/* Symbolic caller for the production suffix editor. No test-vector assumptions. */
#include "edit.h"
#include <assert.h>

extern uint8_t nondet_u8(void);
extern uint32_t nondet_u32(void);

int main(void)
{
    uint32_t before[SK_CAPACITY], after[SK_CAPACITY];
    uint8_t n = nondet_u8();
    uint8_t m = nondet_u8();
    __CPROVER_assume(n <= SK_CAPACITY && m <= SK_CAPACITY);

    for (unsigned i = 0; i < SK_CAPACITY; ++i) {
        before[i] = nondet_u32();
        after[i] = nondet_u32();
    }

    sk_edit e;
    sk_make_edit(before, n, after, m, &e);
    assert(e.erase_count <= n);
    assert(e.insert_count <= m);
    unsigned kept = (unsigned)n - e.erase_count;
    assert(kept + e.insert_count == m);
    if (kept < n && kept < m) {
        assert(before[kept] != after[kept]);
    }

    /* One universally quantified element avoids a third variable-length copy. */
    unsigned k = nondet_u8();
    if (k < m) {
        uint32_t actual = k < kept ? before[k] : e.insert[k - kept];
        assert(actual == after[k]);
    }
    return 0;
}
