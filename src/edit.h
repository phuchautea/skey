#ifndef SKEY_EDIT_H
#define SKEY_EDIT_H

#include "skey.h"

/* Replace the shortest suffix that turns before[0,n) into after[0,m).
 * Counts are in Unicode scalars, never UTF-16 offsets or synthetic keystrokes.
 * Only insert[0,insert_count) is written. Input buffers may alias each other. */
/*@
  requires n <= SK_CAPACITY && m <= SK_CAPACITY;
  requires \valid_read(before + (0 .. SK_CAPACITY - 1));
  requires \valid_read(after + (0 .. SK_CAPACITY - 1));
  requires \valid(edit);
  requires \separated(edit, before + (0 .. SK_CAPACITY - 1));
  requires \separated(edit, after + (0 .. SK_CAPACITY - 1));
  assigns *edit;
  ensures erase_bound: edit->erase_count <= n;
  ensures insert_bound: edit->insert_count <= m;
  ensures size: n - edit->erase_count == m - edit->insert_count;
  ensures retained: \forall integer k; 0 <= k < n - edit->erase_count ==>
                       before[k] == after[k];
  ensures replaced: \forall integer k; 0 <= k < edit->insert_count ==>
                       edit->insert[k] == after[m - edit->insert_count + k];
  ensures maximal: edit->erase_count == 0 || edit->insert_count == 0 ||
                   before[n - edit->erase_count] != after[m - edit->insert_count];
*/
void sk_make_edit(const uint32_t *before, uint8_t n,
                  const uint32_t *after, uint8_t m, sk_edit *edit);

#endif
