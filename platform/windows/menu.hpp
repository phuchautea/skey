#pragma once
#include "painting.hpp"
#include <commctrl.h>
#include <string>
#include <vector>

namespace ui {
// Tracks an HMENU like TrackPopupMenuEx, but draws it with the app's palette.
// The panels never take activation, so the owner keeps focus and its caret.
class Menu {
    struct Row {
        UINT id=0;
        HMENU sub=nullptr;
        std::wstring text,hint;
        bool line=false,off=false,checked=false,strong=false;
        int y=0;
        int height() const { return line?9:34; }
        bool open() const { return !line && !off; }
    };
    struct Level {
        HWND wnd=nullptr;
        std::vector<Row> rows;
        int w=0,h=0,hot=-1,from=-1; // from: the parent row it hangs from
    };
    static constexpr wchar_t className[]=L"SKey.Menu";
    static constexpr int inset=6;
    HWND owner;
    bool dark;
    UINT dpi;
    Palette p{};
    std::vector<Level> levels;
    UINT chosen=0;
    bool done=false,visible=true;

    int px(int n) const { return MulDiv(n,static_cast<int>(dpi),96); }

    static std::vector<Row> read(HMENU menu,int &width) {
        std::vector<Row> rows;
        width=0;
        int y=inset;
        // Text metrics only need a graphics context, not the window.
        Bitmap scratch(1,1,PixelFormat32bppPARGB);
        Paint c(scratch,1);
        for (int i=0;i<GetMenuItemCount(menu);++i) {
            wchar_t text[256]{};
            MENUITEMINFOW info{};
            info.cbSize=sizeof(info);
            info.fMask=MIIM_FTYPE|MIIM_STATE|MIIM_ID|MIIM_SUBMENU|MIIM_STRING;
            info.dwTypeData=text;
            info.cch=256;
            if (!GetMenuItemInfoW(menu,static_cast<UINT>(i),TRUE,&info)) continue;
            Row row;
            row.id=info.wID;
            row.sub=info.hSubMenu;
            row.text=text;
            const auto tab=row.text.find(L'\t');
            if (tab!=std::wstring::npos) {
                row.hint=row.text.substr(tab+1);
                row.text.resize(tab);
            }
            row.line=(info.fType&MFT_SEPARATOR)!=0;
            row.off=(info.fState&MFS_DISABLED)!=0;
            row.checked=(info.fState&MFS_CHECKED)!=0;
            row.strong=(info.fState&MFS_DEFAULT)!=0;
            row.y=y;
            y+=row.height();
            int w=c.measure(row.text.c_str(),14,row.strong).cx+68;
            if (!row.hint.empty()) w+=c.measure(row.hint.c_str(),13).cx;
            width=std::max(width,w);
            rows.push_back(std::move(row));
        }
        return rows;
    }
    // Below the anchor and aligned to its right edge, or beside a parent row.
    // An empty anchor is a click point. Flip when the monitor runs out of room.
    bool show(HMENU menu,const RECT &anchor,int from) {
        Level next;
        next.from=from;
        next.rows=read(menu,next.w);
        if (next.rows.empty()) return false;
        const bool beside=from>=0;
        const int gap=px(4);
        next.w=std::max(px(next.w),beside?0:static_cast<int>(anchor.right-anchor.left));
        next.h=px(next.rows.back().y+next.rows.back().height()+inset);
        MONITORINFO monitor{};
        monitor.cbSize=sizeof(monitor);
        GetMonitorInfoW(MonitorFromRect(&anchor,MONITOR_DEFAULTTONEAREST),&monitor);
        const RECT &work=monitor.rcWork;
        int x=beside?anchor.right-gap:anchor.left==anchor.right?anchor.left:anchor.right-next.w;
        int y=beside?anchor.top-px(inset):anchor.bottom+gap;
        if (beside && x+next.w>work.right) x=anchor.left+gap-next.w;
        if (!beside && y+next.h>work.bottom) y=anchor.top-gap-next.h;
        x=std::max<int>(work.left,std::min<int>(x,work.right-next.w));
        y=std::max<int>(work.top,std::min<int>(y,work.bottom-next.h));
        next.wnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE,className,L"",
            WS_POPUP|WS_CAPTION,x,y,next.w,next.h,owner,nullptr,GetModuleHandleW(nullptr),this);
        if (!next.wnd) return false;
        const BOOL still=TRUE;
        DwmSetWindowAttribute(next.wnd,3,&still,sizeof(still)); // no window transition
        p=dress(next.wnd,dark);
        levels.push_back(std::move(next));
        if (visible) ShowWindow(levels.back().wnd,SW_SHOWNOACTIVATE);
        return true;
    }
    void trim(size_t count) {
        while (levels.size()>count) {
            const HWND wnd=levels.back().wnd;
            levels.pop_back();
            DestroyWindow(wnd);
        }
    }
    bool expand(size_t n,bool first) {
        const auto &row=levels[n].rows[static_cast<size_t>(levels[n].hot)];
        RECT r{};
        GetWindowRect(levels[n].wnd,&r);
        r.bottom=r.top+px(row.y+row.height());
        r.top+=px(row.y);
        const HMENU sub=row.sub;
        trim(n+1);
        if (!show(sub,r,levels[n].hot)) return false;
        if (first) step(levels.size()-1,1);
        return true;
    }
    void light(size_t n,int row) {
        auto &level=levels[n];
        if (level.hot==row) return;
        level.hot=row;
        InvalidateRect(level.wnd,nullptr,FALSE);
        if (row<0) return;
        // Assistive technology reads the focused row from the window name.
        const auto &item=level.rows[static_cast<size_t>(row)];
        SetWindowTextW(level.wnd,(item.text+(item.checked?L", đã chọn":L"")).c_str());
        NotifyWinEvent(EVENT_OBJECT_FOCUS,level.wnd,OBJID_CLIENT,CHILDID_SELF);
    }
    void step(size_t n,int way) {
        const int count=static_cast<int>(levels[n].rows.size());
        int row=levels[n].hot;
        if (row<0 && way<0) row=0;
        for (int i=0;i<count;++i) {
            row=(row+count+way)%count;
            if (levels[n].rows[static_cast<size_t>(row)].open()) { light(n,row); return; }
        }
    }
    void activate(size_t n,bool keyboard) {
        if (levels[n].hot<0) return;
        const auto &row=levels[n].rows[static_cast<size_t>(levels[n].hot)];
        if (!row.open()) return;
        if (row.sub) { expand(n,keyboard); return; }
        chosen=row.id;
        done=true;
    }
    bool hit(POINT at,size_t &n,int &row) const {
        for (n=levels.size();n--;) {
            RECT r{};
            GetWindowRect(levels[n].wnd,&r);
            if (!PtInRect(&r,at)) continue;
            row=-1;
            for (size_t i=0;i<levels[n].rows.size();++i) {
                const auto &item=levels[n].rows[i];
                if (item.open() && at.y-r.top>=px(item.y) && at.y-r.top<px(item.y+item.height()))
                    row=static_cast<int>(i);
            }
            return true;
        }
        return false;
    }
    void hover(POINT at) {
        size_t n=0;
        int row=-1;
        if (!hit(at,n,row)) {
            if (levels.back().hot>=0) light(levels.size()-1,-1);
            return;
        }
        for (size_t i=0;i<n;++i) light(i,levels[i+1].from);
        if (row==levels[n].hot && n+1==levels.size()) return;
        light(n,row);
        // Leave time to cross neighbouring rows on the way to a submenu.
        SetTimer(levels[0].wnd,1,180,nullptr);
    }
    void settle() {
        KillTimer(levels[0].wnd,1);
        POINT at{};
        GetCursorPos(&at);
        size_t n=0;
        int row=-1;
        if (!hit(at,n,row) || (n+1<levels.size() && levels[n+1].from==row)) return;
        trim(n+1);
        light(n,row); // the pointer may have moved since the last mouse message
        if (row>=0 && levels[n].rows[static_cast<size_t>(row)].sub) expand(n,false);
    }
    void typed(wchar_t letter) {
        auto &level=levels.back();
        auto same=[&](const Row &row) {
            return row.open() && !row.text.empty() && CharLowerW(reinterpret_cast<LPWSTR>(static_cast<ULONG_PTR>(row.text[0])))==
                                                      CharLowerW(reinterpret_cast<LPWSTR>(static_cast<ULONG_PTR>(letter)));
        };
        const int count=static_cast<int>(level.rows.size());
        int found=-1,matches=0;
        for (int i=1;i<=count;++i) {
            const int row=(level.hot+i+count)%count;
            if (!same(level.rows[static_cast<size_t>(row)])) continue;
            if (!matches++) found=row;
        }
        if (found<0) return;
        light(levels.size()-1,found);
        if (matches==1) activate(levels.size()-1,true);
    }
    // Closed from outside. track may be waiting, or dispatching a message that
    // opened a dialog, so take the panels off the screen without it.
    void close() {
        if (done) return;
        done=true;
        if (GetCapture()==levels[0].wnd) ReleaseCapture();
        for (const auto &level:levels) ShowWindow(level.wnd,SW_HIDE);
        PostThreadMessageW(GetCurrentThreadId(),WM_NULL,0,0);
    }
    void paint(const Level &level,Paint &c) const {
        const int w=MulDiv(level.w,96,static_cast<int>(dpi));
        c.canvas(w,MulDiv(level.h,96,static_cast<int>(dpi)),p,0);
        for (size_t i=0;i<level.rows.size();++i) {
            const auto &row=level.rows[i];
            if (row.line) { c.divider(inset+8,row.y+4,w-2*inset-16,p.line); continue; }
            if (static_cast<int>(i)==level.hot) c.box(inset,row.y,w-2*inset,34,8,p.hover);
            const Ink ink=row.off?p.muted:row.strong?p.amber:p.ink;
            c.text(row.text.c_str(),inset+12,row.y,w-inset-44,34,14,ink,row.strong);
            c.text(row.hint.c_str(),inset+12,row.y,w-2*inset-24,34,13,p.muted,false,StringAlignmentFar);
            if (row.checked || row.sub)
                c.symbol(row.sub?Glyph::Next:Glyph::Check,w-inset-18,row.y+17,row.sub?10:13,
                         row.sub?p.muted:ink);
        }
    }
    static LRESULT CALLBACK proc(HWND wnd,UINT msg,WPARAM w,LPARAM l) {
        auto *menu=reinterpret_cast<Menu *>(GetWindowLongPtrW(wnd,GWLP_USERDATA));
        if (msg==WM_NCCREATE) {
            menu=static_cast<Menu *>(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams);
            SetWindowLongPtrW(wnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(menu));
        }
        switch (msg) {
        case WM_NCCALCSIZE: return 0;
        case WM_NCACTIVATE: return DefWindowProcW(wnd,msg,TRUE,l); // keep the live material
        case WM_WINDOWPOSCHANGED: revealed(wnd,l); break;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_ERASEBKGND: return 1;
        case WM_CAPTURECHANGED:
            if (!menu->levels.empty() && wnd==menu->levels[0].wnd) menu->close();
            return 0;
        case WM_PRINTCLIENT: case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC dc=msg==WM_PAINT?BeginPaint(wnd,&ps):reinterpret_cast<HDC>(w);
            RECT area{};
            GetClientRect(wnd,&area);
            for (const auto &level:menu->levels) if (level.wnd==wnd)
                buffered(dc,area,float(menu->dpi)/96.f,[&](Paint &c) { menu->paint(level,c); });
            if (msg==WM_PAINT) EndPaint(wnd,&ps);
            return 0;
        }
        default: break;
        }
        return DefWindowProcW(wnd,msg,w,l);
    }
    // The owner losing activation is the only sign of a click in another app.
    static LRESULT CALLBACK watch(HWND wnd,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data) {
        auto &menu=*reinterpret_cast<Menu *>(data);
        if ((msg==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE) || msg==WM_CANCELMODE ||
            msg==WM_DPICHANGED || msg==WM_DESTROY) menu.close();
        if (msg==WM_NCDESTROY) RemoveWindowSubclass(wnd,watch,id);
        return DefSubclassProc(wnd,msg,w,l);
    }

public:
    Menu(HWND parent,bool darkTheme,UINT scale,bool shown=true)
        : owner(parent), dark(darkTheme), dpi(scale), visible(shown) {
        WNDCLASSW cls{};
        cls.hInstance=GetModuleHandleW(nullptr);
        cls.lpszClassName=className;
        cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        cls.lpfnWndProc=proc;
        RegisterClassW(&cls);
    }
    Menu(const Menu &)=delete;
    Menu &operator=(const Menu &)=delete;
    ~Menu() { trim(0); }

    // Returns false once the menu has closed.
    bool key(WPARAM vk) {
        KillTimer(levels[0].wnd,1); // the keyboard takes over from the pointer
        const size_t last=levels.size()-1;
        const auto &level=levels[last];
        const bool sub=level.hot>=0 && level.rows[static_cast<size_t>(level.hot)].sub;
        switch (vk) {
        case VK_DOWN: step(last,1); break;
        case VK_UP: step(last,-1); break;
        case VK_HOME: light(last,-1); step(last,1); break;
        case VK_END: light(last,0); step(last,-1); break;
        case VK_RIGHT: if (sub) activate(last,true); break;
        case VK_LEFT: if (last) trim(last); break;
        case VK_RETURN: case VK_SPACE: activate(last,true); break;
        case VK_ESCAPE:
            if (last) trim(last);
            else done=true;
            break;
        case VK_MENU: case VK_F10: case VK_TAB: done=true; break;
        default: break;
        }
        return !done;
    }
    bool open(HMENU menu,const RECT &anchor,bool pick=false) {
        if (!ensureGdiPlus() || !show(menu,anchor,-1)) return false;
        if (pick) for (size_t i=0;i<levels[0].rows.size();++i)
            if (levels[0].rows[i].checked) light(0,static_cast<int>(i));
        return true;
    }
    UINT result() const { return chosen; }
    HWND window(size_t level) const { return level<levels.size()?levels[level].wnd:nullptr; }
    // Run until a command is chosen. pick starts from the checked row.
    UINT track(HMENU menu,const RECT &anchor,bool pick=false) {
        if (!open(menu,anchor,pick)) return 0;
        SetWindowSubclass(owner,watch,1,reinterpret_cast<DWORD_PTR>(this));
        SetCapture(levels[0].wnd);
        MSG msg{};
        bool late=false;
        while (!done) {
            const BOOL got=GetMessageW(&msg,nullptr,0,0);
            if (got<=0) {
                if (!got) PostQuitMessage(static_cast<int>(msg.wParam));
                break;
            }
            if ((late=done)) break;
            size_t n=0;
            int row=-1;
            if (msg.message==WM_KEYDOWN || msg.message==WM_SYSKEYDOWN) {
                if (key(msg.wParam)) TranslateMessage(&msg);
            } else if (msg.message==WM_CHAR) typed(static_cast<wchar_t>(msg.wParam));
            else if (msg.message==WM_TIMER && msg.hwnd==levels[0].wnd) settle();
            else if (msg.message==WM_MOUSEMOVE) hover(msg.pt);
            else if (msg.message==WM_LBUTTONDOWN || msg.message==WM_RBUTTONDOWN) {
                if (!hit(msg.pt,n,row)) done=true;
            } else if (msg.message==WM_LBUTTONUP || msg.message==WM_RBUTTONUP) {
                if (hit(msg.pt,n,row) && row>=0) {
                    light(n,row);
                    activate(n,false);
                }
            } else if ((msg.message<WM_KEYFIRST || msg.message>WM_KEYLAST) &&
                       (msg.message<WM_MOUSEFIRST || msg.message>WM_MOUSELAST)) DispatchMessageW(&msg);
        }
        RemoveWindowSubclass(owner,watch,1);
        done=true;
        if (GetCapture()==levels[0].wnd) ReleaseCapture();
        trim(0);
        // Closed while waiting, so this message was never the menu's to drop.
        if (late) DispatchMessageW(&msg);
        return chosen;
    }
};

// The same commands as the system's own menu for an edit control.
inline void editMenu(HWND edit,LPARAM at,bool dark,UINT dpi) {
    enum { Undo=1,Cut,Copy,Paste,Everything };
    HMENU menu=CreatePopupMenu();
    if (!menu) return;
    DWORD start=0,end=0;
    SendMessageW(edit,EM_GETSEL,reinterpret_cast<WPARAM>(&start),reinterpret_cast<LPARAM>(&end));
    const bool fixed=(GetWindowLongW(edit,GWL_STYLE)&ES_READONLY)!=0;
    auto add=[&](UINT id,bool on,const wchar_t *text) {
        AppendMenuW(menu,MF_STRING|(on?0:MF_GRAYED),id,text);
    };
    add(Undo,!fixed && SendMessageW(edit,EM_CANUNDO,0,0),L"Hoàn tác\tCtrl+Z");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    add(Cut,!fixed && start!=end,L"Cắt\tCtrl+X");
    add(Copy,start!=end,L"Sao chép\tCtrl+C");
    add(Paste,!fixed && IsClipboardFormatAvailable(CF_UNICODETEXT),L"Dán\tCtrl+V");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    add(Everything,GetWindowTextLengthW(edit)>0,L"Chọn tất cả\tCtrl+A");
    SetFocus(edit);
    RECT anchor{};
    if (at==-1) GetWindowRect(edit,&anchor); // opened from the keyboard
    else anchor={static_cast<short>(LOWORD(at)),static_cast<short>(HIWORD(at)),
                 static_cast<short>(LOWORD(at)),static_cast<short>(HIWORD(at))};
    const UINT id=Menu(GetAncestor(edit,GA_ROOT),dark,dpi).track(menu,anchor);
    DestroyMenu(menu);
    if (id==Undo) SendMessageW(edit,WM_UNDO,0,0);
    if (id==Cut) SendMessageW(edit,WM_CUT,0,0);
    if (id==Copy) SendMessageW(edit,WM_COPY,0,0);
    if (id==Paste) SendMessageW(edit,WM_PASTE,0,0);
    if (id==Everything) SendMessageW(edit,EM_SETSEL,0,-1);
}
}
