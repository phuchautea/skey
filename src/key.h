#ifndef SKEY_KEY_H
#define SKEY_KEY_H
#include <stdint.h>

static inline int scalar(uint32_t k)
{
    return k <= 0x10ffffu && !(k >= 0xd800u && k <= 0xdfffu);
}

static inline int ascii_letter(uint32_t k)
{
    k |= 32u;
    return k >= 'a' && k <= 'z';
}

static inline int ascii_digit(uint32_t k)
{
    return k >= '0' && k <= '9';
}
#endif
