#include "replay.h"

static void rejected(void)
{
    sk_state s = {0};
    sk_transition t;
    unsigned char saved[sizeof t];
    memset(&t, 0x55, sizeof t);
    memcpy(saved, &t, sizeof t);
    CHECK(!sk_step_rules(NULL, 'a', SK_SIMPLE1, &t));
    CHECK(!sk_step_rules(&s, 'a', SK_FJWZ, NULL));
    CHECK(!sk_step_rules(&s, 'a', SK_SIMPLE1 | SK_SIMPLE2, &t));
    CHECK(!sk_step_rules(&s, 'a', 64, &t));
    CHECK(!sk_step_rules(&s, 0xd800, SK_NO_SPELL, &t));
    CHECK(!sk_step_rules(&s, 0x110000, SK_STRICT, &t));
    s.method = SK_VNI;
    CHECK(!sk_step_rules(&s, 'a', SK_SIMPLE1, &t));
    CHECK(!sk_step_rules(&s, 'a', SK_SIMPLE2, &t));
    s.raw_length = 33;
    CHECK(!sk_step_rules(&s, 'a', SK_NO_RESTORE, &t));
    CHECK(!memcmp(saved, &t, sizeof t));
}

int main(void)
{
    rejected();
    const char keys[] = "aowwWWFJwzeeioufjsrdxzsfnmthpcao0123456789\b\033 ,";
    uint32_t seed = 124;
    unsigned cases = 0;
    for (unsigned mode = 0; mode < 4; ++mode) {
        for (uint8_t flags = 0; flags < 64; ++flags) {
            if ((flags & 3) == 3 || ((mode & 1) && (flags & 3))) continue;
            editor e = {0};
            CHECK(sk_init_options(&e.state, (uint8_t)(mode & 1), (uint8_t)(mode >> 1)));
            for (unsigned i = 0; i < 16384; ++i) {
                seed ^= seed << 13;
                seed ^= seed >> 17;
                seed ^= seed << 5;
                replay_rules(&e, (uint8_t)keys[seed % (sizeof keys - 1)], flags);
            }
            ++cases;
        }
    }
    CHECK(cases == 128);
    printf("%u valid mode/style/policy combinations, %u transitions passed\n",
           cases, cases * 16384);
    return 0;
}
