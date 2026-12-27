#ifndef SKEY_COMPOSE_H
#define SKEY_COMPOSE_H
#include "skey.h"

/* Called with room for one additional raw and one displayed character. */
void sk_compose(sk_state *s, uint32_t key);
#endif
