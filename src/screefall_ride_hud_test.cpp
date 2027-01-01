#include "screefall_ride_hud.h"
#include <cstdio>
#include <cstdint>
#include <vector>
using namespace screefall;
int main(){
 unsigned n=0,bad=0;
 auto check=[&](bool ok,const char* s){++n;bad+=!ok;std::printf("%s %s\n",ok?"PASS":"FAIL",s);};
 check(compactRideMode(false,false,false),"ordinary ride compact default");
 check(!compactRideMode(true,false,false)&&!compactRideMode(false,true,false)&&!compactRideMode(false,false,true),"details, authored editor, passport preserve full UI");
 const RideHudLines text{L"WHITEOUT GRAND / FLOW CARVE",L"RIDING MOVING POWDER",L"A/D carve  S brake  Space hop  W flat  Q straighten  E brace",L"1-8 course  M/K/J rig  C camera  H details  B records",L"FLOW CONNECTED | Ride the moving bed",L"6.7 m/s | Surf 1.5s | Triple Transfer: ride golden powder",L"G previous line | R retry",RGB(255,195,110),RGB(113,233,218)};
 for(auto wh:std::vector<POINT>{{1120,760},{640,480},{320,240}}){
  const int w=wh.x,h=wh.y;auto l=compactHudLayout(w,h);
  BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
  HDC dc=CreateCompatibleDC(nullptr);void* ptr=nullptr;auto bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&ptr,nullptr,0);
  if(!dc||!bmp||!ptr)return 2;
  auto old=SelectObject(dc,bmp);auto* pixels=static_cast<uint32_t*>(ptr);
  std::fill(pixels,pixels+w*h,0x00123456u);
  HFONT title=CreateFontW(26,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
  HFONT smallFont=CreateFontW(17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
  drawCompactRideHud(dc,w,h,title,smallFont,text);GdiFlush();
  unsigned interior=0,top=0,bottom=0,topText=0,bottomText=0;
  for(int y=0;y<h;++y)for(int x=0;x<w;++x){
    auto c=pixels[y*w+x]&0xffffffu;
    if(y>=l.header.bottom&&y<l.footer.top)interior+=c!=0x123456u;
    else if(y<l.header.bottom){top+=c!=0x123456u;topText+=c!=0x0c1822u;}
    else{bottom+=c!=0x123456u;bottomText+=c!=0x0e1c28u;}
  }
  check(interior==0&&top>0&&bottom>0&&topText>0&&bottomText>0,"actual GDI offscreen HUD paints clipped bands and preserves scene interior");
  check(l.header.bottom<=76&&h-l.footer.top<=108&&l.header.bottom<l.footer.top,"bounded HUD footprint, no band overlap");
  std::printf("GDI %dx%d header=%ld footer=%ld untouched=%d area=%.2f%% text=%u/%u\n",w,h,l.header.bottom,h-l.footer.top,l.footer.top-l.header.bottom,100.*(l.header.bottom+h-l.footer.top)/h,topText,bottomText);
  SelectObject(dc,old);DeleteObject(title);DeleteObject(smallFont);DeleteObject(bmp);DeleteDC(dc);
 }
 std::printf("RESULT %u/%u\n",n-bad,n);return bad?1:0;
}

