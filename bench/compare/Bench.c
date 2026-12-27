#include "Bench.h"
#include "skey.h"
#include <stdlib.h>
static inline void feed(sk_state *s, unsigned char c, uint32_t *sum) {
    sk_transition t;
    if(!sk_step(s, c, &t)) abort();
    *sum = *sum * 33u + t.edit.erase_count + t.edit.insert_count;
    *s = t.next;
}
uint32_t run_skey_word(unsigned n) {
    sk_state s;
    uint32_t sum = 0;
    const unsigned char word[]="truowngf ";
    if (!sk_init(&s, SK_TELEX)) abort();
    for (unsigned i=0;i<n;i++) feed(&s, word[i % (sizeof word - 1)], &sum);
    return sum;
}
uint32_t run_skey_corpus(const uint8_t *flat, unsigned n) {
    sk_state s;
    uint32_t sum = 0;
    if (!sk_init(&s, SK_TELEX)) abort();
    for (unsigned i=0;i<n;i++) {
        if (flat[i]) feed(&s,flat[i],&sum);
        else if (!sk_init(&s, SK_TELEX)) abort();
    }
    return sum;
}
