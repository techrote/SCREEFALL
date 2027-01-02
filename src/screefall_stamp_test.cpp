#include "screefall_stamp.h"
#include <cstdio>
#include <limits>
#include <array>
int main(){
 int n=0,bad=0; auto test=[&](bool ok){++n;bad+=!ok;};
 std::vector<screefall::StampSpan> spans{{-1,-1,2},{0,-2,3},{1,-1,2}};
 constexpr int w=7,h=5;
 std::array<uint32_t,w*h+2> pix{};
 for(int cy=-3;cy<h+3;++cy)for(int cx=-3;cx<w+3;++cx){
  pix.fill(0x11223344);screefall::stampEllipse(pix.data()+1,w,h,cx,cy,0x998877,spans);
  test(pix.front()==0x11223344&&pix.back()==0x11223344);
  for(int y=0;y<h;++y)for(int x=0;x<w;++x){
   bool covered=false;for(auto sp:spans)covered|=y-cy==sp.y&&x-cx>=sp.beginX&&x-cx<sp.endX;
   test(pix[1+y*w+x]==(covered?0x998877:0x11223344));
  }
 }
 pix.fill(0x11223344);
 for(auto x:{std::numeric_limits<int>::min(),std::numeric_limits<int>::max()})screefall::stampEllipse(pix.data()+1,w,h,x,0,0,spans);
 test(std::all_of(pix.begin(),pix.end(),[](auto x){return x==0x11223344;}));
 screefall::stampEllipse(pix.data()+1,w,h,3,2,0x22,spans);
 screefall::stampEllipse(pix.data()+1,w,h,3,2,0x33,spans);test(pix[1+2*w+3]==0x33);
 std::printf("%d checks %d failed\n",n,bad); return bad?1:0;
}
