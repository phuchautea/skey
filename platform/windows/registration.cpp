// Explicit regsvr32 entry points. Nothing registers or activates on DLL load.
#include "host.hpp"
#include <cwchar>
#include <iterator>

namespace sk_win {
HMODULE module = nullptr;
}

BOOL WINAPI DllMain(HINSTANCE dll, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) sk_win::module = dll;
    return TRUE;
}

namespace {
using namespace sk_win;
constexpr LANGID language = MAKELANGID(LANG_VIETNAMESE, SUBLANG_DEFAULT);

HRESULT write_com(const wchar_t *file, bool *created=nullptr) {
    wchar_t guid[40]{}, key[128]{};
    if (!StringFromGUID2(service_id, guid, static_cast<int>(std::size(guid)))) return E_FAIL;
    if (std::swprintf(key, std::size(key), L"SOFTWARE\\Classes\\CLSID\\%ls", guid) <= 0)
        return E_FAIL;
    if (!file) {
        const LSTATUS status = RegDeleteTreeW(HKEY_LOCAL_MACHINE, key);
        return status == ERROR_FILE_NOT_FOUND ? S_OK : HRESULT_FROM_WIN32(status);
    }
    HKEY root = nullptr;
    DWORD disposition = 0;
    LSTATUS status = RegCreateKeyExW(HKEY_LOCAL_MACHINE, key, 0, nullptr, 0,
                                    KEY_WRITE, nullptr, &root, &disposition);
    if (status != ERROR_SUCCESS) return HRESULT_FROM_WIN32(status);
    if (created) *created=disposition==REG_CREATED_NEW_KEY;
    status = RegSetKeyValueW(root, L"InprocServer32", nullptr, REG_SZ, file,
                             static_cast<DWORD>((std::wcslen(file) + 1) * sizeof(wchar_t)));
    if (status == ERROR_SUCCESS) {
        constexpr wchar_t threading[] = L"Apartment";
        status = RegSetKeyValueW(root, L"InprocServer32", L"ThreadingModel",
                                 REG_SZ, threading, sizeof(threading));
    }
    RegCloseKey(root);
    if (status != ERROR_SUCCESS && disposition == REG_CREATED_NEW_KEY)
        RegDeleteTreeW(HKEY_LOCAL_MACHINE, key);
    return HRESULT_FROM_WIN32(status);
}

// SDK msctf GUIDs missing from MinGW's uuid library.
#ifdef __MINGW32__
constexpr GUID GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT = {0x13a016df,0x560b,0x46cd,{0x94,0x7a,0x4c,0x3a,0xf1,0xe0,0xe3,0x5d}};
constexpr GUID GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT = {0x25504fb4,0x7bab,0x4bc1,{0x9c,0x69,0xcf,0x81,0x89,0x0f,0x0e,0xf5}};
constexpr GUID GUID_TFCAT_TIPCAP_UIELEMENTENABLED = {0x49d2f9cf,0x1f5e,0x11d7,{0xa6,0xd3,0x00,0x06,0x5b,0x84,0x43,0x5c}};
#endif
const GUID *const capabilities[] = {
    &GUID_TFCAT_TIP_KEYBOARD, &GUID_TFCAT_TIPCAP_IMMERSIVESUPPORT,
    &GUID_TFCAT_TIPCAP_SYSTRAYSUPPORT, &GUID_TFCAT_TIPCAP_UIELEMENTENABLED
};

HRESULT registered(HRESULT hr) {
    return hr==TF_E_ALREADY_EXISTS || hr==HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS) ? S_OK : hr;
}

HRESULT update(bool install) {
    Ref<ITfInputProcessorProfiles> profiles;
    Ref<ITfCategoryMgr> categories;
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr,
                                  CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&profiles.p));
    if (FAILED(hr)) return hr;
    hr = CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                          IID_PPV_ARGS(&categories.p));
    if (FAILED(hr)) return hr;

    if (install) {
        wchar_t file[MAX_PATH];
        const DWORD n = GetModuleFileNameW(module, file, MAX_PATH);
        if (!n) return HRESULT_FROM_WIN32(GetLastError());
        if (n == MAX_PATH) return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
        bool created=false;
        hr = write_com(file,&created);
        if (FAILED(hr)) return hr;
        hr = registered(profiles->Register(service_id));
        if (SUCCEEDED(hr))
            hr = registered(profiles->AddLanguageProfile(service_id, language, profile_id,
                    profile_name, static_cast<ULONG>(std::size(profile_name) - 1), file, n, 0));
        for (auto category : capabilities) {
            if (FAILED(hr)) break;
            hr = registered(categories->RegisterCategory(service_id, *category, service_id));
        }
        // NSIS restores the old binaries on failed upgrades. Keep their
        // existing profile and CLSID intact; only roll back a new install.
        if (SUCCEEDED(hr) || !created) return hr;
    }
    HRESULT category = S_OK;
    for (auto id : capabilities) {
        const HRESULT result = categories->UnregisterCategory(service_id, *id, service_id);
        if (FAILED(result)) category = result;
    }
    HRESULT profile = profiles->RemoveLanguageProfile(service_id, language, profile_id);
    HRESULT service = profiles->Unregister(service_id);
    HRESULT registry = write_com(nullptr);
    if (install) return hr;
    if (FAILED(registry)) return registry;
    if (FAILED(service)) return service;
    return FAILED(profile) ? profile : category;
}

HRESULT registration(bool install) {
    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(init) && init != RPC_E_CHANGED_MODE) return init;
    const HRESULT hr = update(install);
    if (SUCCEEDED(init)) CoUninitialize();
    return hr;
}
}

STDAPI DllRegisterServer() { return registration(true); }
STDAPI DllUnregisterServer() { return registration(false); }
