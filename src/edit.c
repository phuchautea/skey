#include "edit.h"

void sk_make_edit(const uint32_t *before, uint8_t n,
                  const uint32_t *after, uint8_t m, sk_edit *edit)
{
    uint8_t keep = 0;
    /*@
      loop invariant 0 <= keep <= n && keep <= m;
      loop invariant \forall integer k; 0 <= k < keep ==> before[k] == after[k];
      loop assigns keep;
      loop variant n - keep;
    */
    while (keep < n && keep < m && before[keep] == after[keep]) {
        ++keep;
    }
    edit->erase_count = (uint8_t)(n - keep);
    edit->insert_count = (uint8_t)(m - keep);

    uint8_t i = 0;
    /*@
      loop invariant 0 <= i <= m - keep;
      loop invariant \forall integer k; 0 <= k < i ==>
                       edit->insert[k] == after[keep + k];
      loop assigns i, edit->insert[0 .. SK_CAPACITY - 1];
      loop variant m - keep - i;
    */
    while (i < m - keep) {
        edit->insert[i] = after[keep + i];
        ++i;
    }
}
