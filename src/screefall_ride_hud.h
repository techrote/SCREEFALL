#pragma once
// Actual low-cost GDI presentation only. No Ride state, physics, scoring or
// native simulation dependency; the ordinary viewer passes observed strings.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <string>
namespace screefall {
struct CompactHudLayout {
    RECT header{}, footer{};
};
inline CompactHudLayout compactHudLayout(int w,int h) {
    w=std::max(0,w);h=std::max(0,h);
    return {{0,0,w,std::min(76,h/3)},{0,h-std::min(108,h/3),w,h}};
}
inline bool compactRideMode(bool details,bool draft,bool records) {
    return !details&&!draft&&!records;
}
struct RideHudLines {
    std::wstring course, state, controls, navigation, primary, secondary, trail;
    COLORREF stateColor=RGB(255,195,110), primaryColor=RGB(113,233,218);
};
inline void drawCompactRideHud(HDC dc,int w,int h,HFONT title,HFONT smallFont,const RideHudLines& text) {
    if(!dc||w<1||h<1)return;
    const auto l=compactHudLayout(w,h);
    const int old=SaveDC(dc);if(!old)return;
    SetBkMode(dc,TRANSPARENT);
    auto fill=[&](RECT r,COLORREF c){auto b=CreateSolidBrush(c);FillRect(dc,&r,b);DeleteObject(b);};
    auto line=[&](int x,int y,int right,int bottom,const std::wstring& s,COLORREF c) {
        if(right<=x||bottom<=y||s.empty())return;
        RECT r{x,y,right,bottom};SetTextColor(dc,c);
        DrawTextW(dc,s.c_str(),int(s.size()),&r,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX|DT_VCENTER);
    };
    fill(l.header,RGB(12,24,34));fill(l.footer,RGB(14,28,40));
    const int margin=std::min(16,std::max(2,w/20));
    const int split=std::clamp(w*5/9,margin,std::max(margin,w-margin));
    // Independent clips prevent tiny resized windows overwriting the scene.
    const int head=SaveDC(dc);
    IntersectClipRect(dc,l.header.left,l.header.top,l.header.right,l.header.bottom);
    SelectObject(dc,title);line(margin,2,split-4,30,text.course,RGB(232,244,252));
    SelectObject(dc,smallFont);line(split,2,w-margin,30,text.state,text.stateColor);
    line(margin,32,w-margin,51,text.controls,RGB(167,208,226));
    line(margin,52,w-margin,72,text.navigation,RGB(255,198,91));
    RestoreDC(dc,head);
    const int foot=SaveDC(dc);
    IntersectClipRect(dc,l.footer.left,l.footer.top,l.footer.right,l.footer.bottom);
    SelectObject(dc,smallFont);
    line(margin,h-105,w-margin,h-84,text.primary,text.primaryColor);
    line(margin,h-82,w-margin,h-62,text.secondary,RGB(221,237,242));
    line(margin,h-61,w-margin,h-43,text.trail,RGB(180,190,208));
    RestoreDC(dc,foot);
    RestoreDC(dc,old);
}
}

