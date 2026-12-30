#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <memory>
#include <string>
#include "screefall.h"
namespace {
using screefall::Result;
struct View {
 std::unique_ptr<screefall::Ride> ride;
 bool left=false,right=false,brake=false;
 double carry=0;
 std::chrono::steady_clock::time_point last=std::chrono::steady_clock::now();
 void paint(HWND wnd) {
  RECT rect;GetClientRect(wnd,&rect); PAINTSTRUCT ps;HDC dc=BeginPaint(wnd,&ps);
  int w=rect.right,h=rect.bottom;if(w<1||h<1){EndPaint(wnd,&ps);return;}
  auto buf=CreateCompatibleDC(dc);auto bmp=CreateCompatibleBitmap(dc,w,h);auto old=SelectObject(buf,bmp);
  auto fill=[&](RECT r,COLORREF color){auto b=CreateSolidBrush(color);FillRect(buf,&r,b);DeleteObject(b);};
  fill(rect,RGB(13,28,42));
  float scale=std::min(w/8.4f,(h-110)/4.7f);
  auto project=[&](Vec3 p)->POINT{return {LONG(w*.48f+scale*(p.x+.63f*p.z)),LONG(h*.79f-scale*(p.y-.43f*p.z))};};
  auto line=[&](POINT a,POINT b,COLORREF color,int width){auto pen=CreatePen(PS_SOLID,width,color);auto prev=SelectObject(buf,pen);MoveToEx(buf,a.x,a.y,nullptr);LineTo(buf,b.x,b.y);SelectObject(buf,prev);DeleteObject(pen);};
  for(int j=0;j<5;j++) {
   float z=-1.35f+j*.675f;
   for(int i=0;i<64;i++){float x=-2.9f+i*.1f;
    line(project({x,screefall::terrain(x,z)-.06f,z}),project({x+.1f,screefall::terrain(x+.1f,z)-.06f,z}),RGB(37,66,86),2);}
  }
  auto f=ride->frame();
  std::vector<const ParticleSample*> order;
  for(auto& p:ride->particles())order.push_back(&p);
  std::stable_sort(order.begin(),order.end(),[](auto a,auto b){return a->position.z+.15f*a->position.y-.2f*a->position.x<b->position.z+.15f*b->position.y-.2f*b->position.x;});
  std::array<HBRUSH,8> brushes{};
  for(int i=0;i<ride->scene().matCount;i++){auto c=ride->scene().mat[i].color; brushes[i]=CreateSolidBrush(RGB(c[0]*255,c[1]*255,c[2]*255));}
  auto op=SelectObject(buf,GetStockObject(NULL_PEN));auto ob=GetCurrentObject(buf,OBJ_BRUSH);
  for(auto* p:order){auto q=project(p->position);int r=std::max(1,int(scale*p->radius+.5f));SelectObject(buf,brushes[p->material]);Ellipse(buf,q.x-r,q.y-r,q.x+r+1,q.y+r+1);}
  SelectObject(buf,ob);SelectObject(buf,op);for(auto b:brushes)if(b)DeleteObject(b);
  auto finish=project({3.15f,screefall::terrain(3.15f,-1.3f)+.12f,-1.3f});
  line(finish,project({3.15f,screefall::terrain(3.15f,1.3f)+.12f,1.3f}),RGB(238,182,72),3);
  auto rider=project(f.board);line(rider,{rider.x,rider.y-22},RGB(255,206,123),3);
  SetBkMode(buf,TRANSPARENT);auto font=SelectObject(buf,GetStockObject(DEFAULT_GUI_FONT));
  auto label=[&](int x,int y,const std::wstring& s,COLORREF c){SetTextColor(buf,c);TextOutW(buf,x,y,s.c_str(),int(s.size()));};
  label(18,18,L"SCREEFALL  /  SLATE BOWL",RGB(224,241,251));
  label(18,40,L"Space: drop into avalanche  |  Left/right: lean  |  Down: brake  |  R: retry",RGB(138,191,221));
  const wchar_t* state=f.result==Result::Ready?L"READY":f.result==Result::Riding?L"RIDING":f.result==Result::Finished?L"FINISHED":L"WIPEOUT";
  std::wstring hud=std::wstring(state)+L"  |  Speed "+std::to_wstring(int(f.speed*10)/10.f).substr(0,3)+L" m/s  |  Flow past gate "+std::to_wstring(f.snowPast)+L"  |  Score "+std::to_wstring(int(f.score*100));
  label(18,h-38,hud,RGB(242,198,119));SelectObject(buf,font);
  BitBlt(dc,0,0,w,h,buf,0,0,SRCCOPY);SelectObject(buf,old);DeleteObject(bmp);DeleteDC(buf);EndPaint(wnd,&ps);
 }
};
LRESULT CALLBACK handle(HWND wnd,UINT msg,WPARAM wp,LPARAM lp){
 if(msg==WM_NCCREATE)SetWindowLongPtrW(wnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
 auto* v=reinterpret_cast<View*>(GetWindowLongPtrW(wnd,GWLP_USERDATA));if(!v)return DefWindowProcW(wnd,msg,wp,lp);
 try{
 switch(msg){
 case WM_PAINT:v->paint(wnd);return 0;
 case WM_ERASEBKGND:return 1;
 case WM_TIMER:{
  auto now=std::chrono::steady_clock::now();v->carry+=std::min(.075,std::chrono::duration<double>(now-v->last).count());v->last=now;
  for(int i=0;i<3&&v->carry>=1./60;i++,v->carry-=1./60)v->ride->advance({float(v->right)-float(v->left),v->brake});
  v->carry=std::min(v->carry,.025);InvalidateRect(wnd,nullptr,FALSE);return 0;}
 case WM_KEYDOWN:
  if(wp==VK_LEFT)v->left=true;if(wp==VK_RIGHT)v->right=true;if(wp==VK_DOWN)v->brake=true;
  if(wp==VK_SPACE)v->ride->drop();if(wp=='R')v->ride->reset();if(wp==VK_ESCAPE)DestroyWindow(wnd);return 0;
 case WM_KEYUP:
  if(wp==VK_LEFT)v->left=false;if(wp==VK_RIGHT)v->right=false;if(wp==VK_DOWN)v->brake=false;return 0;
 case WM_KILLFOCUS:v->left=v->right=v->brake=false;return 0;
 case WM_DESTROY:KillTimer(wnd,1);PostQuitMessage(0);return 0;
 }
 }catch(const std::exception& e){MessageBoxA(wnd,e.what(),"SCREEFALL runtime error",MB_OK|MB_ICONERROR);DestroyWindow(wnd);return 0;}
 return DefWindowProcW(wnd,msg,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int show)try{
 View v;v.ride=std::make_unique<screefall::Ride>();
 WNDCLASSW wc{};wc.hInstance=inst;wc.lpfnWndProc=handle;wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));wc.lpszClassName=L"ScreefallBowl";
 if(!RegisterClassW(&wc))return 1;
 auto wnd=CreateWindowExW(0,wc.lpszClassName,L"SCREEFALL - Slate Bowl",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,1120,760,nullptr,nullptr,inst,&v);
 if(!wnd)return 2;ShowWindow(wnd,show);SetTimer(wnd,1,12,nullptr);
 MSG m{};while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}return int(m.wParam);
}catch(const std::exception& e){MessageBoxA(nullptr,e.what(),"SCREEFALL startup error",MB_OK|MB_ICONERROR);return 3;}
