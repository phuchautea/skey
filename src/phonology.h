#ifndef SKEY_PHONOLOGY_H
#define SKEY_PHONOLOGY_H
#include "skey.h"

/* Nonzero iff the displayed spelling can be extended after folding the
 * mutable marks, or is acceptable as-is at a word boundary, respectively. */
int sk_prefix_possible(const uint32_t *text, uint8_t n);
int sk_final_allowed(const uint32_t *text, uint8_t n);
#endif
