// Apply the returned edits independently of sk_state. All inputs are printable
// ASCII records terminated by LF. No part of this code is timed.
#include "skey.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void emit(uint32_t c) {
    if (c <= 127) putchar((int)c);
    else if (c < 2048) {
        putchar((int)(192u | (c >> 6)));
        putchar((int)(128u | (c & 63u)));
    } else if (c < 65536) {
        putchar((int)(224u | (c >> 12)));
        putchar((int)(128u | ((c >> 6) & 63u)));
        putchar((int)(128u | (c & 63u)));
    } else abort();
}

int main(int argc, char **argv) {
    if (argc > 2 || (argc == 2 && strcmp(argv[1], "--vni"))) return 2;
    const uint8_t method = argc == 2 ? SK_VNI : SK_TELEX;
    sk_state state;
    if (!sk_init(&state, method)) abort();
    uint32_t active[SK_CAPACITY];
    unsigned n = 0;
    int c;
    while ((c = getchar()) != EOF) {
        sk_transition t;
        if (!sk_step(&state, c == '\n' ? ' ' : (uint32_t)c, &t)) abort();
        if (t.edit.erase_count > n) abort();
        n -= t.edit.erase_count;
        if (n + t.edit.insert_count > SK_CAPACITY) abort();
        for (unsigned j=0; j<t.edit.insert_count; ++j) active[n++] = t.edit.insert[j];
        if (t.action != SK_EDIT) {
            for (unsigned j=0; j<n; ++j) emit(active[j]);
            putchar(c);
            n = 0;
        } else if (c == '\n') abort();
        if (n != t.next.length) abort();
        for (unsigned j=0; j<n; ++j) if (active[j] != t.next.text[j]) abort();
        state = t.next;
        if (c == '\n' && !sk_init(&state, method)) abort();
    }
    return ferror(stdin) || ferror(stdout);
}
