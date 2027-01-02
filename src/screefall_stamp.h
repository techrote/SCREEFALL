#pragma once
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <vector>
namespace screefall {
struct StampSpan {int y, beginX, endX;}; // half-open, relative to ellipse center
inline void stampEllipse(uint32_t* pixels,int width,int height,int cx,int cy,uint32_t rgb,const std::vector<StampSpan>& spans){
 if(!pixels||width<=0||height<=0)return;
 for(const auto& span:spans){
  const int64_t y=int64_t(cy)+span.y;
  if(y<0||y>=height)continue;
  const int64_t a=std::max<int64_t>(0,int64_t(cx)+span.beginX),b=std::min<int64_t>(width,int64_t(cx)+span.endX);
  if(a>=b)continue;
  auto row=pixels+size_t(y)*size_t(width);
  std::fill(row+a,row+b,rgb);
 }
}
}
