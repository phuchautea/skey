#pragma once
#include "painting.hpp"
#include <commctrl.h>
#include <string>
#include <vector>

namespace ui {
// Tracks an HMENU like TrackPopupMenuEx, but draws it with the app's palette.
// The panel never takes activation, so the owner keeps focus and its caret.
class Menu {
    struct Row {
        UINT id=0;
        std::wstring text,hint;
        bool line=false,off=false,checked=false;
        int y=0;
        int height() const { return line?9:34; }
        bool open() const { return !line && !off; }
    };
    static constexpr wchar_t className[]=L"SKey.Menu";
    static constexpr int inset=6;
    HWND owner,wnd=nullptr;
    bool dark;
    UINT dpi;
    Palette p{};
    std::vector<Row> rows;
    int w=0,h=0,hot=-1,tail=12; // room right of the hints
    UINT chosen=0;
    bool done=false,visible=true;

    int px(int n) const { return MulDiv(n,static_cast<int>(dpi),96); }

    void read(HMENU menu) {
        int y=inset;
        // Text metrics only need a graphics context, not the window.
        Bitmap scratch(1,1,PixelFormat32bppPARGB);
        Paint c(scratch,1);
        for (int i=0;i<GetMenuItemCount(menu);++i) {
            wchar_t text[256]{};
            MENUITEMINFOW info{};
            info.cbSize=sizeof(info);
            info.fMask=MIIM_FTYPE|MIIM_STATE|MIIM_ID|MIIM_STRING;
            info.dwTypeData=text;
            info.cch=256;
            if (!GetMenuItemInfoW(menu,static_cast<UINT>(i),TRUE,&info)) continue;
            Row row;
            row.id=info.wID;
            row.text=text;
            const auto tab=row.text.find(L'\t');
            if (tab!=std::wstring::npos) {
                row.hint=row.text.substr(tab+1);
                row.text.resize(tab);
            }
            row.line=(info.fType&MFT_SEPARATOR)!=0;
            row.off=(info.fState&MFS_DISABLED)!=0;
            row.checked=(info.fState&MFS_CHECKED)!=0;
            row.y=y;
            y+=row.height();
            if (row.checked) tail=34;
            int wide=c.measure(row.text.c_str(),14).cx+68;
            if (!row.hint.empty()) wide+=c.measure(row.hint.c_str(),13).cx;
            w=std::max(w,wide);
            rows.push_back(std::move(row));
        }
        w+=tail-12;
        h=y+inset;
    }
    void light(int row) {
        if (hot==row) return;
        hot=row;
        InvalidateRect(wnd,nullptr,FALSE);
        if (row<0) return;
        // Assistive technology reads the focused row from the window name.
        const auto &item=rows[static_cast<size_t>(row)];
        SetWindowTextW(wnd,(item.text+(item.checked?L", đã chọn":L"")).c_str());
        NotifyWinEvent(EVENT_OBJECT_FOCUS,wnd,OBJID_CLIENT,CHILDID_SELF);
    }
    void step(int way) {
        const int count=static_cast<int>(rows.size());
        int row=hot;
        if (row<0 && way<0) row=0;
        for (int i=0;i<count;++i) {
            row=(row+count+way)%count;
            if (rows[static_cast<size_t>(row)].open()) { light(row); return; }
        }
    }
    void activate() {
        if (hot<0 || !rows[static_cast<size_t>(hot)].open()) return;
        chosen=rows[static_cast<size_t>(hot)].id;
        done=true;
    }
    // Whether the point is on the panel, and the open row below it if any.
    bool hit(POINT at,int &row) const {
        RECT r{};
        GetWindowRect(wnd,&r);
        row=-1;
        if (!PtInRect(&r,at)) return false;
        for (size_t i=0;i<rows.size();++i)
            if (rows[i].open() && at.y-r.top>=px(rows[i].y) && at.y-r.top<px(rows[i].y+rows[i].height()))
                row=static_cast<int>(i);
        return true;
    }
    void typed(wchar_t letter) {
        auto same=[&](const Row &row) {
            return row.open() && !row.text.empty() && CharLowerW(reinterpret_cast<LPWSTR>(static_cast<ULONG_PTR>(row.text[0])))==
                                                      CharLowerW(reinterpret_cast<LPWSTR>(static_cast<ULONG_PTR>(letter)));
        };
        const int count=static_cast<int>(rows.size());
        int found=-1,matches=0;
        for (int i=1;i<=count;++i) {
            const int row=(hot+i+count)%count;
            if (!same(rows[static_cast<size_t>(row)])) continue;
            if (!matches++) found=row;
        }
        if (found<0) return;
        light(found);
        if (matches==1) activate();
    }
    // Closed from outside. track may be waiting, or dispatching a message that
    // opened a dialog, so take the panel off the screen without it.
    void close() {
        if (done) return;
        done=true;
        if (GetCapture()==wnd) ReleaseCapture();
        ShowWindow(wnd,SW_HIDE);
        PostThreadMessageW(GetCurrentThreadId(),WM_NULL,0,0);
    }
    void paint(Paint &c) const {
        c.canvas(w,h,p,0);
        for (size_t i=0;i<rows.size();++i) {
            const auto &row=rows[i];
            if (row.line) { c.divider(inset+8,row.y+4,w-2*inset-16,p.line); continue; }
            if (static_cast<int>(i)==hot) c.box(inset,row.y,w-2*inset,34,8,p.hover);
            const Ink ink=row.off?p.muted:p.ink;
            c.text(row.text.c_str(),inset+12,row.y,w-inset-44,34,14,ink);
            c.text(row.hint.c_str(),inset+12,row.y,w-2*inset-12-tail,34,13,p.muted,false,StringAlignmentFar);
            if (row.checked) c.symbol(Glyph::Check,w-inset-18,row.y+17,13,ink);
        }
    }
    static LRESULT CALLBACK proc(HWND wnd,UINT msg,WPARAM w,LPARAM l) {
        auto *menu=reinterpret_cast<Menu *>(GetWindowLongPtrW(wnd,GWLP_USERDATA));
        if (msg==WM_NCCREATE) {
            menu=static_cast<Menu *>(reinterpret_cast<CREATESTRUCTW *>(l)->lpCreateParams);
            menu->wnd=wnd;
            SetWindowLongPtrW(wnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(menu));
        }
        switch (msg) {
        case WM_NCCALCSIZE: return 0;
        case WM_NCACTIVATE: return DefWindowProcW(wnd,msg,TRUE,l); // keep the live material
        case WM_WINDOWPOSCHANGED: revealed(wnd,l); break;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_ERASEBKGND: return 1;
        case WM_CAPTURECHANGED: menu->close(); return 0;
        case WM_PRINTCLIENT: case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC dc=msg==WM_PAINT?BeginPaint(wnd,&ps):reinterpret_cast<HDC>(w);
            RECT area{};
            GetClientRect(wnd,&area);
            buffered(dc,area,float(menu->dpi)/96.f,[&](Paint &c) { menu->paint(c); });
            if (msg==WM_PAINT) EndPaint(wnd,&ps);
            return 0;
        }
        default: break;
        }
        return DefWindowProcW(wnd,msg,w,l);
    }
    // The owner losing activation is the only sign of a click in another app.
    static LRESULT CALLBACK watch(HWND wnd,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data) {
        if ((msg==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE) || msg==WM_CANCELMODE ||
            msg==WM_DPICHANGED || msg==WM_DESTROY) reinterpret_cast<Menu *>(data)->close();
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
    ~Menu() {
        done=true;
        DestroyWindow(wnd);
    }

    // Below the anchor and aligned to its right edge, or above it when the
    // monitor runs out of room. An empty anchor is a click point.
    bool open(HMENU menu,const RECT &anchor,bool pick=false) {
        if (!ensureGdiPlus()) return false;
        read(menu);
        if (rows.empty()) return false;
        w=std::max(w,MulDiv(static_cast<int>(anchor.right-anchor.left),96,static_cast<int>(dpi)));
        MONITORINFO monitor{};
        monitor.cbSize=sizeof(monitor);
        GetMonitorInfoW(MonitorFromRect(&anchor,MONITOR_DEFAULTTONEAREST),&monitor);
        const RECT &work=monitor.rcWork;
        const int gap=px(4),wide=px(w),tall=px(h);
        int x=anchor.left==anchor.right?anchor.left:anchor.right-wide;
        int y=anchor.bottom+gap;
        if (y+tall>work.bottom) y=anchor.top-gap-tall;
        x=std::max<int>(work.left,std::min<int>(x,work.right-wide));
        y=std::max<int>(work.top,std::min<int>(y,work.bottom-tall));
        if (!CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE,className,L"",
                WS_POPUP|WS_CAPTION,x,y,wide,tall,owner,nullptr,GetModuleHandleW(nullptr),this)) return false;
        const BOOL still=TRUE;
        DwmSetWindowAttribute(wnd,3,&still,sizeof(still)); // no window transition
        p=dress(wnd,dark);
        if (visible) ShowWindow(wnd,SW_SHOWNOACTIVATE);
        if (pick) for (size_t i=0;i<rows.size();++i) if (rows[i].checked) light(static_cast<int>(i));
        return true;
    }
    // Returns false once the menu has closed.
    bool key(WPARAM vk) {
        switch (vk) {
        case VK_DOWN: step(1); break;
        case VK_UP: step(-1); break;
        case VK_HOME: light(-1); step(1); break;
        case VK_END: light(0); step(-1); break;
        case VK_RETURN: case VK_SPACE: activate(); break;
        case VK_ESCAPE: case VK_MENU: case VK_F10: case VK_TAB: done=true; break;
        default: break;
        }
        return !done;
    }
    UINT result() const { return chosen; }
    HWND window() const { return wnd; }
    // Run until a command is chosen. pick starts from the checked row.
    UINT track(HMENU menu,const RECT &anchor,bool pick=false) {
        if (!open(menu,anchor,pick)) return 0;
        SetWindowSubclass(owner,watch,1,reinterpret_cast<DWORD_PTR>(this));
        SetCapture(wnd);
        MSG msg{};
        bool late=false;
        while (!done) {
            const BOOL got=GetMessageW(&msg,nullptr,0,0);
            if (got<=0) {
                if (!got) PostQuitMessage(static_cast<int>(msg.wParam));
                break;
            }
            if ((late=done)) break;
            int row=-1;
            if (msg.message==WM_KEYDOWN || msg.message==WM_SYSKEYDOWN) {
                if (key(msg.wParam)) TranslateMessage(&msg);
            } else if (msg.message==WM_CHAR) typed(static_cast<wchar_t>(msg.wParam));
            else if (msg.message==WM_MOUSEMOVE) {
                hit(msg.pt,row);
                light(row);
            } else if (msg.message==WM_LBUTTONDOWN || msg.message==WM_RBUTTONDOWN) {
                if (!hit(msg.pt,row)) done=true;
            } else if (msg.message==WM_LBUTTONUP || msg.message==WM_RBUTTONUP) {
                if (hit(msg.pt,row) && row>=0) {
                    light(row);
                    activate();
                }
            } else if ((msg.message<WM_KEYFIRST || msg.message>WM_KEYLAST) &&
                       (msg.message<WM_MOUSEFIRST || msg.message>WM_MOUSELAST)) DispatchMessageW(&msg);
        }
        RemoveWindowSubclass(owner,watch,1);
        done=true;
        if (GetCapture()==wnd) ReleaseCapture();
        DestroyWindow(wnd);
        wnd=nullptr;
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
