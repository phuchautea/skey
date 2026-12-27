// SKey desktop companion.
#include "hook.hpp"
#include "painting.hpp"
#include "resources.h"
#include "dialogs.hpp"
#include "tray.hpp"
#include "updates.hpp"
#include "key.hpp"
#include <commctrl.h>
#include <windowsx.h>
#include <shellapi.h>
#include <algorithm>
#include <string>

namespace {
using namespace ui;
using namespace sk_win;
constexpr int width=448;
constexpr int cardWidth=width-32;
enum Page { Home, Preview, Reference };
constexpr DWORD windowStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU |
                              WS_MINIMIZEBOX | WS_CLIPCHILDREN;
enum Control {
    Enabled, Method, Traditional, Modern, TsfMode, HookMode, Keyboard, Remember,
    MacrosButton, AppsButton, PreviewButton, KeysButton,
    Back, Sample, Clear, More, Minimize, ClosePanel, Count
};
enum Command {
    TryTyping=100, ShowKeys, System, Light, Dark,
    SetTelex, SetVni, SimpleOne, SimpleTwo, ShowApps, ShowMacros, Spelling, Restore,
    FreeTone, FJWZ, Suggest, Resume, GameMode, WindowsSettings, CheckUpdate, OpenPanel,
    ToggleHere, DefaultHere, AlwaysV, AlwaysE, SkipHere, Quit, UseTSF, UseHook, AutoUpdate, InstallUpdate
};
constexpr const wchar_t *methods[]={L"Telex",L"VNI",L"Telex đơn giản 1",L"Telex đơn giản 2"};
constexpr const wchar_t *appModes[]={L"Theo mặc định",L"Luôn Việt",L"Luôn Anh",L"Loại trừ"};
struct Placement {
    int x,y,w,h;
    const wchar_t *name;
    int command=0;
};
constexpr Placement layout[Count] = {
    {364,80,60,40,L"Bật bộ gõ"},
    {224,188,192,40,L"Kiểu gõ"},
    {224,244,96,40,L"Hòa"}, {320,244,96,40,L"Hoà"},
    {224,300,96,40,L"TSF",UseTSF}, {320,300,96,40,L"Hook",UseHook},
    {184,396,232,40,L"Phím chuyển Việt / Anh"},
    {364,452,60,40,L"Nhớ theo ứng dụng"},
    {16,516,98,68,L"Gõ tắt",ShowMacros}, {122,516,98,68,L"Ứng dụng",ShowApps},
    {228,516,98,68,L"Gõ thử",TryTyping}, {334,516,98,68,L"Bảng phím",ShowKeys},
    {12,10,40,40,L"Quay lại"}, {32,84,336,36,L"Gõ thử"},
    {380,80,40,40,L"Xóa nội dung gõ thử"},
    {304,10,40,40,L"Tùy chọn"}, {348,10,40,40,L"Thu nhỏ"}, {392,10,40,40,L"Đóng"}
};
constexpr int base = 1000;

std::wstring value(HWND edit) {
    std::wstring text(GetWindowTextLengthW(edit)+1,L'\0');
    text.resize(GetWindowTextW(edit,text.data(),static_cast<int>(text.size())));
    return text;
}

struct App {
    HINSTANCE instance = nullptr;
    HWND win = nullptr;
    HWND child[Count]{};
    Page page = Home;
    int hover = -1;
    UINT dpi = 96;
    HICON badge = nullptr;
    HFONT sampleFont = nullptr;
    HBRUSH bodyBrush = nullptr;
    Preferences prefs;
    Palette p = day;
    bool dark = false, testing = false;
    Tray tray;
    static constexpr UINT_PTR updateTimer=1,slideTimer=2;
    static constexpr DWORD slideDuration=140;
    int sliding=-1;
    DWORD slideStart=0;
    void animateSwitch(int id) {
        BOOL motion=FALSE;
        if (!IsWindowVisible(win) || !SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&motion,0) ||
            !motion || !SetTimer(win,slideTimer,15,nullptr)) return;
        sliding=id;
        slideStart=GetTickCount();
    }
    bool scheduled=false;
    ReleaseInfo available;
    std::shared_ptr<UpdateJob> checking;

    void syncUpdates() {
        const bool enabled=Preferences::read().autoUpdate;
        if (enabled==scheduled) return;
        if (enabled) scheduled=SetTimer(win,updateTimer,15000,nullptr)!=0;
        else {
            KillTimer(win,updateTimer);
            scheduled=false;
            available={};
        }
    }
    void startUpdate(UpdateAction action) {
        if (testing || checking) return;
        if (action==UpdateAction::Install && !available.installable()) {
            ShellExecuteW(win,L"open",releases_url,nullptr,nullptr,SW_SHOWNORMAL);
            return;
        }
        try {
            checking=std::make_shared<UpdateJob>();
            checking->window=win;
            checking->action=action;
            if (action==UpdateAction::Install) checking->release=available;
            std::thread(&UpdateJob::run,checking).detach();
        } catch (...) {
            checking.reset();
            if (action!=UpdateAction::Background)
                MessageBoxW(win,L"Không thể bắt đầu cập nhật.",L"SKey",MB_ICONERROR);
        }
    }
    void finishUpdate() {
        // No pointers, paths or status are accepted from a window message.
        if (!checking || !checking->done) return;
        auto job=std::move(checking);
        const auto &release=job->release;
        if (job->action==UpdateAction::Install) {
            if (!job->installer.ready()) {
                job.reset();
                MessageBoxW(win,L"Không tải được bộ cài hoặc mã SHA-256 không khớp.",L"SKey",MB_ICONERROR);
            } else if (confirmInstall(win,release)) {
                if (job->installer.launch(win)) DestroyWindow(win); // WM_DESTROY stops the hook
                else MessageBoxW(win,L"Không mở được bộ cài.",L"SKey",MB_ICONERROR);
            }
            return;
        }
        bool background=job->action==UpdateAction::Background;
        if (background && !Preferences::read().autoUpdate) return;
        if (release.status==UpdateStatus::Current) available={};
        if (!release.version.empty()) available=release;
        if (background) {
            if (!release.version.empty()) tray.notifyUpdate(win,release);
            return;
        }
        if (release.status==UpdateStatus::Current) {
            MessageBoxW(win,L"Bạn đang dùng bản mới nhất.",L"SKey",MB_OK|MB_ICONINFORMATION);
            return;
        }
        std::wstring prompt=release.installable() ? L"Đã có "+release.label()+L". Tải và cài đặt?" :
            release.status==UpdateStatus::NewVersion ? L"Đã có bản mới. Mở GitHub để tải bản cập nhật?" :
            L"Chưa kiểm tra được phiên bản. Mở trang phát hành trên GitHub?";
        if (MessageBoxW(win,prompt.c_str(),L"SKey",MB_YESNO|MB_ICONINFORMATION)==IDYES) {
            if (release.installable()) startUpdate(UpdateAction::Install);
            else ShellExecuteW(win,L"open",releases_url,nullptr,nullptr,SW_SHOWNORMAL);
        }
    }
    void reload() {
        if (!testing) {
            prefs=Preferences::read();
        }
        reset();
        labels();
        theme();
    }
    sk_state state{};
    sk_macro macro{};
    HWND active = nullptr;
    DWORD anchor = 0;
    std::wstring hint;
    ~App() {
        DestroyIcon(badge);
        DeleteObject(sampleFont);
        DeleteObject(bodyBrush);
    }
    int px(int x) const { return MulDiv(x,static_cast<int>(dpi),96); }
    float zoom() const { return static_cast<float>(dpi)/96.f; }
    int height() const { return page==Home?600:page==Preview?204:376; }
    HWND first() const {
        return child[page==Home?Enabled:page==Preview?Sample:Back];
    }
    RECT frame() const {
        // WM_NCCALCSIZE makes the whole window our client area.
        return {0,0,px(width),px(height())};
    }
    void invalidate() {
        RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
    }
    void reset() {
        sk_init_options(&state,prefs.coreMethod(),prefs.modern);
        active = nullptr;
        macro = {};
        anchor = 0;
    }
    void theme() {
        dark=prefs.theme==2 || (!prefs.theme && !testing && systemDark());
        p = dark ? night : day;
        themeFrame(win,dark);
        // Windows 11 22H2+ provides a system material behind the frame.
        const DWORD backdrop=2;
        DwmSetWindowAttribute(win,38,&backdrop,sizeof(backdrop));
        DeleteObject(bodyBrush);
        bodyBrush = CreateSolidBrush(rgb(p.card));
        invalidate();
    }
    void position() {
        DestroyIcon(badge);
        badge=static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(ID_APPICON),
                                             IMAGE_ICON,px(28),px(28),0));
        HFONT oldSample = sampleFont;
        sampleFont = CreateFontW(-px(22),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                     OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        for (int i=0;i<Count;++i) {
            const auto &r=layout[i];
            MoveWindow(child[i],px(r.x),px(r.y),px(r.x+r.w)-px(r.x),px(r.y+r.h)-px(r.y),FALSE);
        }
        SendMessageW(child[Sample],WM_SETFONT,reinterpret_cast<WPARAM>(sampleFont),TRUE);
        SendMessageW(child[Sample],EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,0);
        DeleteObject(oldSample);
        invalidate();
    }
    void show(Page next) {
        if (active) type(active,' ',false);
        const bool resize=page!=next;
        page=next;
        hover=-1;
        reset();
        if (resize) {
            for (auto wnd : child) ShowWindow(wnd,SW_HIDE);
            RECT r{};
            GetWindowRect(win,&r);
            const auto bounds=frame();
            const int w=bounds.right-bounds.left, h=bounds.bottom-bounds.top;
            MONITORINFO monitor{};
            monitor.cbSize=sizeof(monitor);
            if (GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&monitor)) {
                const auto &work=monitor.rcWork;
                r.top=std::max(work.top,std::min(r.top,work.bottom-h));
            }
            SetWindowPos(win,nullptr,r.left,r.top,w,h,SWP_NOZORDER|SWP_NOACTIVATE);
        }
        for (int i=0;i<Count;++i) {
            bool visible = i>=More || (page==Home && i<Back) || (page!=Home && i==Back) ||
                           (page==Preview && (i==Sample || i==Clear));
            ShowWindow(child[i],visible?SW_SHOWNA:SW_HIDE);
        }
        if (GetActiveWindow()==win) SetFocus(first());
        invalidate();
    }
    bool selected(int id) const {
        return id==(prefs.modern?Modern:Traditional) ||
               id==(prefs.backend==InputBackend::Hook?HookMode:TsfMode);
    }
    void labels() const {
        SetWindowTextW(child[Enabled],prefs.enabled?L"Tiếng Việt đang bật":L"Tiếng Việt đang tắt");
        SetWindowTextW(child[Remember],prefs.remember?L"Nhớ theo ứng dụng đang bật":L"Nhớ theo ứng dụng đang tắt");
        SetWindowTextW(child[Method],(std::wstring(L"Kiểu gõ · ")+methods[prefs.method]).c_str());
        SetWindowTextW(child[Keyboard],(std::wstring(L"Phím chuyển Việt / Anh · ")+chordName(prefs.toggleKey)).c_str());
        for (int id : {Traditional,Modern,TsfMode,HookMode}) {
            std::wstring name=layout[id].name;
            if (selected(id)) name+=L", đã chọn";
            SetWindowTextW(child[id],name.c_str());
        }
    }
    static void submenu(HMENU menu,HMENU childMenu,const wchar_t *text) {
        if (childMenu && !AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(childMenu),text))
            DestroyMenu(childMenu);
    }
    HMENU methodMenu() const {
        auto menu=CreatePopupMenu();
        if (!menu) return nullptr;
        for (int i=0;i<4;++i) AppendMenuW(menu,MF_STRING,SetTelex+i,methods[i]);
        CheckMenuRadioItem(menu,SetTelex,SimpleTwo,SetTelex+prefs.method,MF_BYCOMMAND);
        return menu;
    }
    HMENU makeMenu(bool fromTray=false) const {
        HMENU menu=CreatePopupMenu();
        if (!menu) return nullptr;
        if (!available.version.empty()) {
            auto title=L"Cập nhật "+available.label()+L"…";
            AppendMenuW(menu,MF_STRING|(checking?MF_GRAYED:0),InstallUpdate,title.c_str());
            AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        }
        if (fromTray) {
            AppendMenuW(menu,MF_STRING,OpenPanel,L"Mở cài đặt");
            AppendMenuW(menu,MF_STRING | (tray.effective.forced?MF_GRAYED:0),ToggleHere,
                        tray.effective.enabled?L"Chuyển sang tiếng Anh":L"Chuyển sang tiếng Việt");
            if (!tray.exe.empty()) {
                HMENU profile=CreatePopupMenu();
                if (profile) {
                    for (int i=0;i<4;++i) AppendMenuW(profile,MF_STRING,DefaultHere+i,appModes[i]);
                    auto rule=ruleFor(tray.exe);
                    CheckMenuRadioItem(profile,DefaultHere,SkipHere,
                        DefaultHere+(rule<=Exclude?rule:Automatic),MF_BYCOMMAND);
                    auto label=tray.exe;
                    for (auto pos=label.find(L'&');pos!=std::wstring::npos;pos=label.find(L'&',pos+2))
                        label.insert(pos,L"&");
                    submenu(menu,profile,label.c_str());
                }
            }
            submenu(menu,methodMenu(),L"Kiểu gõ");
            AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        }
        HMENU backend=CreatePopupMenu();
        if (backend) {
            AppendMenuW(backend,MF_STRING,UseTSF,L"Bàn phím Windows (TSF)");
            AppendMenuW(backend,MF_STRING,UseHook,L"Hook (cần chạy SKey)");
            CheckMenuRadioItem(backend,UseTSF,UseHook,
                prefs.backend==InputBackend::Hook?UseHook:UseTSF,MF_BYCOMMAND);
            submenu(menu,backend,L"Chế độ nhập");
        }
        AppendMenuW(menu,MF_STRING,ShowApps,L"Ứng dụng…");
        AppendMenuW(menu,MF_STRING,ShowMacros,L"Gõ tắt…");
        AppendMenuW(menu,MF_STRING,Keyboard,L"Phím tắt…");
        HMENU advanced=CreatePopupMenu();
        if (advanced) {
            auto check=[&](int command,bool on,const wchar_t *text) {
                AppendMenuW(advanced,MF_STRING|(on?MF_CHECKED:0),command,text);
            };
            check(Spelling,prefs.spelling,L"Kiểm tra âm tiết");
            check(Restore,prefs.restore && prefs.spelling,L"Khôi phục từ sai");
            if (!prefs.spelling) EnableMenuItem(advanced,Restore,MF_BYCOMMAND|MF_GRAYED);
            check(FreeTone,prefs.freeTone,L"Đặt dấu tự do");
            check(FJWZ,prefs.fjwz,L"Dùng F, J, W, Z làm phụ âm");
            AppendMenuW(advanced,MF_SEPARATOR,0,nullptr);
            check(Suggest,prefs.autocomplete,L"Hỗ trợ ô có gợi ý");
            check(Resume,prefs.resume,L"Sửa dấu từ vừa chốt");
            check(GameMode,prefs.games,L"Tạm ngừng khi chơi game");
            AppendMenuW(advanced,MF_SEPARATOR,0,nullptr);
            AppendMenuW(advanced,MF_STRING,WindowsSettings,L"Bàn phím Windows…");
            submenu(menu,advanced,L"Nâng cao");
        }
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        AppendMenuW(menu,MF_STRING,TryTyping,L"Gõ thử…\tCtrl+2");
        AppendMenuW(menu,MF_STRING,ShowKeys,L"Bảng phím\tCtrl+3");
        HMENU appearance=CreatePopupMenu();
        if (appearance) {
            AppendMenuW(appearance,MF_STRING,System,L"Hệ thống");
            AppendMenuW(appearance,MF_STRING,Light,L"Sáng");
            AppendMenuW(appearance,MF_STRING,Dark,L"Tối");
            CheckMenuRadioItem(appearance,System,Dark,System+prefs.theme,MF_BYCOMMAND);
            submenu(menu,appearance,L"Giao diện");
        }
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        AppendMenuW(menu,MF_STRING|(prefs.autoUpdate?MF_CHECKED:0),AutoUpdate,L"Tự động kiểm tra cập nhật");
        AppendMenuW(menu,MF_STRING|(checking?MF_GRAYED:0),CheckUpdate,
                    !checking?L"Kiểm tra cập nhật…":checking->action==UpdateAction::Install?L"Đang tải…":L"Đang kiểm tra…");
        AppendMenuW(menu,MF_STRING|MF_GRAYED,0,L"SKey 0.5.0");
        if (fromTray) AppendMenuW(menu,MF_STRING,Quit,L"Thoát bảng điều khiển");
        return menu;
    }
    void openPanel(Page target=Home) {
        show(target);
        if (!testing) {
            ShowWindow(win,SW_RESTORE);
            SetForegroundWindow(win);
            SetFocus(first());
        }
    }
    void menu(bool fromTray=false,bool pick=false) {
        if (testing || !IsWindowEnabled(win)) return;
        POINT pos{};
        if (fromTray) {
            GetCursorPos(&pos);
            tray.refresh(win);
            prefs=Preferences::read();
        } else {
            RECT r{};
            GetWindowRect(child[pick?Method:More],&r);
            pos={r.right,r.bottom};
        }
        HMENU popup=pick?methodMenu():makeMenu(fromTray);
        if (!popup) return;
        SetForegroundWindow(win);
        int id=TrackPopupMenuEx(popup,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTALIGN|TPM_RIGHTBUTTON,
                                 pos.x,pos.y,win,nullptr);
        DestroyMenu(popup);
        if (fromTray) PostMessageW(win,WM_NULL,0,0);
        if (id) click(id);
    }
    void click(int id) {
        if (id==Minimize) { ShowWindow(win,SW_MINIMIZE); return; }
        if (id==ClosePanel) { PostMessageW(win,WM_CLOSE,0,0); return; }
        if (id==Back) { show(Home); return; }
        if (id==OpenPanel) { openPanel(); return; }
        if (id==TryTyping) { openPanel(Preview); return; }
        if (id==ShowKeys) { openPanel(Reference); return; }
        if (id==More) { menu(); return; }
        if (id==Method) { menu(false,true); return; }
        if (id==Quit) { if (!testing) DestroyWindow(win); return; }
        if (id==CheckUpdate || id==InstallUpdate) {
            startUpdate(id==CheckUpdate?UpdateAction::Manual:UpdateAction::Install);
            return;
        }
        if (id==WindowsSettings) {
            if (!testing && reinterpret_cast<INT_PTR>(ShellExecuteW(win,L"open",L"ms-settings:typing",
                                            nullptr,nullptr,SW_SHOWNORMAL))<=32)
                MessageBoxW(win,L"Không mở được phần cài đặt bàn phím.",L"SKey",MB_ICONWARNING);
            return;
        }
        if (id==Keyboard || id==ShowApps || id==ShowMacros) {
            if (testing) return;
            if (!IsWindowVisible(win)) openPanel();
            int dialog=id==Keyboard?D_SHORTCUTS:id==ShowApps?D_PROFILES:D_MACROS;
            SettingsDialog d{dialog,prefs,tray.exe,dark,prefs.toggleKey,
                             prefs.escape?prefs.restoreKey:static_cast<WORD>(0),{},{}};
            if (DialogBoxParamW(instance,MAKEINTRESOURCEW(dialog),win,SettingsDialog::proc,
                                reinterpret_cast<LPARAM>(&d))==-1)
                MessageBoxW(win,L"Không mở được tùy chọn.",L"SKey",MB_ICONWARNING);
            reload();
            tray.refresh(win,false);
            return;
        }
        if (id==ToggleHere || (id>=DefaultHere && id<=SkipHere)) {
            if (testing) return;
            bool ok=id==ToggleHere?tray.effective.toggle(tray.exe):
                saveRule(tray.exe,static_cast<Rule>(id-DefaultHere));
            if (!ok && !tray.effective.forced)
                MessageBoxW(win,L"Không lưu được quy tắc.",L"SKey",MB_ICONWARNING);
            reload();
            tray.refresh(win,false);
            return;
        }
        if (id==Clear) {
            reset();
            SetWindowTextW(child[Sample],L"");
            SetFocus(child[Sample]);
            hint.clear();
        } else {
            if (!testing) prefs=Preferences::read();
            const auto previous=prefs;
            switch(id) {
            case UseTSF: case UseHook:
                prefs.backend=id==UseHook?InputBackend::Hook:InputBackend::TSF;
                if (!testing) {
                    // Stop before publishing TSF. Publish Hook before installing it.
                    if (prefs.backend==InputBackend::TSF) hook::stop();
                    if (!prefs.saveBackend(prefs.backend)) {
                        prefs=previous;
                        MessageBoxW(win,L"Không lưu được chế độ nhập.",L"SKey",MB_ICONWARNING);
                    }
                    syncBackend();
                }
                reload();
                return;
            case Enabled: prefs.enabled=!prefs.enabled; break;
            case Remember: prefs.remember=!prefs.remember; break;
            case Spelling: prefs.spelling=!prefs.spelling; break;
            case Restore: prefs.restore=!prefs.restore; break;
            case FreeTone: prefs.freeTone=!prefs.freeTone; break;
            case FJWZ: prefs.fjwz=!prefs.fjwz; break;
            case Suggest: prefs.autocomplete=!prefs.autocomplete; break;
            case Resume: prefs.resume=!prefs.resume; break;
            case AutoUpdate: prefs.autoUpdate=!prefs.autoUpdate; break;
            case GameMode: prefs.games=!prefs.games; break;
            case SetTelex: case SetVni: case SimpleOne: case SimpleTwo:
                prefs.method=static_cast<uint8_t>(id-SetTelex); break;
            case Traditional: case Modern: prefs.modern=id==Modern; break;
            case System: case Light: case Dark: prefs.theme=static_cast<unsigned>(id-System); break;
            default: return;
            }
            if (!testing && !prefs.save()) {
                prefs=previous;
                MessageBoxW(win,L"Không lưu được cài đặt cho tài khoản này.",L"SKey",MB_ICONWARNING);
            }
            if (prefs.enabled!=previous.enabled || prefs.remember!=previous.remember)
                animateSwitch(id);
            if (!testing && prefs.autoUpdate!=previous.autoUpdate) syncUpdates();
            if (prefs.theme!=previous.theme) theme();
            if (!testing) tray.refresh(win,false);
            reset();
            hint.clear();
        }
        labels();
        invalidate();
    }

    // Validate selection, caret and previous suffix in the preview edit.
    bool type(HWND edit, uint32_t key, bool expand=true) {
        if ((!prefs.enabled && !prefs.tracksMacros()) || (key==SK_ESCAPE && !prefs.escape)) {
            reset();
            return false;
        }
        DWORD start=0,end=0;
        SendMessageW(edit,EM_GETSEL,reinterpret_cast<WPARAM>(&start),reinterpret_cast<LPARAM>(&end));
        const auto text=value(edit);
        const unsigned owned=state.length+macro.prefix_length;
        bool match=active==edit && start==end && start==anchor && start>=owned && start<=text.size();
        if (match) {
            match=std::equal(macro.prefix,macro.prefix+macro.prefix_length,text.begin()+start-owned) &&
                  std::equal(state.text,state.text+state.length,text.begin()+start-state.length);
        }
        sk_host_plan out{};
        previewInput(state,macro,key,out,prefs.flags(),prefs.enabled,prefs.tracksMacros(),match);
        auto &plan=out.word;
        if (expand && out.lookup) {
            if (const auto *body=prefs.macro(macroTrigger(macro))) {
                auto limit=static_cast<size_t>(SendMessageW(edit,EM_GETLIMITTEXT,0,0));
                if (text.size()-owned+body->size()<limit) {
                    SendMessageW(edit,EM_SETSEL,start-owned,start);
                    SendMessageW(edit,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(body->c_str()));
                    reset();
                    hint.clear();
                    invalidate();
                    return false;
                }
            }
        }
        if (plan.action==SK_EDIT || plan.action==SK_EDIT_COMMIT) {
            const auto &change=plan.edit;
            if (start<change.erase_count) { reset(); return false; }
            start -= change.erase_count;
            std::wstring suffix;
            for (unsigned i=0;i<change.insert_count;++i)
                suffix.push_back(static_cast<wchar_t>(change.insert[i]));
            const auto limit = static_cast<size_t>(SendMessageW(edit,EM_GETLIMITTEXT,0,0));
            if (text.size()-(end-start)+suffix.size()>limit) { reset(); return false; }
            SendMessageW(edit,EM_SETSEL,start,end);
            SendMessageW(edit,EM_REPLACESEL,TRUE,reinterpret_cast<LPARAM>(suffix.c_str()));
            anchor = start + static_cast<DWORD>(suffix.size());
        } else anchor=end;
        if (edit==child[Sample]) {
            const auto &raw=plan.action==SK_EDIT?plan.next:state;
            if (raw.raw_length || plan.action==SK_EDIT) {
                hint.clear();
                for (unsigned i=0;i<raw.raw_length;++i) hint.push_back(static_cast<wchar_t>(raw.raw[i]));
            }
            RECT line{px(16),px(144),px(width-16),px(188)};
            InvalidateRect(win,&line,FALSE);
        }
        macro=out.macro;
        state=plan.next;
        active=edit;
        // A passed-through overflow key advances the native caret. Keep
        // literal mode until the next delimiter even with an empty mark.
        if (plan.action!=SK_EDIT && key>=32 && (state.literal || macro.prefix_length || macro.blocked))
            anchor=(plan.action==SK_EDIT_COMMIT ? anchor : start)+1;
        return plan.action==SK_EDIT;
    }
    void paint(Paint &c);
    void button(Paint &c,int id,UINT flags) const;
    void syncBackend() {
        const auto stored=Preferences::read();
        if (stored.backend==InputBackend::TSF) hook::stop();
        else if (!hook::start(win)) {
            stored.saveBackend(InputBackend::TSF);
            MessageBoxW(win,L"Không bật được Hook.",L"SKey",MB_ICONWARNING);
        }
    }
    bool create();
    bool checkButtons();
    bool check();
    static LRESULT CALLBACK subclass(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
    static LRESULT CALLBACK proc(HWND,UINT,WPARAM,LPARAM);
};

void App::paint(Paint &c) {
    const int brand=page==Home?20:60;
    if (badge) {
        HDC dc=c.g.GetHDC();
        DrawIconEx(dc,px(brand),px(16),badge,px(28),px(28),0,nullptr,DI_NORMAL);
        c.g.ReleaseHDC(dc);
    }
    c.text(L"SKey",brand+36,0,60,60,17,p.ink,true);
    if (page!=Home) {
        c.line(156,20,156,40,p.line);
        c.text(page==Preview?L"Gõ thử":L"Bảng phím",168,0,132,60,16,p.ink,true);
    }
    if (page==Home) {
        c.box(16,60,cardWidth,80,12,p.card,p.line);
        c.box(32,76,48,48,12,prefs.enabled?p.action:p.group);
        c.icon(Glyph::Type,44,88,prefs.enabled?(dark?p.paper:p.card):p.muted);
        c.text(L"Tiếng Việt",92,72,200,30,20,p.ink,true);
        c.text(prefs.backend==InputBackend::Hook?L"Unicode · Hook":L"Unicode · TSF",
               93,100,200,24,14,p.muted);

        c.text(L"Gõ & Quy tắc",18,142,cardWidth,38,14,p.muted,true);
        c.box(16,180,cardWidth,168,12,p.card,p.line);
        c.text(L"Kiểu gõ",32,180,180,56,15,p.ink);
        c.divider(32,236,384,p.line);
        c.text(L"Đặt dấu",32,236,180,56,15,p.ink);
        c.divider(32,292,384,p.line);
        c.text(L"Chế độ nhập",32,292,180,56,15,p.ink);

        c.text(L"Phím tắt & Ứng dụng",18,350,cardWidth,38,14,p.muted,true);
        c.box(16,388,cardWidth,112,12,p.card,p.line);
        c.text(L"Phím chuyển",32,388,148,56,15,p.ink);
        c.divider(32,444,384,p.line);
        c.text(L"Nhớ theo ứng dụng",32,444,300,56,15,p.ink);
    } else if (page==Preview) {
        c.box(16,64,cardWidth,124,12,p.card,GetFocus()==child[Sample]?p.blue:p.line);
        c.divider(32,140,384,p.line);
        const std::wstring raw=!prefs.enabled?L"Bộ gõ đang tắt":
            !hint.empty()?L"Phím đã gõ   "+hint:
            prefs.coreMethod()==SK_TELEX?L"Ví dụ   tieengs Vieetj  →  tiếng Việt":
                                   L"Ví dụ   tie61ng Vie65t  →  tiếng Việt";
        c.text(raw.c_str(),32,144,384,40,14,p.muted);
    } else {
        struct Row { const wchar_t *output,*telex,*vni; };
        constexpr Row rows[] = {
            {L"á",L"as",L"a1"}, {L"à",L"af",L"a2"}, {L"ả",L"ar",L"a3"},
            {L"ã",L"ax",L"a4"}, {L"ạ",L"aj",L"a5"}, {L"đ",L"dd",L"d9"},
            {L"ă",L"aw",L"a8"}, {L"â",L"aa",L"a6"}, {L"ê",L"ee",L"e6"},
            {L"ô",L"oo",L"o6"}, {L"ơ",L"ow",L"o7"}, {L"ư",L"uw",L"u7"}
        };
        c.box(16,64,cardWidth,296,12,p.card,p.line);
        c.line(width/2,80,width/2,344,p.line,c.pixel);
        for (int col=0;col<2;++col) {
            const int x=24+208*col;
            const wchar_t *heads[] = {L"Chữ",L"Telex",L"VNI"};
            for(int i=0;i<3;++i)
                c.text(heads[i],x+64*i,68,64,40,14,p.muted,true,StringAlignmentCenter);
            c.divider(x+8,108,176,p.line);
            for (int i=0;i<6;++i) {
                const auto &r=rows[col*6+i];
                const int y=112+40*i;
                c.text(r.output,x,y,64,40,18,p.blue,true,StringAlignmentCenter);
                c.text(r.telex,x+64,y,64,40,15,p.ink,false,StringAlignmentCenter);
                c.text(r.vni,x+128,y,64,40,15,p.ink,false,StringAlignmentCenter);
            }
        }
    }
}

void App::button(Paint &c,int id,UINT flags) const {
    const auto &r=layout[id];
    const bool hot=hover==id || (flags&ODS_SELECTED);
    if (id==Back || id==Clear || id>=More) {
        const bool danger=id==ClosePanel && hot;
        if (hot) c.box(2,2,36,36,8,danger?0xc42b1c:p.line);
        if (id==Minimize) c.line(14,20,26,20,p.ink,1.4f);
        else c.icon(id==Back?Glyph::Back:id==More?Glyph::More:Glyph::Cross,
                    8,8,danger?0xffffff:p.ink);
    } else if (id==Enabled || id==Remember) {
        const bool on=id==Enabled?prefs.enabled:prefs.remember;
        c.box(8,8,44,24,12,on?p.action:hot?p.group:p.card,on?0:p.muted);
        const int radius=hot?9:8;
        int thumb=on?40:20;
        if (id==sliding) {
            const float t=1.f-std::min(1.f,float(GetTickCount()-slideStart)/float(slideDuration));
            const int remaining=int(20*t*t*(3-2*t)+0.5f);
            thumb+=on?-remaining:remaining;
        }
        c.dot(thumb-radius,20-radius,2*radius,on?(dark?p.paper:p.card):p.muted);
    } else if (id==Method) {
        c.box(0,2,r.w,36,8,hot?p.group:p.card,p.line);
        c.text(methods[prefs.method],10,0,r.w-44,r.h,14,p.ink);
        c.line(166,18,171,23,p.muted,1.6f);
        c.line(171,23,176,18,p.muted,1.6f);
    } else if (id==Keyboard) {
        c.box(0,2,r.w,36,18,hot?p.line:p.group);
        c.text(chordName(prefs.toggleKey).c_str(),4,0,r.w-8,r.h,14,p.ink,true,StringAlignmentCenter);
    } else if (id>=MacrosButton && id<=KeysButton) {
        constexpr Glyph icons[]={Glyph::Flash,Glyph::Apps,Glyph::Write,Glyph::Type};
        c.box(0,0,r.w,r.h,10,hot?p.group:p.card,hot?p.blue:p.line);
        c.icon(icons[id-MacrosButton],(r.w-24)/2,10,p.blue);
        c.text(r.name,0,34,r.w,28,14,p.ink,true,StringAlignmentCenter);
    } else {
        // Each button owns half of the same track, including its rounded end.
        const bool on=selected(id);
        const bool right=id==Modern || id==HookMode;
        c.box(right?-r.w:0,0,2*r.w,r.h,20,p.group);
        if (on || hot) c.box(right?1:3,3,r.w-4,r.h-6,17,on?p.selected:p.line);
        c.text(r.name,0,0,r.w,r.h,14,on?p.blue:p.muted,on,StringAlignmentCenter);
    }
    if ((flags&ODS_FOCUS) && !(flags&ODS_NOFOCUSRECT)) c.focus(r.w,r.h,p.blue);
}

LRESULT CALLBACK App::subclass(HWND wnd,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data) {
    auto &a=*reinterpret_cast<App *>(data);
    bool edit=id==Sample;
    if (msg==WM_NCDESTROY) RemoveWindowSubclass(wnd,subclass,id);
    if (!edit) {
        if (msg==WM_ERASEBKGND) return TRUE;
        if (msg==WM_MOUSEMOVE && a.hover!=static_cast<int>(id)) {
            a.hover=static_cast<int>(id);
            TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,wnd,0};
            TrackMouseEvent(&track);
            InvalidateRect(wnd,nullptr,FALSE);
        }
        if (msg==WM_MOUSELEAVE) {
            if (a.hover==static_cast<int>(id)) a.hover=-1;
            InvalidateRect(wnd,nullptr,FALSE);
        }
        if (msg==WM_SETCURSOR) { SetCursor(LoadCursorW(nullptr,IDC_HAND)); return TRUE; }
    } else {
        switch(msg) {
        case WM_PAINT:
            if (!GetWindowTextLengthW(wnd)) {
                const auto ret=DefSubclassProc(wnd,msg,w,l);
                HDC dc=GetDC(wnd);
                const auto old=SelectObject(dc,a.sampleFont);
                SetTextColor(dc,rgb(a.p.muted));
                SetBkMode(dc,TRANSPARENT);
                const wchar_t *cue=L"Gõ thử…";
                TextOutW(dc,a.px(4),0,cue,lstrlenW(cue));
                SelectObject(dc,old);
                ReleaseDC(wnd,dc);
                return ret;
            }
            break;
        case WM_CHAR:
            if ((w>=32 && w!=127) || w==SK_BACKSPACE || w==SK_ESCAPE || w==VK_RETURN) {
                if (a.type(wnd,static_cast<uint32_t>(w))) return 0;
            }
            break;
        case WM_KEYDOWN:
            switch(w) {
            case VK_END: case VK_HOME: case VK_LEFT: case VK_RIGHT: case VK_UP:
            case VK_DOWN: case VK_DELETE: case VK_PRIOR: case VK_NEXT:
                if (a.active==wnd) a.type(wnd,' ',false);
                a.reset(); break;

            default: break;
            }
            break;
        case WM_PASTE:
        case WM_CUT: case WM_CLEAR: case WM_UNDO: a.reset(); break;
        case WM_KILLFOCUS: case WM_LBUTTONDOWN:
            if (a.active==wnd) a.type(wnd,' ',false);
            a.reset();
            InvalidateRect(a.win,nullptr,FALSE);
            break;
        case WM_SETFOCUS:
            InvalidateRect(a.win,nullptr,FALSE);
            break;
        default: break;
        }
    }
    return DefSubclassProc(wnd,msg,w,l);
}

bool App::create() {
    if (!testing) {
        prefs=Preferences::read();
    }
    for (int i=0;i<Count;++i) {
        const bool edit=i==Sample;
        DWORD flags=WS_TABSTOP|WS_CHILD;
        if (i==Sample) flags|=ES_AUTOHSCROLL;
        else flags|=BS_OWNERDRAW;
        child[i]=CreateWindowExW(0,edit?L"EDIT":L"BUTTON",
            edit?L"":layout[i].name,flags,0,0,0,0,
            win,reinterpret_cast<HMENU>(static_cast<INT_PTR>(base+i)),instance,nullptr);
        if (!child[i] || !SetWindowSubclass(child[i],subclass,i,reinterpret_cast<DWORD_PTR>(this)))
            return false;
        if (edit) SendMessageW(child[i],EM_LIMITTEXT,2048,0);
    }
    labels();
    theme();
    position();
    show(Home);
    if (!testing) {
        syncBackend();
        syncUpdates();
        tray.restartMessage=RegisterWindowMessageW(L"TaskbarCreated");
        tray.refresh(win);
    }
    return true;
}

LRESULT CALLBACK App::proc(HWND wnd,UINT msg,WPARAM w,LPARAM l) {
    auto *a=reinterpret_cast<App *>(GetWindowLongPtrW(wnd,GWLP_USERDATA));
    if (msg==WM_NCCREATE) {
        a=static_cast<App *>(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams);
        a->win=wnd;
        SetWindowLongPtrW(wnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(a));
    }
    if (!a) return DefWindowProcW(wnd,msg,w,l);
    if (a->tray.restartMessage && msg==a->tray.restartMessage) {
        a->tray.installed=false;
        a->tray.refresh(wnd);
        return 0;
    }
    switch (msg) {
    case WM_NCCALCSIZE:
        // The initial calculation passes a RECT (w == FALSE), subsequent
        // resizes pass NCCALCSIZE_PARAMS. Both must retain the full bounds.
        return 0;
    case WM_NCHITTEST: {
        POINT pt{GET_X_LPARAM(l),GET_Y_LPARAM(l)};
        ScreenToClient(wnd,&pt);
        if (pt.y<a->px(60) && ChildWindowFromPointEx(wnd,pt,CWP_SKIPINVISIBLE)==wnd)
            return HTCAPTION;
        return HTCLIENT;
    }
    case WM_CREATE: return a->create()?0:-1;
    case Tray::message:
        if (!a->testing && IsWindowEnabled(wnd)) {
            if (l==NIN_BALLOONUSERCLICK && !a->available.version.empty()) a->click(InstallUpdate);
            if (l==WM_RBUTTONUP || l==WM_CONTEXTMENU) a->menu(true);
            if (l==WM_LBUTTONUP || l==NIN_SELECT || l==NIN_KEYSELECT) {
                a->tray.refresh(wnd);
                if (a->tray.effective.forced) a->menu(true);
                else a->click(ToggleHere);
            }
        }
        return 0;
    case hook::toggleMessage:
        hook::saveToggle();
        return 0;
    case hook::refreshMessage:
        if (!a->testing) {
            hook::refresh();
            a->tray.refresh(wnd);
        }
        return 0;
    case tray_changed:
        if (!a->testing) {
            a->syncBackend();
            a->syncUpdates();
            hook::refresh();
            a->tray.refresh(wnd);
            if (IsWindowVisible(wnd) && IsWindowEnabled(wnd) && GetForegroundWindow()!=wnd)
                a->reload();
        }
        return 0;
    case WM_TIMER:
        if (w==slideTimer && a->sliding>=0) {
            InvalidateRect(a->child[a->sliding],nullptr,FALSE);
            if (GetTickCount()-a->slideStart>=slideDuration) {
                KillTimer(wnd,slideTimer);
                a->sliding=-1;
            }
        }
        if (w==updateTimer && a->scheduled && Preferences::read().autoUpdate) {
            SetTimer(wnd,updateTimer,24*60*60*1000,nullptr);
            a->startUpdate(UpdateAction::Background);
        }
        return 0;
    case update_result:
        a->finishUpdate();
        return 0;
    case WM_CLOSE:
        if (a->tray.installed && !a->testing) { ShowWindow(wnd,SW_HIDE); return 0; }
        return DefWindowProcW(wnd,msg,w,l);
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC dc=BeginPaint(wnd,&paint);
        RECT rect{};
        GetClientRect(wnd,&rect);
        buffered(dc,rect,a->zoom(),a->p.paper,[&](Paint &c) { a->paint(c); });
        EndPaint(wnd,&paint);
        return 0;
    }
    case WM_DRAWITEM: {
        const auto &item=*reinterpret_cast<DRAWITEMSTRUCT *>(l);
        const int id=static_cast<int>(item.CtlID)-base;
        if (item.CtlType!=ODT_BUTTON || id<0 || id>=Count) return FALSE;
        const bool canvas=id>=More || (id>=MacrosButton && id<=Back);
        buffered(item.hDC,item.rcItem,a->zoom(),canvas?a->p.paper:a->p.card,
                 [&](Paint &c) { a->button(c,id,item.itemState); });
        return TRUE;
    }
    case WM_CTLCOLOREDIT: {
        auto dc=reinterpret_cast<HDC>(w);
        SetTextColor(dc,rgb(a->p.ink));
        SetBkColor(dc,rgb(a->p.card));
        return reinterpret_cast<LRESULT>(a->bodyBrush);
    }
    case WM_COMMAND: {
        const int id=LOWORD(w)-base;
        if (id>=0 && id<Count && HIWORD(w)==BN_CLICKED)
            a->click(layout[id].command?layout[id].command:id);
        if (HIWORD(w)==EN_CHANGE && id==Sample) {
            if (!GetWindowTextLengthW(a->child[id])) {
                a->hint.clear();
                InvalidateRect(wnd,nullptr,FALSE);
            }
            InvalidateRect(a->child[id],nullptr,TRUE);
        }
        return 0;
    }
    case WM_ACTIVATE:
        if (LOWORD(w)!=WA_INACTIVE && a->child[ClosePanel] && !a->testing) {
            a->reload();
        }
        return DefWindowProcW(wnd,msg,w,l);
    case WM_SETTINGCHANGE:
        if (a->child[ClosePanel] && !a->prefs.theme) a->theme();
        return 0;
    case WM_DPICHANGED: {
        auto rect=reinterpret_cast<RECT *>(l);
        a->dpi=HIWORD(w);
        const auto bounds=a->frame();
        SetWindowPos(wnd,nullptr,rect->left,rect->top,bounds.right-bounds.left,
                     bounds.bottom-bounds.top,SWP_NOZORDER|SWP_NOACTIVATE);
        a->position();
        return 0;
    }
    case WM_SETFOCUS:
        if (a->child[Clear]) SetFocus(a->first());
        return 0;
    case WM_DESTROY:
        if (!a->testing) hook::stop();
        a->tray.remove(wnd);
        PostQuitMessage(0);
        return 0;
    default: return DefWindowProcW(wnd,msg,w,l);
    }
}

// Exercise the native owner-draw path against a contrasting destination.
// In particular, the first row and column must belong to the control.
bool App::checkButtons() {
    HDC screen=GetDC(win);
    HDC dc=CreateCompatibleDC(screen);
    HBITMAP bitmap=CreateCompatibleBitmap(screen,px(width),px(80));
    ReleaseDC(win,screen);
    auto old=SelectObject(dc,bitmap);
    bool ok=old!=nullptr;
    RECT bounds[Count]{};
    for (int i=0;ok && i<Count;++i) {
        if (i>=Back && i<More) continue;
        RECT &r=bounds[i];
        GetWindowRect(child[i],&r);
        MapWindowPoints(nullptr,win,reinterpret_cast<POINT *>(&r),2);
        if (r.left<0 || r.top<0 || r.right>px(width) || r.bottom>px(height()) ||
            !(GetWindowLongW(child[i],GWL_STYLE)&WS_VISIBLE)) ok=false;
        RECT overlap{};
        for (int j=0;j<i;++j)
            if (IntersectRect(&overlap,&r,&bounds[j])) ok=false;
        const int w=r.right-r.left,h=r.bottom-r.top;
        PatBlt(dc,0,0,w,h,BLACKNESS);
        const int saved=SaveDC(dc);
        SendMessageW(child[i],WM_PRINTCLIENT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT);
        RestoreDC(dc,saved);
        const auto surface=rgb(i>=MacrosButton?p.paper:p.card);
        // The shared track touches the inner corners of each segment.
        const int x=i==Modern || i==HookMode?w-1:0;
        if (GetPixel(dc,x,0)!=surface || GetPixel(dc,x,h-1)!=surface) ok=false;
        if (i==Enabled || i==Remember) {
            for (int col=0;col<w;++col) if (GetPixel(dc,col,0)!=surface) ok=false;
            for (int row=0;row<h;++row) if (GetPixel(dc,0,row)!=surface) ok=false;
        }
    }
    SelectObject(dc,old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    return ok;
}

// Hidden-window CI path. It uses standard Windows controls and never
// touches saved preferences, starts an external process or registers TSF.
bool App::check() {
    auto sendKeys=[&](Control edit,const wchar_t *keys) {
        for (;*keys;++keys) SendMessageW(child[edit],WM_CHAR,*keys,1);
    };
    auto press=[&](Control id) {
        SendMessageW(win,WM_COMMAND,MAKEWPARAM(base+id,BN_CLICKED),reinterpret_cast<LPARAM>(child[id]));
    };
    if (!testing || page!=Home || !value(child[Sample]).empty()) return false;
    RECT client{};
    GetClientRect(win,&client);
    if (client.right!=px(width) || client.bottom!=px(height())) return false;
    auto hit=[&](int x,int y) {
        POINT pt{px(x),px(y)};
        ClientToScreen(win,&pt);
        return SendMessageW(win,WM_NCHITTEST,0,MAKELPARAM(pt.x,pt.y));
    };
    if (hit(180,30)!=HTCAPTION || hit(180,100)!=HTCLIENT) return false;
    for (int id:{More,Minimize,ClosePanel})
        if (hit(layout[id].x+20,30)!=HTCLIENT) return false;
    if (Preferences::decode(0x56530104ul).modern ||
        Preferences::decode(0x56530104ul).method!=SK_VNI) return false;
    HMENU popup=makeMenu();
    if (!popup) return false;
    const auto missing=static_cast<UINT>(-1);
    bool hasActions=GetMenuState(popup,TryTyping,MF_BYCOMMAND)!=missing &&
                    GetMenuState(popup,ShowKeys,MF_BYCOMMAND)!=missing &&
                    GetMenuState(popup,ShowMacros,MF_BYCOMMAND)!=missing &&
                    GetMenuState(popup,ShowApps,MF_BYCOMMAND)!=missing &&
                    GetMenuState(popup,Keyboard,MF_BYCOMMAND)!=missing;
    DestroyMenu(popup);
    if (!hasActions || !prefs.autoUpdate) return false;
    click(AutoUpdate);
    if (prefs.autoUpdate) return false;
    available.version="0.6.0";
    popup=makeMenu(true);
    if (!popup) return false;
    wchar_t title[80]{};
    GetMenuStringW(popup,0,title,80,MF_BYPOSITION);
    bool updateMenu=GetMenuItemID(popup,0)==InstallUpdate &&
        lstrcmpW(title,L"Cập nhật SKey v0.6.0…")==0 &&
        GetMenuState(popup,AutoUpdate,MF_BYCOMMAND)==MF_UNCHECKED;
    DestroyMenu(popup);
    if (!updateMenu) return false;
    available={};
    click(AutoUpdate);
    click(SetTelex);
    click(TryTyping);
    if (page!=Preview) return false;
    sendKeys(Sample,L"Hoaf ");
    if (value(child[Sample])!=L"Hòa ") return false;
    press(Clear);
    press(Back);
    press(Modern);
    if (!Preferences::decode(prefs.encode()).modern) return false;
    click(TryTyping);
    sendKeys(Sample,L"Hoaf ");
    if (value(child[Sample])!=L"Hoà ") return false;
    press(Clear);
    sendKeys(Sample,L"tieengs ");
    if (value(child[Sample])!=L"tiếng ") return false;
    sendKeys(Sample,L"bafc,");
    if (value(child[Sample])!=L"tiếng bafc,") return false;
    press(Clear);
    sendKeys(Sample,L"as\x1b");
    if (value(child[Sample])!=L"as") return false;
    press(Clear);
    sendKeys(Sample,L"bafc");
    SendMessageW(child[Sample],EM_SETSEL,0,0);
    sendKeys(Sample,L",");
    if (value(child[Sample])!=L",bàc") return false;
    press(Clear);
    press(Back);
    click(SetVni);
    click(TryTyping);
    sendKeys(Sample,L"tie61ng\b");
    if (value(child[Sample])!=L"tiến") return false;
    press(Clear);
    press(Back);
    press(Enabled);
    click(TryTyping);
    sendKeys(Sample,L"a1");
    if (value(child[Sample])!=L"a1") return false;
    press(Back);
    press(Enabled);
    press(Remember);
    if (!prefs.remember || !Preferences::decode(prefs.encode()).remember) return false;
    click(SimpleOne);
    if (prefs.flags()!=SK_SIMPLE1 || Preferences::decode(prefs.encode()).method!=2) return false;
    click(SimpleTwo);
    if (prefs.flags()!=SK_SIMPLE2 || Preferences::decode(prefs.encode()).method!=3) return false;
    click(Spelling); click(Restore); click(FreeTone); click(FJWZ);
    if (Preferences::decode(prefs.encode()).flags()!=
        (SK_SIMPLE2|SK_NO_SPELL|SK_NO_RESTORE|SK_STRICT|SK_FJWZ)) return false;
    click(Spelling); click(Restore); click(FreeTone); click(FJWZ);
    click(TryTyping);
    press(Clear);
    sendKeys(Sample,L"w ");
    if (value(child[Sample])!=L"w ") return false;
    click(SetTelex);
    press(Clear);
    size_t bad=0;
    Macros imported;
    if (!parseMacros(L"\ufeff; EVKey\r\n[test]\r\nDN:Đà Nẵng\nqq=Lưu\\nÝ\nABC\t123",imported,bad) ||
        imported.size()!=3 || imported[L"qq"]!=L"Lưu\nÝ" || imported[L"abc"]!=L"123") return false;
    if (parseMacros(L"good:ok\nbad",imported,bad) || bad!=2 || imported.size()!=3) return false;
    prefs.entries=std::make_shared<Macros>(std::move(imported));
    prefs.macros=true;
    sendKeys(Sample,L"dn ");
    if (value(child[Sample])!=L"Đà Nẵng ") return false;
    prefs.macrosOff=true;
    press(Clear);
    press(Enabled);
    sendKeys(Sample,L"DN ");
    if (value(child[Sample])!=L"Đà Nẵng ") return false;
    press(Enabled);
    press(Back);
    Preferences sample;
    sample.remember=true;
    sample.apply(RememberE,false);
    if (sample.enabled || sample.forced) return false;
    sample.apply(ForceV,true);
    if (!sample.enabled || !sample.forced || sample.excluded) return false;
    sample.apply(Automatic,game(L"cs2.exe",{}));
    if (sample.enabled || !sample.excluded) return false;
    if (!validChord(Preferences::defaultToggle) || validChord('A') ||
        !validChord(MAKEWORD(0,HOTKEYF_CONTROL|HOTKEYF_SHIFT))) return false;
    if (versionStatus("v0.6.0")!=UpdateStatus::NewVersion ||
        versionStatus("v0.5.0")!=UpdateStatus::Current ||
        versionStatus("v0.6.0-rc")!=UpdateStatus::Unavailable) return false;
    auto trayIcon=[&](Rule rule,WORD expected) {
        sample.apply(rule,false);
        HICON icon=Tray::icon(sample);
        if (!icon) return false;
        ICONINFOEXW info{};
        info.cbSize=sizeof(info);
        bool loaded=GetIconInfoExW(icon,&info)!=FALSE;
        DestroyIcon(icon);
        if (!loaded) return false;
        DeleteObject(info.hbmColor);
        DeleteObject(info.hbmMask);
        return info.wResID==expected;
    };
    if (!trayIcon(ForceV,IDI_TRAY_V) || !trayIcon(ForceE,IDI_TRAY_E) ||
        !trayIcon(Exclude,IDI_TRAY_OFF)) return false;
    for (auto dialog:{D_PROFILES,D_MACROS,D_SHORTCUTS})
        if (!FindResourceW(instance,MAKEINTRESOURCEW(dialog),RT_DIALOG)) return false;
    press(HookMode);
    if (prefs.backend!=InputBackend::Hook || !selected(HookMode)) return false;
    press(TsfMode);
    if (prefs.backend!=InputBackend::TSF || !selected(TsfMode)) return false;
    const UINT original=dpi;
    for (UINT scale:{96u,120u,144u,192u}) {
        dpi=scale;
        position();
        click(Light);
        if (dark || !checkButtons()) return false;
        click(Dark);
        if (!dark || !checkButtons()) return false;
    }
    dpi=original;
    position();
    click(Light);
    if (dark) return false;
    press(PreviewButton);
    if (page!=Preview) return false;
    press(Back);
    press(KeysButton);
    if (page!=Reference || hit(32,30)!=HTCLIENT) return false;
    press(Back);
    return page==Home;
}

int run(HINSTANCE instance,int display,bool testing) {
    if (!testing) {
        if (HWND opened=FindWindowW(companion_class,nullptr)) {
            ShowWindowAsync(opened,SW_RESTORE);
            SetForegroundWindow(opened);
            return 0;
        }
    }
    App app;
    app.instance=instance;
    app.testing=testing;
    WNDCLASSW wc{};
    wc.hInstance=instance;
    wc.lpszClassName=sk_win::companion_class;
    wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(ID_APPICON));
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.lpfnWndProc=App::proc;
    if (!wc.hIcon || !RegisterClassW(&wc)) return 2;
    app.dpi=GetDpiForSystem();
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    RECT bounds=app.frame();
    while (app.dpi>72 && (bounds.bottom-bounds.top>work.bottom-work.top ||
                         bounds.right-bounds.left>work.right-work.left)) {
        app.dpi-=4;
        bounds=app.frame();
    }
    const int w=bounds.right-bounds.left, h=bounds.bottom-bounds.top;
    HWND wnd=CreateWindowExW(0,wc.lpszClassName,L"SKey",windowStyle,
        (work.right+work.left-w)/2,(work.top+work.bottom-h)/2,w,h,nullptr,nullptr,instance,&app);
    if (!wnd) return 3;
    if (testing) {
        bool passed=app.check();
        DestroyWindow(wnd);
        return passed?0:4;
    }
    ShowWindow(wnd,display);
    UpdateWindow(wnd);
    SendMessageW(wnd,WM_CHANGEUISTATE,MAKEWPARAM(UIS_SET,UISF_HIDEFOCUS),0);
    SetFocus(app.first());
    MSG msg{};
    WORD modifierChord=0;
    while (GetMessageW(&msg,nullptr,0,0)>0) {
        if (msg.message==WM_KEYUP || msg.message==WM_SYSKEYUP) {
            if (modifier(msg.wParam)&HIBYTE(modifierChord)) {
                if (modifierChord==app.prefs.toggleKey) app.click(Enabled);
                else if (app.page==Preview && app.state.length && app.prefs.escape &&
                         modifierChord==app.prefs.restoreKey)
                    app.type(app.child[Sample],SK_ESCAPE);
                modifierChord=0;
            }
        }
        if (msg.message==WM_KEYDOWN || msg.message==WM_SYSKEYDOWN) {
            modifierChord=0;
            if (modifier(msg.wParam)) {
                auto chord=chordFor(msg.wParam);
                if (chord==app.prefs.toggleKey || chord==app.prefs.restoreKey) {
                    modifierChord=chord;
                    continue;
                }
            }
            if (shortcut(app.prefs.toggleKey,msg.wParam)) {
                if (!(msg.lParam&(1L<<30))) app.click(Enabled);
                continue;
            }
            if (app.page==Preview && app.prefs.escape && app.state.length &&
                app.state.literal!=SK_EXPLICIT && shortcut(app.prefs.restoreKey,msg.wParam)) {
                app.type(app.child[Sample],SK_ESCAPE);
                continue;
            }
            if (!modifier(msg.wParam) && (pressed(VK_CONTROL)||pressed(VK_MENU))) app.reset();
        }
        if (msg.message==WM_KEYDOWN) {
            if (msg.wParam==VK_ESCAPE && app.page!=Home &&
                (!app.prefs.escape || app.prefs.restoreKey!=VK_ESCAPE || !app.state.length || app.state.literal==SK_EXPLICIT)) {
                app.show(Home);
                continue;
            }
            if (msg.wParam==VK_TAB) {
                SendMessageW(wnd,WM_CHANGEUISTATE,MAKEWPARAM(UIS_CLEAR,UISF_HIDEFOCUS),0);
                auto next=GetNextDlgTabItem(wnd,GetFocus(),GetKeyState(VK_SHIFT)<0);
                if (next) SetFocus(next);
                continue;
            }
            if (msg.wParam==VK_RETURN && msg.hwnd!=app.child[Sample]) {
                SendMessageW(msg.hwnd,BM_CLICK,0,0);
                continue;
            }
            if (GetKeyState(VK_CONTROL)<0 && msg.wParam>='1' && msg.wParam<='3') {
                app.show(static_cast<Page>(msg.wParam-'1'));
                continue;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR command,int display) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    ULONG_PTR token=0;
    GdiplusStartupInput input;
    if (GdiplusStartup(&token,&input,nullptr)!=Ok) return 1;
    int result=run(instance,display,command && (!lstrcmpW(command,L"--self-test") || !lstrcmpW(command,L"--test")));
    GdiplusShutdown(token);
    return result;
}
