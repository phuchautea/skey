#pragma once
#include "resources.h"
#include "settings.hpp"
#include <shellapi.h>
#include <cwchar>

namespace sk_win {
struct Tray {
    static constexpr UINT message=WM_APP+7;
    UINT restartMessage=0;
    bool installed=false;
    std::wstring exe,path;
    Preferences effective;
    void rememberForeground(HWND w) {
        HWND foreground=GetForegroundWindow();
        if (!foreground || GetAncestor(foreground,GA_ROOTOWNER)==w) return;
        wchar_t cls[100]{};
        GetClassNameW(foreground,cls,100);
        if (!lstrcmpW(cls,L"Shell_TrayWnd") || !lstrcmpW(cls,L"Shell_SecondaryTrayWnd") ||
            !lstrcmpW(cls,L"NotifyIconOverflowWindow") || !lstrcmpW(cls,L"TopLevelWindowForOverflowXamlIsland") ||
            !lstrcmpW(cls,L"#32768")) return;
        auto current=processPath(foreground);
        if (current.empty()) return;
        path=std::move(current);
        exe=baseName(path);
    }
    static HICON icon(const Preferences &prefs) {
        const int id=prefs.excluded?IDI_TRAY_OFF:prefs.enabled?IDI_TRAY_V:IDI_TRAY_E;
        return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(id),
            IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_DEFAULTCOLOR));
    }
    void refresh(HWND w,bool observe=true) {
        if (observe) rememberForeground(w);
        auto next=Preferences::readForApp(exe,path,false);
        bool changed=!installed || next.enabled!=effective.enabled || next.excluded!=effective.excluded;
        effective=std::move(next);
        if (!changed) return;
        NOTIFYICONDATAW data{};
        data.cbSize=sizeof(data);
        data.hWnd=w;
        data.uID=1;
        data.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;
        data.uCallbackMessage=message;
        data.hIcon=icon(effective);
        lstrcpynW(data.szTip,effective.excluded?L"SKey · Đang loại trừ":
                  effective.enabled?L"SKey · Tiếng Việt":L"SKey · Tiếng Anh",128);
        installed=Shell_NotifyIconW(installed?NIM_MODIFY:NIM_ADD,&data)!=FALSE;
        if (data.hIcon) DestroyIcon(data.hIcon);
    }
    void notifyUpdate(HWND w,const ReleaseInfo &release) const {
        if (!installed) return;
        auto label=release.label();
        wchar_t last[64]{};
        DWORD size=sizeof(last);
        if (RegGetValueW(HKEY_CURRENT_USER,settings_key,L"LastUpdateNotice",RRF_RT_REG_SZ,
                         nullptr,last,&size)==ERROR_SUCCESS && label==last) return;
        NOTIFYICONDATAW data{};
        data.cbSize=sizeof(data);
        data.hWnd=w;
        data.uID=1;
        data.uFlags=NIF_INFO;
        data.dwInfoFlags=NIIF_INFO|NIIF_RESPECT_QUIET_TIME;
        lstrcpynW(data.szInfoTitle,label.c_str(),64);
        lstrcpynW(data.szInfo,L"Đã có phiên bản mới. Nhấn để cập nhật.",256);
        if (Shell_NotifyIconW(NIM_MODIFY,&data))
            RegSetKeyValueW(HKEY_CURRENT_USER,settings_key,L"LastUpdateNotice",REG_SZ,
                            label.c_str(),static_cast<DWORD>((label.size()+1)*sizeof(wchar_t)));
    }
    void remove(HWND w) {
        NOTIFYICONDATAW data{};
        data.cbSize=sizeof(data);
        data.hWnd=w;
        data.uID=1;
        if (installed) Shell_NotifyIconW(NIM_DELETE,&data);
        installed=false;
    }
};
}
