// A registration-free ABI check. Run only against the DLL built by this test.
#include "host.hpp"
#include "resources.h"
#include <cstring>
#include <cstdio>

using namespace sk_win;

template<class Function> Function load(HMODULE dll, const char *name_) {
    FARPROC entry = GetProcAddress(dll, name_);
    Function target{};
    static_assert(sizeof(entry) == sizeof(target));
    std::memcpy(&target, &entry, sizeof(target));
    return target;
}

static int check(HMODULE dll) {
    const auto make = load<HRESULT (STDAPICALLTYPE *)(REFCLSID, REFIID, void **)>(
        dll, "DllGetClassObject");
    const auto idle = load<HRESULT (STDAPICALLTYPE *)()>(dll, "DllCanUnloadNow");
    if (!make || !idle || !GetProcAddress(dll, "DllRegisterServer") ||
        !GetProcAddress(dll, "DllUnregisterServer")) return 2;
    if (idle() != S_OK) return 3;
    if (!LoadIconW(dll, MAKEINTRESOURCEW(ID_APPICON))) return 12;
    {
        Ref<IClassFactory> factory;
        if (make(service_id, IID_PPV_ARGS(&factory.p)) != S_OK || !factory.p) return 4;
        if (idle() != S_FALSE) return 5;
        Ref<ITfTextInputProcessorEx> processor;
        if (factory->CreateInstance(nullptr, IID_PPV_ARGS(&processor.p)) != S_OK ||
            !processor.p) return 6;
        factory.reset();
        if (idle() != S_FALSE) return 7;
        Ref<ITfKeyEventSink> keys;
        if (FAILED(keys.query(processor.p))) return 8;
        BOOL eat = TRUE;
        if (keys->OnTestKeyDown(nullptr, 'A', 0, &eat) != S_OK || eat) return 9;
        if (processor->Deactivate() != S_OK) return 10;
    }
    return idle() == S_OK ? 0 : 11;
}

int wmain(int argc, wchar_t **argv) {
    if (argc != 2) return 1;
    HMODULE dll = LoadLibraryW(argv[1]);
    if (!dll) {
        std::fprintf(stderr, "LoadLibraryW failed (%lu)\n", GetLastError());
        return 1;
    }
    const int result = check(dll);
    FreeLibrary(dll);
    if (result) std::fprintf(stderr, "TSF ABI check %d failed\n", result);
    return result;
}
