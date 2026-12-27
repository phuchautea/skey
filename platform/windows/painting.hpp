#pragma once
#include <windows.h>
#include <dwmapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <initializer_list>

namespace ui {
using namespace Gdiplus;
inline bool ensureGdiPlus() {
    struct Session {
        ULONG_PTR token=0;
        Session() {
            GdiplusStartupInput input;
            if (GdiplusStartup(&token,&input,nullptr)!=Ok) token=0;
        }
        ~Session() { if (token) GdiplusShutdown(token); }
    };
    static Session session;
    return session.token!=0;
}

using Ink = unsigned;
inline Color color(Ink rgb, BYTE alpha = 255) {
    return Color((static_cast<ARGB>(alpha) << 24) | rgb);
}

struct Palette {
    Ink paper, card, ink, muted, line, group, selected, blue, action;
};
constexpr Palette day{0xf3f5f9,0xffffff,0x19202b,0x566273,0xdde2ea,
                      0xedf0f5,0xffffff,0x075fb5,0x096bc5};
constexpr Palette night{0x1b1d21,0x272a30,0xf5f6fa,0xb7bfcd,0x393d45,
                        0x1c1f25,0x3b414c,0x86c5ff,0x86c5ff};

inline COLORREF rgb(Ink c) { return RGB((c>>16)&255,(c>>8)&255,c&255); }

inline bool systemDark() {
    DWORD light=1,size=sizeof(light);
    return RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&size)==ERROR_SUCCESS && !light;
}

inline void themeFrame(HWND window,bool dark) {
    const BOOL darkBar=dark;
    const DWORD roundedCorners=2;
    DwmSetWindowAttribute(window,20,&darkBar,sizeof(darkBar));
    DwmSetWindowAttribute(window,33,&roundedCorners,sizeof(roundedCorners));
}

inline void rounded(GraphicsPath &path,REAL x,REAL y,REAL w,REAL h,REAL r) {
    const REAL d=2*r;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x+w-d, y, d, d, 270, 90);
    path.AddArc(x+w-d, y+h-d, d, d, 0, 90);
    path.AddArc(x, y+h-d, d, d, 90, 90);
    path.CloseFigure();
}

enum class Glyph { Type, Cross, Back, More, Flash, Apps, Write };
constexpr DWORD slideDuration=140;
struct Paint {
    Graphics g;
    const REAL pixel;
    explicit Paint(HDC dc, float zoom) : g(dc), pixel(1.f/zoom) {
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.SetPageUnit(UnitPixel);
        g.ScaleTransform(zoom, zoom);
    }
    void divider(int x,int y,int w,Ink ink) {
        SolidBrush b(color(ink));
        g.FillRectangle(&b,REAL(x),REAL(y),REAL(w),pixel);
    }
    void box(int x,int y,int w,int h,int r,Ink ink,Ink border=0) {
        // Keep a one-device-pixel stroke entirely inside the bounds.
        const REAL inset=border?pixel/2:0.f;
        GraphicsPath path;
        rounded(path,REAL(x)+inset,REAL(y)+inset,REAL(w)-2*inset,REAL(h)-2*inset,REAL(r)-inset);
        SolidBrush b(color(ink));
        g.FillPath(&b,&path);
        if (border) {
            Pen pen(color(border),pixel);
            g.DrawPath(&pen,&path);
        }
    }
    void focus(int w,int h,Ink ink) {
        GraphicsPath path;
        rounded(path,2,2,REAL(w-4),REAL(h-4),7);
        Pen pen(color(ink),1.5f);
        g.DrawPath(&pen,&path);
    }
    void dot(int x,int y,int d,Ink ink) {
        SolidBrush b(color(ink));
        g.FillEllipse(&b,x,y,d,d);
    }
    void line(int x,int y,int x2,int y2,Ink ink,float width=1) {
        Pen p(color(ink),width);
        g.DrawLine(&p,x,y,x2,y2);
    }
    void symbol(wchar_t code,int cx,int cy,int size,Ink ink) {
        Font font(L"Segoe MDL2 Assets",REAL(size),FontStyleRegular,UnitPixel);
        StringFormat fmt;
        fmt.SetAlignment(StringAlignmentCenter);
        fmt.SetLineAlignment(StringAlignmentCenter);
        SolidBrush b(color(ink));
        g.DrawString(&code,1,&font,PointF(REAL(cx),REAL(cy)),&fmt,&b);
    }
    void text(const wchar_t *s,int x,int y,int w,int h,int size,Ink ink,
              bool heavy=false,StringAlignment align=StringAlignmentNear) {
        FontFamily normal(L"Segoe UI");
        FontFamily strong(L"Segoe UI Semibold");
        const FontFamily *family = normal.IsAvailable() ? &normal : FontFamily::GenericSansSerif();
        int style = FontStyleRegular;
        if (heavy) {
            if (strong.IsAvailable()) family = &strong;
            else style = FontStyleBold;
        }
        Font font(family, static_cast<REAL>(size), style, UnitPixel);
        StringFormat fmt;
        fmt.SetAlignment(align);
        fmt.SetLineAlignment(StringAlignmentCenter);
        fmt.SetFormatFlags(StringFormatFlagsNoWrap);
        fmt.SetTrimming(StringTrimmingEllipsisCharacter);
        SolidBrush b(color(ink));
        RectF rect(static_cast<REAL>(x),static_cast<REAL>(y),static_cast<REAL>(w),static_cast<REAL>(h));
        g.DrawString(s,-1,&font,rect,&fmt,&b);
    }
    void toggle(int x,int y,const Palette &p,bool dark,bool on,bool hot,DWORD elapsed) {
        box(x,y,44,24,12,on?p.action:hot?p.group:p.card,on?0:p.muted);
        const int radius=hot?9:8;
        const float t=elapsed>=slideDuration?0.f:1.f-float(elapsed)/float(slideDuration);
        const int remaining=int(20*t*t*(3-2*t)+0.5f);
        const int thumb=x+(on?32-remaining:12+remaining);
        dot(thumb-radius,y+12-radius,2*radius,on?(dark?p.paper:p.card):p.muted);
    }
    void icon(Glyph id,int x,int y,Ink ink) {
        auto saved = g.Save();
        g.TranslateTransform(static_cast<REAL>(x),static_cast<REAL>(y));
        Pen p(color(ink),1.7f);
        p.SetLineJoin(LineJoinRound);
        p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        auto stroke = [&](std::initializer_list<Point> pts) {
            g.DrawLines(&p,pts.begin(),static_cast<INT>(pts.size()));
        };
        auto rect = [&](int a,int b,int w,int h) {
            GraphicsPath path;
            rounded(path,REAL(a),REAL(b),REAL(w),REAL(h),2);
            g.DrawPath(&p,&path);
        };
        switch (id) {
        case Glyph::Type:
            rect(2,4,20,16);
            for (int xx=6;xx<=18;xx+=4) for (int yy=8;yy<=12;yy+=4) dot(xx-1,yy-1,2,ink);
            stroke({{8,16},{16,16}}); break;
        case Glyph::Cross:
            stroke({{7,7},{17,17}}); stroke({{7,17},{17,7}}); break;
        case Glyph::Flash:
            stroke({{14,2},{4,14},{11,14},{10,22},{20,10},{13,10},{14,2}}); break;
        case Glyph::Apps:
            for (int xx : {3,14}) for (int yy : {3,14}) rect(xx,yy,7,7);
            break;
        case Glyph::Write:
            stroke({{4,20},{5,15},{17,3},{21,7},{9,19},{4,20}});
            stroke({{14,6},{18,10}}); stroke({{14,20},{21,20}}); break;
        case Glyph::Back:
            stroke({{15,5},{8,12},{15,19}}); break;
        case Glyph::More:
            for (int x1 : {4,11,18}) dot(x1,11,3,ink);
            break;
        }
        g.Restore(saved);
    }
};

// Clear the full physical bitmap, independent of DIP rounding and clipping.
// End the Graphics lifetime before handing the pixels back to GDI.
template<class Draw>
void buffered(HDC dc,const RECT &area,float zoom,Ink background,Draw draw) {
    const int w=area.right-area.left,h=area.bottom-area.top;
    if (w<=0 || h<=0 || !ensureGdiPlus()) return;
    HDC buffer=CreateCompatibleDC(dc);
    HBITMAP bitmap=CreateCompatibleBitmap(dc,w,h);
    HGDIOBJ old=SelectObject(buffer,bitmap);
    if (old) {
        {
            Paint c(buffer,zoom);
            c.g.Clear(color(background));
            draw(c);
        }
        BitBlt(dc,area.left,area.top,w,h,buffer,0,0,SRCCOPY);
        SelectObject(buffer,old);
    }
    DeleteObject(bitmap);
    DeleteDC(buffer);
}
}
