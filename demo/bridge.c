/* One instance per playground. The library itself owns no global session. */
#include "skey.h"

static sk_state current;
static sk_transition last;
static uint8_t rules;

void reset(uint32_t mode, uint32_t modern, uint32_t mask)
{
    /* Ignore unsupported policy bits and incompatible imported variants. */
    rules = (uint8_t)(mask & 63u);
    if (mode == SK_VNI || (rules & 3u) == 3u) rules &= (uint8_t)~3u;
    sk_init_options(&current, mode == SK_VNI ? SK_VNI : SK_TELEX, modern == 1);
    last.edit.erase_count = last.edit.insert_count = 0;
}

int step(uint32_t key)
{
    if (!(rules ? sk_step_rules(&current, key, rules, &last)
                : sk_step(&current, key, &last))) return -1;
    current = last.next;
    return last.action;
}

unsigned len(void) { return current.length; }
uint32_t at(unsigned index) { return index < current.length ? current.text[index] : 0; }
unsigned erased(void) { return last.edit.erase_count; }
unsigned added(void) { return last.edit.insert_count; }
uint32_t inserted(unsigned i)
{
    return i < last.edit.insert_count ? last.edit.insert[i] : 0;
}
