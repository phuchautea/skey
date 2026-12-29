#pragma once
#include <windows.h>
#include <dwmapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <iterator>
#include <string>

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

// Straight-alpha 0xAARRGGBB. Every layer blends with the material below it.
using Ink = ARGB;

struct Palette {
    Ink panel,frame;           // canvas and the clearer glass around it
    Ink solidPanel,solidFrame; // the same two without a system material
    Ink rim;                   // light running along the window's edge
    Ink ink,muted,line;
    Ink card,hover,well;       // resting group, lit row, recessed track
    Ink raised,lit,shade;      // control above a group, its top edge and its shadow
    Ink solid,onSolid;         // strongest element and what sits on it
    Ink idle,knob;             // a switch that is off
    Ink amber,danger;
    Ink field,outline,picked;  // opaque for native edits, its edge, a chosen row
    REAL corner=0;             // radius DWM cuts from the window
};
constexpr Palette night{0x700b0d11,0x4a0b0d11,0xff1b1c1f,0xff2a2c30,0x99ffffff,0xf5ffffff,0x9effffff,0x17ffffff,
                        0x12ffffff,0x1affffff,0x4d000000,
                        0x2effffff,0x4dffffff,0x40000000,
                        0xfff4f4f5,0xff17181b,0x33ffffff,0xe0ffffff,
                        0xffffb545,0xffff8a7d,0xff141518,0x00ffffff,0x2effffff};
// White needs a denser veil than black: a thin one lets the desktop muddy it.
constexpr Palette day{0xc8f6f7f9,0xacf0f2f6,0xfff5f6f8,0xffe7e9ed,0xf2ffffff,0xf0141518,0xa3141518,0x14000000,
                      0xd9ffffff,0x0f000000,0x12000000,
                      0xffffffff,0x1e000000,0x26000000,
                      0xff1d1e22,0xffffffff,0x2b000000,0xffffffff,
                      0xffa85400,0xffb42318,0xffffffff,0x24000000,0x12000000};

constexpr Ink faint(Ink ink,unsigned alpha) { return (ink&0xffffff)|alpha<<24; }

// GDI has no alpha: resolve an ink against the opaque colour below it.
inline COLORREF flat(Ink ink,Ink below) {
    const unsigned a=ink>>24;
    auto mix=[&](int shift) {
        return (((ink>>shift)&255)*a+((below>>shift)&255)*(255-a)+127)/255;
    };
    return RGB(mix(16),mix(8),mix(0));
}

inline bool personalized(const wchar_t *name) {
    DWORD value=1,size=sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        name,RRF_RT_REG_DWORD,nullptr,&value,&size)!=ERROR_SUCCESS || value;
}
inline bool systemDark() { return !personalized(L"AppsUseLightTheme"); }

inline bool translucent() {
    HIGHCONTRASTW contrast{};
    contrast.cbSize=sizeof(contrast);
    SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(contrast),&contrast,0);
    return personalized(L"EnableTransparency") && !(contrast.dwFlags&HCF_HIGHCONTRASTON);
}

// File pickers and the title bar's system menu are drawn by Windows, which
// keeps them light for a process that has not opted in. The opt-in exists
// since Windows 10 1903 and is only exported by ordinal.
inline void systemTheme(bool dark) {
    OSVERSIONINFOEXW version{};
    version.dwOSVersionInfoSize=sizeof(version);
    version.dwBuildNumber=18362;
    if (!VerifyVersionInfoW(&version,VER_BUILDNUMBER,VerSetConditionMask(0,VER_BUILDNUMBER,VER_GREATER_EQUAL)))
        return;
    const HMODULE module=GetModuleHandleW(L"uxtheme.dll");
    if (!module) return;
    using SetPreferredAppMode=int (WINAPI *)(int);
    using FlushMenuThemes=void (WINAPI *)();
    const auto prefer=reinterpret_cast<SetPreferredAppMode>(reinterpret_cast<void *>(
        GetProcAddress(module,MAKEINTRESOURCEA(135))));
    const auto flush=reinterpret_cast<FlushMenuThemes>(reinterpret_cast<void *>(
        GetProcAddress(module,MAKEINTRESOURCEA(136))));
    if (prefer) prefer(dark?2:3); // ForceDark, ForceLight
    if (flush) flush();
}

// Give a window the live acrylic of Windows 11 22H2, or an opaque canvas
// where the system has none. DWM only blurs behind windows with WS_CAPTION.
inline Palette dress(HWND window,bool dark,bool glass=translucent()) {
    const BOOL darkBar=dark;
    const DWORD roundedCorners=2,backdrop=glass?3:1; // DWMSBT_TRANSIENTWINDOW
    DwmSetWindowAttribute(window,20,&darkBar,sizeof(darkBar));
    const bool rounds=SUCCEEDED(DwmSetWindowAttribute(window,33,&roundedCorners,sizeof(roundedCorners)));
    if (rounds) { // paint the rim instead of the flat system border
        const COLORREF none=0xfffffffe;
        DwmSetWindowAttribute(window,34,&none,sizeof(none));
    }
    glass=SUCCEEDED(DwmSetWindowAttribute(window,38,&backdrop,sizeof(backdrop))) && glass;
    // An empty blur region makes DWM honour client alpha. Extending the frame
    // would do so too, but brings back the system caption buttons.
    DWM_BLURBEHIND alpha{DWM_BB_ENABLE|DWM_BB_BLURREGION,glass,CreateRectRgn(0,0,-1,-1),FALSE};
    DwmEnableBlurBehindWindow(window,&alpha);
    DeleteObject(alpha.hRgnBlur);
    Palette p=dark?night:day;
    if (!glass) {
        p.panel=p.solidPanel;
        p.frame=p.solidFrame;
    }
    if (rounds) p.corner=8;
    return p;
}

// The scale at which a design still fits the area, at most dpi.
inline UINT fitted(UINT dpi,const RECT &area,int w,int h) {
    while (dpi>48 && (MulDiv(w,static_cast<int>(dpi),96)>area.right-area.left ||
                      MulDiv(h,static_cast<int>(dpi),96)>area.bottom-area.top)) --dpi;
    return dpi;
}

inline void rounded(GraphicsPath &path,REAL x,REAL y,REAL w,REAL h,REAL r) {
    const REAL d=2*r;
    if (r<=0) {
        path.AddRectangle(RectF(x,y,w,h));
        return;
    }
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x+w-d, y, d, d, 270, 90);
    path.AddArc(x+w-d, y+h-d, d, d, 0, 90);
    path.AddArc(x, y+h-d, d, d, 90, 90);
    path.CloseFigure();
}

// Code points shared by Segoe Fluent Icons and Segoe MDL2 Assets.
enum Glyph : wchar_t {
    Keys=0xe765, Flash=0xe945, Apps=0xe8a9, Write=0xe70f, Chord=0xeda7, Info=0xe946, Close=0xe8bb,
    Minus=0xe921, Up=0xe70e, Down=0xe70d, Next=0xe76c, Check=0xe73e,
    Sun=0xe706, Moon=0xe708, Gear=0xe713, Shield=0xea18, Power=0xe7e8, Play=0xe768, Sync=0xe72c, Alert=0xe7ba
};
constexpr DWORD slideDuration=140;

struct Paint {
    Graphics g;
    const REAL zoom,pixel;
    explicit Paint(Image &target,float scale) : g(&target), zoom(scale), pixel(1.f/scale) {
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        // ClearType needs an opaque destination.
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.SetPageUnit(UnitPixel);
        origin(0,0);
    }
    // Place the design grid at a device pixel, so a child can paint the
    // exact pixels its parent has underneath.
    void origin(int x,int y) {
        g.ResetTransform();
        g.TranslateTransform(REAL(x),REAL(y));
        g.ScaleTransform(zoom,zoom);
    }
    // A darker panel set into clearer glass, with light along the outer edge.
    // Small popups have no room for the band and stay one piece. A sidebar
    // sits on the clearer glass to the left of the panel.
    void canvas(int w,int h,const Palette &p,int band=6,int side=6) {
        SolidBrush glass{Color(p.frame)};
        g.FillRectangle(&glass,-1,-1,w+2,h+2);
        if (band) {
            box(side,band,w-side-band,h-2*band,10,p.panel);
            edge(side,band,w-side-band,h-2*band,10,0x2effffff);
        } else {
            SolidBrush panel{Color(p.panel)};
            g.FillRectangle(&panel,-1,-1,w+2,h+2);
        }
        // Brightest where light enters, faint along the sides, back at the far
        // corner: a crisp line, then a wider glow for the thickness of the glass.
        auto run=[&](REAL width,unsigned strength) {
            auto fade=[&](unsigned percent) {
                return Color((p.rim>>24)*percent*strength/10000<<24|(p.rim&0xffffff));
            };
            const Color colors[]={fade(100),fade(34),fade(16),fade(22),fade(62)};
            const REAL stops[]={0,.28f,.55f,.8f,1};
            LinearGradientBrush light(PointF(-1,-1),PointF(REAL(w+1),REAL(h+1)),colors[0],colors[4]);
            light.SetInterpolationColors(colors,stops,5);
            GraphicsPath path;
            rounded(path,width/2,width/2,w-width,h-width,std::max(0.f,p.corner-width/2));
            Pen pen(&light,width);
            g.DrawPath(&pen,&path);
        };
        run(3,22);
        run(pixel,100);
    }
    void divider(int x,int y,int w,Ink ink) {
        SolidBrush b{Color(ink)};
        g.FillRectangle(&b,REAL(x),REAL(y),REAL(w),pixel);
    }
    void box(int x,int y,int w,int h,int r,Ink ink) {
        GraphicsPath path;
        rounded(path,REAL(x),REAL(y),REAL(w),REAL(h),REAL(r));
        SolidBrush b{Color(ink)};
        g.FillPath(&b,&path);
    }
    // A control that catches light on its top edge and casts a short shadow.
    void raised(int x,int y,int w,int h,int r,const Palette &p,Ink fill) {
        GraphicsPath path;
        rounded(path,REAL(x),REAL(y),REAL(w),REAL(h),REAL(r));
        // Keep the shadow outside: a translucent face would show it through.
        const auto saved=g.Save();
        g.SetClip(&path,CombineModeExclude);
        for (REAL spread:{0.f,.8f,1.6f}) {
            GraphicsPath cast;
            rounded(cast,x-spread,y+1-spread/2,w+2*spread,h+1.5f*spread,r+spread);
            SolidBrush b{Color((p.shade>>24)*2/5<<24|(p.shade&0xffffff))};
            g.FillPath(&b,&cast);
        }
        g.Restore(saved);
        const Ink low=((fill>>24)*3/4<<24)|(fill&0xffffff);
        const PointF top(0,REAL(y)-1),bottom(0,REAL(y+h)+1);
        LinearGradientBrush face(top,bottom,Color(fill),Color((fill>>24)==255?fill:low));
        g.FillPath(&face,&path);
        edge(x,y,w,h,REAL(r),fill==p.solid?0x40ffffff:p.lit);
    }
    void push(int w,int h,const wchar_t *label,const Palette &p,bool hot,bool enabled=true,
              bool primary=false,bool danger=false) {
        if (!enabled) box(0,1,w,h-3,9,p.card);
        else raised(1,1,w-2,h-4,9,p,primary?p.solid:p.raised);
        if (hot && enabled) box(1,1,w-2,h-4,9,primary?0x1e808080:p.hover);
        text(label,0,0,w,h-2,14,!enabled?p.muted:primary?p.onSolid:danger && hot?p.danger:p.ink,
             primary && enabled,StringAlignmentCenter);
    }
    // One choice of a shared track. Each draws the whole track around itself.
    void segment(int index,int count,int w,int h,const wchar_t *label,const Palette &p,bool on,bool hot) {
        box(-index*w,0,count*w,h,11,p.well);
        if (on) raised(3,3,w-6,h-6,8,p,p.raised);
        text(label,0,0,w,h-1,14,on || hot?p.ink:p.muted,on,StringAlignmentCenter);
    }
    void focus(int x,int y,int w,int h,int r,Ink ink) {
        GraphicsPath path;
        rounded(path,x+.75f,y+.75f,w-1.5f,h-1.5f,r-.75f);
        Pen pen(Color(ink),1.5f);
        g.DrawPath(&pen,&path);
    }
    // The well behind a native edit or list, lit while it has the focus.
    void field(int x,int y,int w,int h,int r,const Palette &p,bool active) {
        box(x,y,w,h,r,p.field);
        if (active) { focus(x,y,w,h,r,p.muted); return; }
        GraphicsPath path;
        rounded(path,x+pixel/2,y+pixel/2,w-pixel,h-pixel,r-pixel/2);
        Pen pen(Color(p.outline),pixel);
        g.DrawPath(&pen,&path);
    }
    void dot(REAL x,REAL y,REAL r,Ink ink) {
        SolidBrush b{Color(ink)};
        g.FillEllipse(&b,x-r,y-r,2*r,2*r);
    }
    void symbol(Glyph glyph,int cx,int cy,int size,Ink ink) {
        FontFamily fluent(L"Segoe Fluent Icons"),classic(L"Segoe MDL2 Assets");
        Font font(fluent.IsAvailable()?&fluent:&classic,REAL(size),FontStyleRegular,UnitPixel);
        StringFormat fmt(StringFormat::GenericTypographic());
        fmt.SetAlignment(StringAlignmentCenter);
        fmt.SetLineAlignment(StringAlignmentCenter);
        SolidBrush b{Color(ink)};
        const wchar_t code=glyph;
        g.SetTextRenderingHint(TextRenderingHintAntiAlias);
        g.DrawString(&code,1,&font,PointF(REAL(cx),REAL(cy)),&fmt,&b);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    }
    template<class Use>
    static void typeface(int size,bool heavy,Use use) {
        const wchar_t *modern=size<17?(heavy?L"Segoe UI Variable Text Semibold":L"Segoe UI Variable Text"):
                                      (heavy?L"Segoe UI Variable Display Semib":L"Segoe UI Variable Display");
        FontFamily variable(modern),classic(heavy?L"Segoe UI Semibold":L"Segoe UI");
        const FontFamily *family=variable.IsAvailable()?&variable:classic.IsAvailable()?&classic:
                                 FontFamily::GenericSansSerif();
        Font font(family,REAL(size),FontStyleRegular,UnitPixel);
        use(font);
    }
    void text(const wchar_t *s,int x,int y,int w,int h,int size,Ink ink,bool heavy=false,
              StringAlignment align=StringAlignmentNear,bool wrap=false) {
        typeface(size,heavy,[&](Font &font) {
            StringFormat fmt(StringFormat::GenericTypographic());
            fmt.SetAlignment(align);
            fmt.SetLineAlignment(StringAlignmentCenter);
            fmt.SetFormatFlags(wrap?0:StringFormatFlagsNoWrap);
            fmt.SetTrimming(StringTrimmingEllipsisCharacter);
            SolidBrush b{Color(ink)};
            g.DrawString(s,-1,&font,RectF(REAL(x),REAL(y),REAL(w),REAL(h)),&fmt,&b);
        });
    }
    // Size in design units, rounded up. A zero width measures a single line.
    SIZE measure(const wchar_t *s,int size,bool heavy=false,int wrap=0) {
        RectF box;
        typeface(size,heavy,[&](Font &font) {
            StringFormat fmt(StringFormat::GenericTypographic());
            fmt.SetFormatFlags(wrap?0:StringFormatFlagsNoWrap);
            g.MeasureString(s,-1,&font,RectF(0,0,wrap?REAL(wrap):4096.f,4096.f),&fmt,&box);
        });
        return {static_cast<LONG>(box.Width+1),static_cast<LONG>(box.Height+1)};
    }
    void toggle(int x,int y,const Palette &p,bool on,bool hot,DWORD elapsed=slideDuration) {
        box(x,y,40,22,11,on?p.solid:p.idle);
        if (hot && !on) box(x,y,40,22,11,p.hover);
        const float t=elapsed>=slideDuration?0.f:1.f-float(elapsed)/float(slideDuration);
        const float remaining=18*t*t*(3-2*t);
        dot(on?x+29-remaining:x+11+remaining,REAL(y+11),hot?8.5f:8.f,on?p.onSolid:p.knob);
    }
    // The mark of tools/render_icons.py, drawn at device resolution. A bitmap
    // stretched to a fractional scale breaks its hairline rim into steps.
    void logo(int x,int y,int size) {
        constexpr REAL grid=16;
        const PointF mark[]={{10.85f,4.96f},{10.27f,4.12f},{9.22f,3.72f},{8,3.72f},
            {6.18f,3.72f},{5.02f,4.58f},{5.02f,5.82f},{5.02f,8.82f},{11.18f,7.03f},{11.18f,10.14f},
            {11.18f,11.44f},{9.87f,12.28f},{8,12.28f},{6.55f,12.28f},{5.35f,11.74f},{4.8f,10.74f}};
        // Base stops and lights as in tools/render_icons.py.
        constexpr struct { REAL x,y,r; Ink ink; } lights[]={{1.5f,0,10,0xff27c8ff},{15,1,8,0xd97c5cff},
            {1,15.5f,8.5f,0xd95236ee},{15.2f,15.6f,10.5f,0xffff5a46},{9.5f,9,5,0x66d94dff}};
        const Color base[]={Color(0xff1f7bff),Color(0xff6a4df5),Color(0xfff0407a)};
        REAL stops[]={0,.5f,1};
        const auto saved=g.Save();
        g.TranslateTransform(REAL(x),REAL(y));
        g.ScaleTransform(size/grid,size/grid);
        GraphicsPath tile;
        rounded(tile,0,0,grid,grid,3.62f);
        LinearGradientBrush face(PointF(-.1f,-.1f),PointF(grid+.1f,grid+.1f),base[0],base[2]);
        face.SetInterpolationColors(base,stops,3);
        g.FillPath(&face,&tile);
        for (const auto &light:lights) {
            GraphicsPath reach;
            reach.AddEllipse(light.x-light.r,light.y-light.r,2*light.r,2*light.r);
            PathGradientBrush glow(&reach);
            const Color fade[]={Color(faint(light.ink,0)),Color(faint(light.ink,(light.ink>>24)*42/100)),Color(light.ink)};
            glow.SetInterpolationColors(fade,stops,3);
            g.FillPath(&glow,&tile);
        }
        Pen pen(Color(0x422b0f86),2.42f);
        pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.TranslateTransform(0,.5f);
        g.DrawBeziers(&pen,mark,static_cast<INT>(std::size(mark)));
        g.TranslateTransform(0,-.5f);
        pen.SetColor(Color(0xffffffff));
        g.DrawBeziers(&pen,mark,static_cast<INT>(std::size(mark)));
        g.Restore(saved);
        edge(x,y,size,size,size*3.62f/grid,0x80ffffff);
    }
private:
    // One device pixel of light that fades towards the bottom.
    void edge(int x,int y,int w,int h,REAL r,Ink lit) {
        GraphicsPath path;
        rounded(path,x+pixel/2,y+pixel/2,w-pixel,h-pixel,r-pixel/2);
        LinearGradientBrush light(PointF(0,REAL(y)-1),PointF(0,REAL(y+h)+1),
                                  Color(lit),Color((lit>>24)/6<<24|(lit&0xffffff)));
        Pen pen(&light,pixel);
        g.DrawPath(&pen,&path);
    }
};

// Compose into a premultiplied bitmap, then replace the destination pixels
// including alpha. DWM shows the window material wherever alpha stays low.
template<class Draw>
void buffered(HDC dc,const RECT &area,float zoom,Draw draw) {
    const int w=area.right-area.left,h=area.bottom-area.top;
    if (w<=0 || h<=0 || !ensureGdiPlus()) return;
    BITMAPINFO info{};
    info.bmiHeader={sizeof(info.bmiHeader),w,-h,1,32,BI_RGB,0,0,0,0,0};
    void *bits=nullptr;
    HDC buffer=CreateCompatibleDC(dc);
    HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    if (bitmap) {
        HGDIOBJ old=SelectObject(buffer,bitmap);
        {
            Bitmap target(w,h,4*w,PixelFormat32bppPARGB,static_cast<BYTE *>(bits));
            Paint c(target,zoom);
            draw(c);
        }
        BitBlt(dc,area.left,area.top,w,h,buffer,0,0,SRCCOPY);
        SelectObject(buffer,old);
        DeleteObject(bitmap);
    }
    DeleteDC(buffer);
}

// RDW_ALLCHILDREN skips layered children, whose surface starts out white.
// Invalidate them one by one and paint before DWM can present that white.
inline void repaint(HWND window) {
    RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
    if (!IsWindowVisible(window)) return;
    EnumChildWindows(window,[](HWND child,LPARAM) -> BOOL {
        if (GetWindowLongW(child,GWL_EXSTYLE)&WS_EX_LAYERED)
            RedrawWindow(child,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_UPDATENOW);
        return TRUE;
    },0);
}

// For WM_WINDOWPOSCHANGED. Showing a window doesn't paint those children, and
// DWM keeps the acrylic solid until the frame has been active once.
inline void revealed(HWND window,LPARAM change) {
    if (!(reinterpret_cast<const WINDOWPOS *>(change)->flags&SWP_SHOWWINDOW)) return;
    SendMessageW(window,WM_NCACTIVATE,TRUE,0);
    repaint(window);
}

// Paint a child as its parent's pixels plus its own face.
template<class Scene,class Face>
void overlaid(HWND child,HDC dc,const RECT &area,float zoom,Scene scene,Face face) {
    POINT at{area.left,area.top};
    MapWindowPoints(child,GetParent(child),&at,1);
    buffered(dc,area,zoom,[&](Paint &c) {
        c.origin(-at.x,-at.y);
        scene(c);
        c.origin(0,0);
        face(c);
    });
}
}
