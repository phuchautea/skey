#pragma once
#include "settings.hpp"
#include "resources.h"
#include "painting.hpp"
#include <commdlg.h>
#include <algorithm>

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
    struct Row { std::wstring name,detail; };
    std::vector<Row> rows;
    struct Field {
        int id,x,y,w,h;
        const wchar_t *label;
        DWORD style=BS_OWNERDRAW;
        bool input() const { return id==I_NAME || id==I_VALUE || id==I_TOGGLE || id==I_RESTORE; }
        bool pill() const { return id==I_ENABLE || id==I_OFF; }
    };
    std::vector<Field> fields{};
    HFONT font=nullptr;
    UINT dpi=96;
    int hover=0,sliding=0,wheel=0;
    DWORD started=0;
    Rule choice=Automatic;
    static constexpr int span=512;
    bool keys() const { return dialog==D_SHORTCUTS; }
    int height() const { return keys()?274:macroPage()?592:552; }
    int px(int n) const { return MulDiv(n,static_cast<int>(dpi),96); }
    float zoom() const { return float(dpi)/96.f; }
    const ui::Palette &palette() const { return dark?ui::night:ui::day; }
    void theme(HWND w) const {
        ui::themeFrame(w,dark);
        RedrawWindow(w,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
    }
    void layout() {
        const int footer=height()-56;
        if (keys()) {
            fields={
                {I_TOGGLE,204,98,274,36,L"Đổi Việt / Anh",ES_READONLY|ES_AUTOHSCROLL},
                {I_RESTORE,204,150,274,36,L"Khôi phục từ",ES_READONLY|ES_AUTOHSCROLL},
                {I_DEFAULTS,20,footer,110,36,L"Mặc định"},
                {IDCANCEL,296,footer,92,36,L"Hủy"}
            };
        } else {
            fields={
                {I_ENABLE,28,64,456,44,macroPage()?L"Bật gõ tắt":L"Nhớ Việt / Anh theo ứng dụng"},
                {I_OFF,28,110,456,44,macroPage()?L"Cả khi tắt tiếng Việt":L"Tạm ngừng gõ và gõ tắt trong game"},
                {I_LIST,26,180,460,136,L"",LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOINTEGRALHEIGHT},
                {I_NAME,112,338,262,36,macroPage()?L"Viết tắt":L"Tệp .exe",ES_AUTOHSCROLL|(macroPage()?ES_LOWERCASE:0u)},
                {macroPage()?I_NEW:I_IMPORT,384,338,108,36,macroPage()?L"Mới":L"Chọn tệp…"}
            };
            if (macroPage()) {
                fields.push_back({I_VALUE,112,386,380,80,L"Thay bằng",ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN});
                fields.push_back({I_IMPORT,20,482,92,36,L"Nhập…"});
                fields.push_back({I_EXPORT,122,482,92,36,L"Xuất…"});
            } else {
                for (int i=0;i<4;++i) fields.push_back({I_RULE+i,20+118*i,386,118,40,rules[i]});
                fields.push_back({I_CURRENT,20,442,174,36,L"Ứng dụng vừa dùng"});
            }
            fields.push_back({I_DELETE,296,footer-54,92,36,L"Xóa"});
            fields.push_back({I_SAVE,398,footer-54,94,36,L"Lưu"});
        }
        fields.push_back({IDOK,398,footer,94,36,keys()?L"Lưu":L"Xong"});
        fields.push_back({I_CLOSE,456,10,40,40,L"Đóng"});
    }
    void position(HWND w,const RECT *suggested=nullptr) {
        MONITORINFO info{};
        info.cbSize=sizeof(info);
        HWND owner=GetWindow(w,GW_OWNER);
        GetMonitorInfoW(suggested?MonitorFromRect(suggested,MONITOR_DEFAULTTONEAREST):
                        MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&info);
        const RECT work=info.rcWork;
        while (dpi>72 && (px(height())>work.bottom-work.top || px(span)>work.right-work.left)) dpi-=4;
        RECT anchor=work;
        if (owner) GetWindowRect(owner,&anchor);
        int x=suggested?suggested->left:(anchor.left+anchor.right-px(span))/2;
        int y=suggested?suggested->top:(anchor.top+anchor.bottom-px(height()))/2;
        x=std::max<int>(work.left,std::min<int>(x,work.right-px(span)));
        y=std::max<int>(work.top,std::min<int>(y,work.bottom-px(height())));
        SetWindowPos(w,nullptr,x,y,px(span),px(height()),SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
        HFONT next=CreateFontW(-px(14),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        for (auto &f:fields) {
            HWND child=GetDlgItem(w,f.id);
            const int dx=f.input()?10:0,dy=f.input()?8:0;
            // Round each list row once so fractional DPI never clips the fourth row.
            const int h=f.id==I_LIST?4*px(34):px(f.h-2*dy);
            MoveWindow(child,px(f.x+dx),px(f.y+dy),px(f.x+f.w-dx)-px(f.x+dx),h,FALSE);
            SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(next),FALSE);
            if (f.id==I_LIST) SendMessageW(child,LB_SETITEMHEIGHT,0,px(34));
        }
        if (font) DeleteObject(font);
        font=next;
        theme(w);
    }
    void paint(HWND w,ui::Paint &c) const {
        const auto &p=palette();
        wchar_t title[64]{};
        GetWindowTextW(w,title,64);
        c.icon(keys()?ui::Glyph::Type:macroPage()?ui::Glyph::Flash:ui::Glyph::Apps,20,18,p.blue);
        c.text(title,54,0,380,60,20,p.ink,true);
        if (keys()) {
            c.text(L"Chọn một ô và nhấn tổ hợp phím. Nhấn Backspace để xóa.",20,46,472,30,14,p.muted);
            c.box(20,84,472,116,12,p.card,p.line);
            c.divider(34,142,444,p.line);
        } else {
            c.box(20,58,472,102,12,p.card,p.line);
            c.divider(36,109,440,p.line);
            c.box(20,174,472,148,12,p.card,GetFocus()==GetDlgItem(w,I_LIST)?p.blue:p.line);
            c.text(macroPage()?L"Nhấn phím cách để bung từ viết tắt.":
                   L"Quy tắc thủ công ưu tiên hơn chế độ tự động.",20,height()-56,368,36,13,p.muted);
        }
        for (auto &f:fields) if (f.input()) {
            const int x=keys()?34:20;
            c.text(f.label,x,f.y,f.x-x,36,14,p.ink);
            c.box(f.x,f.y,f.w,f.h,8,keys()?p.group:p.card,
                  GetFocus()==GetDlgItem(w,f.id)?p.blue:p.line);
        }
    }
    void draw(const DRAWITEMSTRUCT &item) const {
        const auto &p=palette();
        const int id=static_cast<int>(item.CtlID);
        for (auto &f:fields) if (f.id==id) {
            const bool list=id==I_LIST;
            ui::buffered(item.hDC,item.rcItem,zoom(),list||f.pill()?p.card:p.paper,[&](ui::Paint &c) {
                const bool down=(item.itemState&ODS_SELECTED)!=0;
                const bool disabled=(item.itemState&ODS_DISABLED)!=0;
                const bool hot=!disabled && (hover==id || down);
                const auto contrast=dark?p.paper:p.card;
                if (list) {
                    if (item.itemID>=rows.size()) return;
                    const auto &row=rows[item.itemID];
                    if (down) {
                        c.box(0,1,460,32,7,p.group);
                        c.box(0,9,3,16,1,p.blue);
                    }
                    c.text(row.name.c_str(),10,0,190,34,14,down?p.blue:p.ink,true);
                    c.text(row.detail.c_str(),208,0,242,34,14,p.muted);
                    return;
                }
                if (id==I_CLOSE) {
                    if (hot) c.box(2,2,36,36,8,0xc42b1c);
                    c.icon(ui::Glyph::Cross,8,8,hot?0xffffff:p.ink);
                } else if (f.pill()) {
                    const bool on=id==I_ENABLE?(macroPage()?prefs.macros:prefs.remember):
                                               (macroPage()?prefs.macrosOff:prefs.games);
                    c.text(f.label,8,0,380,44,14,p.ink);
                    c.toggle(404,10,p,dark,on,hot,id==sliding?GetTickCount()-started:ui::slideDuration);
                } else if (id>=I_RULE) {
                    const bool on=id==I_RULE+static_cast<int>(choice);
                    c.box(-(id-I_RULE)*118,0,472,40,20,p.group,p.line);
                    if (on || hot) c.box(3,3,112,34,17,on?p.selected:p.line);
                    c.text(f.label,0,0,118,40,14,on?p.blue:p.muted,on,ui::StringAlignmentCenter);
                } else {
                    const bool primary=id==IDOK || id==I_SAVE;
                    const bool danger=id==I_DELETE && hot;
                    const auto fill=disabled?p.group:danger?(dark?0x472b30u:0xffe5e5u):
                                    primary?p.action:hot?p.group:p.card;
                    c.box(0,0,f.w,f.h,8,fill,primary&&!disabled?0:p.line);
                    if (hot && primary) c.focus(f.w,f.h,contrast);
                    const auto ink=disabled?p.muted:danger?(dark?0xffaba5u:0xb42318u):primary?contrast:p.ink;
                    c.text(f.label,0,0,f.w,f.h,14,ink,primary,ui::StringAlignmentCenter);
                }
                if ((item.itemState&(ODS_FOCUS|ODS_NOFOCUSRECT))==ODS_FOCUS)
                    c.focus(f.w,f.h,id==IDOK||id==I_SAVE?contrast:p.blue);
            });
            break;
        }
    }
    static LRESULT CALLBACK control(HWND child,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data) {
        auto &d=*reinterpret_cast<SettingsDialog *>(data);
        if (msg==WM_NCDESTROY) RemoveWindowSubclass(child,control,id);
        if (msg==WM_SETFOCUS || msg==WM_KILLFOCUS) InvalidateRect(GetParent(child),nullptr,FALSE);
        if (id==I_LIST || id==I_VALUE) {
            if (msg==WM_MOUSEWHEEL) {
                d.wheel+=GET_WHEEL_DELTA_WPARAM(wp);
                const int lines=-3*(d.wheel/WHEEL_DELTA);
                d.wheel%=WHEEL_DELTA;
                if (id==I_VALUE) SendMessageW(child,EM_LINESCROLL,0,lines);
                else {
                    int top=static_cast<int>(SendMessageW(child,LB_GETTOPINDEX,0,0));
                    top=std::max(0,std::min(top+lines,static_cast<int>(d.rows.size())-4));
                    SendMessageW(child,LB_SETTOPINDEX,top,0);
                }
                return 0;
            }
            if (id==I_LIST && d.rows.empty() && (msg==WM_PAINT || msg==WM_PRINTCLIENT)) {
                PAINTSTRUCT ps{};
                HDC dc=msg==WM_PAINT?BeginPaint(child,&ps):reinterpret_cast<HDC>(wp);
                RECT area{};
                GetClientRect(child,&area);
                const auto &p=d.palette();
                ui::buffered(dc,area,d.zoom(),p.card,[&](ui::Paint &c) {
                    c.text(d.macroPage()?L"Chưa có mục gõ tắt nào":L"Chưa có quy tắc ứng dụng nào",
                           0,0,460,136,14,p.muted,false,ui::StringAlignmentCenter);
                });
                if (msg==WM_PAINT) EndPaint(child,&ps);
                return 0;
            }
        } else if (id!=I_NAME && id!=I_TOGGLE && id!=I_RESTORE) {
            if (msg==WM_ERASEBKGND) return TRUE;
            // Owner-drawn buttons don't advertise a default push-button style.
            if (msg==WM_GETDLGCODE && wp==VK_RETURN) return DLGC_WANTMESSAGE;
            if (msg==WM_KEYDOWN && wp==VK_RETURN) {
                SendMessageW(child,BM_CLICK,0,0);
                return 0;
            }
            if (msg==WM_MOUSEMOVE && d.hover!=static_cast<int>(id)) {
                d.hover=static_cast<int>(id);
                TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,child,0};
                TrackMouseEvent(&track);
                InvalidateRect(child,nullptr,FALSE);
            }
            if (msg==WM_MOUSELEAVE) {
                if (d.hover==static_cast<int>(id)) d.hover=0;
                InvalidateRect(child,nullptr,FALSE);
            }
        }
        return DefSubclassProc(child,msg,wp,lp);
    }
    void choose(HWND w,Rule rule) {
        choice=rule;
        for (int i=0;i<4;++i) InvalidateRect(GetDlgItem(w,I_RULE+i),nullptr,FALSE);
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
        rows.clear();
        SendDlgItemMessageW(w,I_LIST,LB_RESETCONTENT,0,0);
        auto add=[&](const std::wstring &name,const std::wstring &detail) {
            auto caption=name+L"  "+detail;
            if (SendDlgItemMessageW(w,I_LIST,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(caption.c_str()))>=0)
                rows.push_back({name,detail});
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
        InvalidateRect(GetDlgItem(w,I_LIST),nullptr,TRUE);
        InvalidateRect(GetDlgItem(w,I_ENABLE),nullptr,FALSE);
        InvalidateRect(GetDlgItem(w,I_OFF),nullptr,FALSE);
        SetDlgItemTextW(w,I_NAME,L"");
        if (macroPage()) {
            SetDlgItemTextW(w,I_VALUE,L"");
            EnableWindow(GetDlgItem(w,I_EXPORT),!prefs.entries->empty());
        }
        else choose(w,Automatic);
        EnableWindow(GetDlgItem(w,I_DELETE),FALSE);
    }
    static inline constexpr const wchar_t *rules[]={L"Theo mặc định",L"Luôn Việt",L"Luôn Anh",L"Loại trừ"};
    void init(HWND w) {
        SetDialogDpiChangeBehavior(w,DDC_DISABLE_ALL,DDC_DISABLE_ALL);
        layout();
        for (auto &f:fields) {
            auto cls=f.input()?L"Edit":f.id==I_LIST?L"ListBox":L"Button";
            HWND child=CreateWindowExW(0,cls,f.input()?L"":f.label,WS_CHILD|WS_VISIBLE|WS_TABSTOP|f.style,
                0,0,0,0,w,reinterpret_cast<HMENU>(static_cast<INT_PTR>(f.id)),GetModuleHandleW(nullptr),nullptr);
            if (!child || !SetWindowSubclass(child,control,f.id,reinterpret_cast<DWORD_PTR>(this))) {
                EndDialog(w,-1);
                return;
            }
        }
        dpi=GetDpiForWindow(w);
        position(w);
        if (keys()) {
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
            choose(w,rule<=Exclude?rule:Automatic);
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
            const auto rule=erase?Automatic:choice;
            if (rule>Exclude || !saveRule(name,rule)) { warn(w,L"Không lưu được quy tắc."); return; }
        }
        load(w);
    }
    bool handle(HWND w,int id,int event) {
        if (id==I_CLOSE) id=IDCANCEL;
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
            if (index<rows.size()) select(w,rows[index].name);
            return true;
        }
        if (event!=BN_CLICKED) return false;
        if (id>=I_RULE && id<I_RULE+4) {
            choose(w,static_cast<Rule>(id-I_RULE));
            return true;
        }
        switch (id) {
        case I_DEFAULTS:
            toggle=Preferences::defaultToggle; restoreKey=VK_ESCAPE;
            SetDlgItemTextW(w,I_TOGGLE,chordName(toggle).c_str());
            SetDlgItemTextW(w,I_RESTORE,chordName(restoreKey).c_str()); break;
        case I_ENABLE: case I_OFF: {
            prefs=Preferences::read(macroPage());
            bool &setting=macroPage()?(id==I_ENABLE?prefs.macros:prefs.macrosOff):
                                       (id==I_ENABLE?prefs.remember:prefs.games);
            setting=!setting;
            if (!prefs.save()) {
                setting=!setting;
                warn(w,L"Không lưu được tùy chọn.");
            } else {
                BOOL motion=FALSE;
                if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&motion,0) &&
                    motion && SetTimer(w,1,15,nullptr)) {
                    if (sliding) InvalidateRect(GetDlgItem(w,sliding),nullptr,FALSE);
                    sliding=id;
                    started=GetTickCount();
                }
            }
            InvalidateRect(GetDlgItem(w,id),nullptr,FALSE);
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
        if (msg==WM_NCCALCSIZE) {
            SetWindowLongPtrW(w,DWLP_MSGRESULT,0);
            return TRUE;
        }
        if (!d) return FALSE;
        switch (msg) {
        case WM_NCHITTEST: {
            POINT pt{static_cast<short>(LOWORD(lp)),static_cast<short>(HIWORD(lp))};
            ScreenToClient(w,&pt);
            SetWindowLongPtrW(w,DWLP_MSGRESULT,pt.y<d->px(58) && pt.x<d->px(456)?HTCAPTION:HTCLIENT);
            return TRUE;
        }
        case WM_ERASEBKGND: return TRUE;
        case WM_PRINTCLIENT: case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC dc=msg==WM_PAINT?BeginPaint(w,&ps):reinterpret_cast<HDC>(wp);
            RECT area{};
            GetClientRect(w,&area);
            ui::buffered(dc,area,d->zoom(),d->palette().paper,[&](ui::Paint &c){ d->paint(w,c); });
            if (msg==WM_PAINT) EndPaint(w,&ps);
            return TRUE;
        }
        case WM_DRAWITEM:
            d->draw(*reinterpret_cast<DRAWITEMSTRUCT *>(lp));
            return TRUE;
        case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: {
            const auto &p=d->palette();
            HDC dc=reinterpret_cast<HDC>(wp);
            const auto background=ui::rgb(d->keys()?p.group:p.card);
            SetTextColor(dc,ui::rgb(p.ink));
            SetBkColor(dc,background);
            SetDCBrushColor(dc,background);
            return reinterpret_cast<INT_PTR>(GetStockObject(DC_BRUSH));
        }
        case WM_TIMER:
            if (wp!=1 || !d->sliding) return FALSE;
            InvalidateRect(GetDlgItem(w,d->sliding),nullptr,FALSE);
            if (GetTickCount()-d->started>=ui::slideDuration) {
                KillTimer(w,1);
                d->sliding=0;
            }
            return TRUE;
        case WM_DPICHANGED:
            d->dpi=HIWORD(wp);
            d->position(w,reinterpret_cast<RECT *>(lp));
            return TRUE;
        case WM_NCDESTROY:
            if (d->font) DeleteObject(d->font);
            SetWindowLongPtrW(w,DWLP_USER,0);
            return FALSE;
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
