#include "replay.h"
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (!size) return 0;
    editor e = {0};
    CHECK(sk_init_options(&e.state, data[0] & 1, (data[0] >> 1) & 1));
    uint8_t rules = data[0] >> 2;
    if (e.state.method == SK_VNI || (rules & 3) == 3) rules &= 60;
    for (size_t i = 1; i < size; ++i) replay_rules(&e, data[i], rules);
    return 0;
}
