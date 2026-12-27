#pragma once
#include "keyboard.hpp"
#include "key.hpp"

namespace sk_win {
// Reused storage: one bounded SendInput batch, including a delimiter if
// a repair/expansion has to precede it in the system input queue.
struct HookBatch {
    // Extra headroom for modifier release/restore, Alt menu-mask, and autocomplete throwaway.
    INPUT events[2*(SK_CAPACITY+1024+1)+20]{};
    UINT count=0;
    void key(WORD vk, bool up, WORD unit=0);
    void pair(WORD vk, WORD unit=0);
};

struct HookEngine {
    Preferences prefs;
    HookBatch batch;
    bool toggled=false;
    HookEngine() { trigger.reserve(SK_CAPACITY); }
    void reset();
    void focus(Preferences next, bool changedFocus=true);
    void mouse(WPARAM message);
    bool dispatch(const KBDLLHOOKSTRUCT &event, const BYTE *keys, HKL layout,
                  decltype(&ToUnicodeEx) translate=ToUnicodeEx);
private:
    sk_state word{};
    sk_macro macro{};
    std::wstring trigger;
    WORD armed=0;
    DWORD held=0;
    bool plan(UINT vk, uint32_t scalar, const BYTE *keys, bool releasing=false);
};

// Called only by the companion's message thread.
namespace hook {
inline constexpr UINT refreshMessage=WM_APP+16;
inline constexpr UINT toggleMessage=WM_APP+17;
bool start(HWND owner);
void stop();
void refresh();
void saveToggle();
}
}
