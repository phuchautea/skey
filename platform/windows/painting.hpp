#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <initializer_list>

namespace ui {
using namespace Gdiplus;
using Ink = unsigned;
inline Color color(Ink rgb, BYTE alpha = 255) {
    return Color((static_cast<ARGB>(alpha) << 24) | rgb);
}

struct Palette {
    Ink paper, card, ink, muted, line, group, selected, blue, action;
};
constexpr Palette day{0xf5f6f8,0xffffff,0x202227,0x636974,0xd9dce1,
                      0xe4e6ea,0xffffff,0x1272d2,0x1178ed};
constexpr Palette night{0x202125,0x2a2b30,0xf5f5f7,0xb3b5bc,0x393a40,
                        0x17181b,0x404145,0x80bcff,0x1476ee};

inline void rounded(GraphicsPath &path, int x, int y, int w, int h, int r) {
    int d = 2 * r;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x+w-d, y, d, d, 270, 90);
    path.AddArc(x+w-d, y+h-d, d, d, 0, 90);
    path.AddArc(x, y+h-d, d, d, 90, 90);
    path.CloseFigure();
}

enum class Glyph { Type, Cross, Arrow, Back, More };
struct Paint {
    Graphics g;
    explicit Paint(HDC dc, float zoom) : g(dc) {
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.SetPageUnit(UnitPixel);
        g.ScaleTransform(zoom, zoom);
    }
    void fill(int x,int y,int w,int h,Ink ink) {
        SolidBrush b(color(ink));
        g.FillRectangle(&b,x,y,w,h);
    }
    void box(int x,int y,int w,int h,int r,Ink ink,Ink border=0) {
        GraphicsPath path;
        rounded(path,x,y,w,h,r);
        SolidBrush b(color(ink));
        g.FillPath(&b,&path);
        if (border) {
            Pen pen(color(border),1);
            g.DrawPath(&pen,&path);
        }
    }
    void dot(int x,int y,int d,Ink ink) {
        SolidBrush b(color(ink));
        g.FillEllipse(&b,x,y,d,d);
    }
    void line(int x,int y,int x2,int y2,Ink ink,float width=1) {
        Pen p(color(ink),width);
        g.DrawLine(&p,x,y,x2,y2);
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
            rounded(path,a,b,w,h,3);
            g.DrawPath(&p,&path);
        };
        switch (id) {
        case Glyph::Type:
            rect(2,4,20,16);
            for (int xx=6;xx<=18;xx+=4) for (int yy=8;yy<=12;yy+=4) dot(xx-1,yy-1,2,ink);
            stroke({{8,16},{16,16}}); break;
        case Glyph::Cross:
            stroke({{7,7},{17,17}}); stroke({{7,17},{17,7}}); break;
        case Glyph::Arrow:
            stroke({{6,18},{18,6}}); stroke({{7,6},{18,6},{18,17}}); break;
        case Glyph::Back:
            stroke({{15,5},{8,12},{15,19}}); break;
        case Glyph::More:
            for (int x1 : {4,11,18}) dot(x1,11,3,ink);
            break;
        }
        g.Restore(saved);
    }
};
}
