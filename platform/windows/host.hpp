#pragma once
#include <windows.h>
#include <msctf.h>
#include "skey.h"

// MinGW's msctf.h omits the Win8 extension.
#ifndef __ITfTextInputProcessorEx_INTERFACE_DEFINED__
struct ITfTextInputProcessorEx : ITfTextInputProcessor {
    virtual HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr *, TfClientId, DWORD) = 0;
};
__CRT_UUID_DECL(ITfTextInputProcessorEx,0x6e4e2102,0xf9cd,0x433d,0xb4,0x96,0x30,0x3c,0xe0,0x3a,0x65,0x07)
#endif

namespace sk_win {
inline constexpr CLSID service_id = {0x644370d1,0x8741,0x4797,{0x98,0x8d,0x60,0x7b,0x9e,0x8f,0xd3,0xb2}};
inline constexpr GUID profile_id = {0x22b7069a,0x52fc,0x4450,{0xb6,0xaf,0xd5,0x13,0xf5,0xa4,0x60,0x92}};
inline constexpr wchar_t profile_name[] = L"SKey";
extern HMODULE module;

// Own one COM reference. Only accept out parameters and explicit transfers.
template<class T> struct Ref {
    T *p;
    explicit Ref(T *object = nullptr) : p(object) {}
    Ref(const Ref &) = delete;
    Ref &operator=(const Ref &) = delete;
    ~Ref() { reset(); }
    void reset(T *object = nullptr) {
        T *old = p;
        p = object;
        if (old) old->Release();
    }
    T *operator->() const { return p; }
    HRESULT query(IUnknown *object) {
        reset();
        return object->QueryInterface(IID_PPV_ARGS(&p));
    }
};
}
