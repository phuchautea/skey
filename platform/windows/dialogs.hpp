#pragma once
#include "settings.hpp"
#include "resources.h"
#include "painting.hpp"
#include <commdlg.h>
#include <uxtheme.h>

namespace sk_win {
inline bool confirmInstall(HWND parent,const ReleaseInfo &release) {
    auto prompt=L"Đã tải và xác thực "+release.label()+L". Cài đặt ngay?";
    return MessageBoxW(parent,prompt.c_str(),L"SKey",MB_YESNO|MB_ICONQUESTION)==IDYES;
}

inline std::wstring chordName(WORD chord) {
    if (!chord) return L"Không dùng";
    std::wstring text;
    auto append=[&](const std::wstring &s) {
        if (!text.empty()) text+=L" + ";
        text+=s;
    };
    if (HIBYTE(chord)&HOTKEYF_CONTROL) append(L"Ctrl");
    if (HIBYTE(chord)&HOTKEYF_ALT) append(L"Alt");
    if (HIBYTE(chord)&HOTKEYF_SHIFT) append(L"Shift");
    BYTE key=LOBYTE(chord);
    if (key==VK_SPACE) append(L"Space");
    else if (key==VK_ESCAPE) append(L"Esc");
    else if (key>=VK_F1 && key<=VK_F12) append(L"F"+std::to_wstring(key-VK_F1+1));
    else if (key) append(std::wstring(1,key));
    return text;
}

inline std::wstring openFile(HWND parent,bool app) {
    wchar_t file[2048]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize=sizeof(ofn);
    ofn.hwndOwner=parent;
    ofn.lpstrFilter=app ? L"Ứng dụng (*.exe)\0*.exe\0" :
        L"Văn bản (*.txt, *.tsv)\0*.txt;*.tsv\0Tất cả tệp\0*.*\0";
    ofn.lpstrFile=file;
    ofn.nMaxFile=2048;
    ofn.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_DONTADDTORECENT;
    return GetOpenFileNameW(&ofn) ? file : std::wstring{};
}

inline bool readText(const std::wstring &path,std::wstring &text) {
    HANDLE file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                            FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
    if (file==INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    bool ok=GetFileType(file)==FILE_TYPE_DISK && GetFileSizeEx(file,&size) &&
            size.QuadPart>0 && size.QuadPart<=2*macro_limit;
    DWORD length=ok?size.LowPart:0, n=0;
    std::vector<unsigned char> bytes(length);
    if (ok) ok=ReadFile(file,bytes.data(),length,&n,nullptr) && n==length;
    CloseHandle(file);
    if (!ok) return false;
    if (n>=2 && ((bytes[0]==255 && bytes[1]==254) || (bytes[0]==254 && bytes[1]==255))) {
        if ((n%2)!=0) return false;
        const DWORD high=bytes[0]==255?1:0;
        text.clear();
        for (DWORD i=2;i<n;i+=2)
            text+=static_cast<wchar_t>((bytes[i+high]<<8)|bytes[i+1-high]);
    } else {
        text.resize(n);
        int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,
            reinterpret_cast<const char *>(bytes.data()),n,text.data(),n);
        if (!count) return false;
        text.resize(count);
    }
    return text.find(L'\0')==std::wstring::npos;
}

// Publish only a complete export. Existing files survive a failed write.
inline bool writeText(const std::wstring &path,const std::wstring &text) {
    const auto count=static_cast<int>(text.size());
    auto n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),count,nullptr,0,nullptr,nullptr);
    if (!n) return false;
    std::vector<char> data(static_cast<size_t>(n));
    if (WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,text.data(),count,data.data(),n,
                            nullptr,nullptr)!=n) return false;
    auto pending=path+L".skey.tmp";
    HANDLE file=CreateFileW(pending.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (file==INVALID_HANDLE_VALUE) return false;
    DWORD length=static_cast<DWORD>(data.size()),written=0;
    bool ok=WriteFile(file,data.data(),length,&written,nullptr) && written==length && FlushFileBuffers(file);
    CloseHandle(file);
    if (ok && MoveFileExW(pending.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(pending.c_str());
    return false;
}

struct SettingsDialog {
    int dialog;
    Preferences &prefs;
    std::wstring current;
    bool dark;
    WORD toggle,restoreKey;
    std::wstring selected;
    std::vector<std::wstring> names;

    void theme(HWND w) const {
        ui::themeFrame(w,dark);
        for (HWND child=GetWindow(w,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)) {
            // Explorer leaves the closed combo white. Use the file dialog
            // theme for its dropdown and for the matching edit frames.
            const int id=GetDlgCtrlID(child);
            const bool input=id==I_NAME || (id==I_VALUE && !macroPage()) ||
                             id==I_TOGGLE || id==I_RESTORE;
            const auto style=input?L"DarkMode_CFD":L"DarkMode_Explorer";
            if (!dark || FAILED(SetWindowTheme(child,style,nullptr)))
                SetWindowTheme(child,L"Explorer",nullptr);
        }
        RedrawWindow(w,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
    }
    INT_PTR colors(HWND child,HDC dc,UINT msg) const {
        const auto &p=dark?ui::night:ui::day;
        // Read-only shortcut edits send WM_CTLCOLORSTATIC.
        const int id=GetDlgCtrlID(child);
        const bool input=msg==WM_CTLCOLOREDIT || msg==WM_CTLCOLORLISTBOX ||
                         (msg==WM_CTLCOLORSTATIC && (id==I_TOGGLE || id==I_RESTORE));
        const auto background=ui::rgb(input?p.card:p.paper);
        SetTextColor(dc,ui::rgb(p.ink));
        SetBkColor(dc,background);
        SetDCBrushColor(dc,background);
        return reinterpret_cast<INT_PTR>(GetStockObject(DC_BRUSH));
    }
    static void warn(HWND w,const std::wstring &msg) {
        MessageBoxW(w,msg.c_str(),L"SKey",MB_ICONWARNING);
    }
    static LRESULT CALLBACK capture(HWND w,UINT msg,WPARAM vk,LPARAM l,UINT_PTR id,DWORD_PTR data) {
        if (msg==WM_GETDLGCODE && vk!=VK_TAB && vk!=VK_RETURN) return DLGC_WANTALLKEYS;
        if ((msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN) && vk!=VK_TAB && vk!=VK_RETURN) {
            auto chord=vk==VK_BACK||vk==VK_DELETE?static_cast<WORD>(0):chordFor(vk);
            if (vk==VK_F4 && pressed(VK_MENU)) return DefSubclassProc(w,msg,vk,l);
            if (validChord(chord) && (chord || vk==VK_BACK || vk==VK_DELETE)) {
                *reinterpret_cast<WORD *>(data)=chord;
                SetWindowTextW(w,chordName(chord).c_str());
            } else if (!modifier(vk)) MessageBeep(MB_ICONWARNING);
            return 0;
        }
        if (msg==WM_NCDESTROY) RemoveWindowSubclass(w,capture,id);
        return DefSubclassProc(w,msg,vk,l);
    }
    bool macroPage() const { return dialog==D_MACROS; }
    void load(HWND w) {
        names.clear();
        SendDlgItemMessageW(w,I_LIST,LB_RESETCONTENT,0,0);
        auto add=[&](const std::wstring &name,const std::wstring &detail) {
            auto caption=name+L"      "+detail;
            if (SendDlgItemMessageW(w,I_LIST,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(caption.c_str()))>=0)
                names.push_back(name);
        };
        if (macroPage()) {
            for (const auto &m:*prefs.entries) add(m.first,m.second.substr(0,m.second.find_first_of(L"\r\n")));
        } else {
            HKEY key=nullptr;
            if (RegOpenKeyExW(HKEY_CURRENT_USER,profiles_key,0,KEY_QUERY_VALUE,&key)==ERROR_SUCCESS) {
                for (DWORD i=0;;++i) {
                    wchar_t exe[256]{};
                    DWORD n=256,rule=0,bytes=sizeof(rule),type=0;
                    auto result=RegEnumValueW(key,i,exe,&n,nullptr,&type,reinterpret_cast<BYTE *>(&rule),&bytes);
                    if (result==ERROR_MORE_DATA) continue;
                    if (result!=ERROR_SUCCESS) break;
                    if (type==REG_DWORD && rule<=RememberE)
                        add(exe,rule==RememberV?L"Đã nhớ · Việt":rule==RememberE?L"Đã nhớ · Anh":rules[rule]);
                }
                RegCloseKey(key);
            }
        }
        selected.clear();
        CheckDlgButton(w,I_ENABLE,(macroPage()?prefs.macros:prefs.remember)?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(w,I_OFF,(macroPage()?prefs.macrosOff:prefs.games)?BST_CHECKED:BST_UNCHECKED);
        SetDlgItemTextW(w,I_NAME,L"");
        if (macroPage()) {
            SetDlgItemTextW(w,I_VALUE,L"");
            EnableWindow(GetDlgItem(w,I_EXPORT),!prefs.entries->empty());
        }
        else SendDlgItemMessageW(w,I_VALUE,CB_SETCURSEL,0,0);
        EnableWindow(GetDlgItem(w,I_DELETE),FALSE);
    }
    static inline constexpr const wchar_t *rules[]={L"Theo mặc định",L"Luôn Việt",L"Luôn Anh",L"Loại trừ"};
    void init(HWND w) {
        theme(w);
        if (dialog==D_SHORTCUTS) {
            for (int id : {I_TOGGLE,I_RESTORE}) {
                auto *key=id==I_TOGGLE?&toggle:&restoreKey;
                SetWindowSubclass(GetDlgItem(w,id),capture,id,reinterpret_cast<DWORD_PTR>(key));
                SetDlgItemTextW(w,id,chordName(*key).c_str());
            }
            return;
        }
        if (macroPage()) {
            prefs=Preferences::read(true);
            if (!prefs.macrosOK) {
                for (int id : {I_IMPORT,I_SAVE,I_DELETE}) EnableWindow(GetDlgItem(w,id),FALSE);
                warn(w,L"Không đọc được bảng gõ tắt. Không thể lưu thay đổi.");
            }
            SendDlgItemMessageW(w,I_VALUE,EM_LIMITTEXT,2048,0);
        } else {
            for (auto label:rules)
                SendDlgItemMessageW(w,I_VALUE,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label));
            EnableWindow(GetDlgItem(w,I_CURRENT),!current.empty());
        }
        SendDlgItemMessageW(w,I_NAME,EM_LIMITTEXT,macroPage()?SK_CAPACITY:255,0);
        load(w);
    }

    void select(HWND w,const std::wstring &name) {
        selected=name;
        SetDlgItemTextW(w,I_NAME,name.c_str());
        bool found=false;
        if (macroPage()) {
            auto item=prefs.entries->find(name);
            found=item!=prefs.entries->end();
            std::wstring body;
            if (found) for (auto c:item->second) {
                if (c==L'\n' && (body.empty() || body.back()!=L'\r')) body+=L'\r';
                body+=c;
            }
            SetDlgItemTextW(w,I_VALUE,body.c_str());
        } else {
            auto rule=ruleFor(name);
            SendDlgItemMessageW(w,I_VALUE,CB_SETCURSEL,rule<=Exclude?rule:Automatic,0);
            found=rule!=Automatic;
        }
        EnableWindow(GetDlgItem(w,I_DELETE),found);
    }
    void exportFile(HWND w) const {
        wchar_t path[2048]=L"SKey-macros.txt";
        OPENFILENAMEW ofn{};
        ofn.lStructSize=sizeof(ofn);
        ofn.hwndOwner=w;
        ofn.lpstrFilter=L"Văn bản (*.txt)\0*.txt\0";
        ofn.lpstrDefExt=L"txt";
        ofn.lpstrFile=path;
        ofn.nMaxFile=2048;
        ofn.Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_DONTADDTORECENT;
        if (GetSaveFileNameW(&ofn) && !writeText(path,exportMacros(*prefs.entries)))
            warn(w,L"Không ghi được tệp. Kiểm tra thư mục hoặc chọn tên khác.");
    }
    void importFile(HWND w) {
        auto path=openFile(w,!macroPage());
        if (path.empty()) return;
        if (!macroPage()) { select(w,baseName(path)); return; }
        Macros staged;
        size_t line=0;
        std::wstring text;
        if (!readText(path,text)) {
            warn(w,L"Chọn tệp UTF-8 hoặc UTF-16 có BOM, tối đa 2 MiB."); return;
        }
        if (!parseMacros(text,staged,line)) {
            warn(w,L"Kiểm tra dòng "+std::to_wstring(line)+L". Ví dụ   vn:Việt Nam"); return;
        }
        auto prompt=L"Nhập "+std::to_wstring(staged.size())+
            L" mục? Các từ viết tắt trùng sẽ được thay thế.";
        if (MessageBoxW(w,prompt.c_str(),L"SKey",MB_YESNO|MB_DEFBUTTON2)!=IDYES) return;
        auto merged=*prefs.entries;
        for (auto &item:staged) merged[item.first]=std::move(item.second);
        if (!prefs.replaceMacros(std::move(merged))) { warn(w,L"Không lưu được bảng gõ tắt. Giới hạn 4.096 mục và 1 MiB."); return; }
        load(w);
    }
    void edit(HWND w,bool erase) {
        wchar_t raw[256]{};
        GetDlgItemTextW(w,I_NAME,raw,256);
        auto name=lowercase(trim(raw));
        if (erase && (selected.empty() || selected!=name)) {
            warn(w,L"Chọn lại mục cần xóa."); return;
        }
        if (erase && MessageBoxW(w,(L"Xóa "+name+L"?").c_str(),L"SKey",
                                  MB_YESNO|MB_DEFBUTTON2)!=IDYES) return;
        if (macroPage()) {
            wchar_t rawValue[2049]{};
            GetDlgItemTextW(w,I_VALUE,rawValue,2049);
            std::wstring value;
            for (const wchar_t *c=rawValue;*c;++c) if (*c!=L'\r') value+=*c;
            if (!erase && !validMacro(name,value)) {
                warn(w,L"Dùng 1–32 chữ cái A–Z hoặc số. Nội dung dài tối đa 1.024 ký tự UTF-16.");
                return;
            }
            auto entries=*prefs.entries;
            if (selected!=name && entries.count(name) && MessageBoxW(w,L"Thay thế từ viết tắt đã có?",
                L"SKey",MB_YESNO|MB_DEFBUTTON2)!=IDYES) return;
            if (!selected.empty()) entries.erase(selected);
            if (!erase) entries[name]=value;
            if (!prefs.replaceMacros(std::move(entries))) { warn(w,L"Không lưu được bảng gõ tắt. Giới hạn 4.096 mục và 1 MiB."); return; }
        } else {
            if (name.size()<=4 || name.substr(name.size()-4)!=L".exe" ||
                name.find_first_of(L"\\/:?*")!=std::wstring::npos) {
                warn(w,L"Nhập tên ứng dụng, ví dụ Code.exe."); return;
            }
            const auto rule=erase?Automatic:static_cast<Rule>(SendDlgItemMessageW(w,I_VALUE,CB_GETCURSEL,0,0));
            if (rule>Exclude || !saveRule(name,rule)) { warn(w,L"Không lưu được quy tắc."); return; }
        }
        load(w);
    }
    bool handle(HWND w,int id,int event) {
        if (id==IDOK || id==IDCANCEL) {
            if (id==IDOK && dialog==D_SHORTCUTS) {
                if (toggle && toggle==restoreKey) {
                    warn(w,L"Chọn hai phím khác nhau."); return true;
                }
                auto next=Preferences::read();
                next.toggleKey=toggle; next.restoreKey=restoreKey;
                next.escape=restoreKey!=0;
                if (!next.saveShortcuts() || !next.save()) { warn(w,L"Không lưu được phím tắt."); return true; }
                prefs=std::move(next);
            }
            EndDialog(w,id); return true;
        }
        if (id==I_LIST && event==LBN_SELCHANGE) {
            auto index=static_cast<size_t>(SendDlgItemMessageW(w,I_LIST,LB_GETCURSEL,0,0));
            if (index<names.size()) select(w,names[index]);
            return true;
        }
        if (event!=BN_CLICKED) return false;
        switch (id) {
        case I_DEFAULTS:
            toggle=Preferences::defaultToggle; restoreKey=VK_ESCAPE;
            SetDlgItemTextW(w,I_TOGGLE,chordName(toggle).c_str());
            SetDlgItemTextW(w,I_RESTORE,chordName(restoreKey).c_str()); break;
        case I_ENABLE: case I_OFF: {
            prefs=Preferences::read(macroPage());
            bool &setting=macroPage()?(id==I_ENABLE?prefs.macros:prefs.macrosOff):
                                       (id==I_ENABLE?prefs.remember:prefs.games);
            const bool old=setting;
            setting=IsDlgButtonChecked(w,id)==BST_CHECKED;
            if (!prefs.save()) {
                setting=old;
                CheckDlgButton(w,id,setting?BST_CHECKED:BST_UNCHECKED);
                warn(w,L"Không lưu được tùy chọn.");
            }
            break;
        }
        case I_SAVE: case I_DELETE: edit(w,id==I_DELETE); break;
        case I_CURRENT: select(w,current); break;
        case I_NEW: load(w); SetFocus(GetDlgItem(w,I_NAME)); break;
        case I_IMPORT: importFile(w); break;
        case I_EXPORT: exportFile(w); break;
        default: return false;
        }
        return true;
    }
    static INT_PTR CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
        if (msg==WM_INITDIALOG) {
            SetWindowLongPtrW(w,DWLP_USER,lp);
            reinterpret_cast<SettingsDialog *>(lp)->init(w);
            return TRUE;
        }
        auto *d=reinterpret_cast<SettingsDialog *>(GetWindowLongPtrW(w,DWLP_USER));
        if (!d) return FALSE;
        switch (msg) {
        case WM_CTLCOLORDLG: case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN:
            return d->colors(reinterpret_cast<HWND>(lp),reinterpret_cast<HDC>(wp),msg);
        case WM_SETTINGCHANGE:
            if (!d->prefs.theme) {
                d->dark=ui::systemDark();
                d->theme(w);
            }
            return FALSE;
        case WM_COMMAND: return d->handle(w,LOWORD(wp),HIWORD(wp));
        default: return FALSE;
        }
    }
};
}
