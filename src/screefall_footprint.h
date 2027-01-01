#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <unordered_set>
#include <vector>

namespace screefall {
struct EllipseFootprint {
    int32_t x=0,y=0,radius=0;
    bool operator==(const EllipseFootprint&)const=default;
};
struct EllipseFootprintHash {
    size_t operator()(const EllipseFootprint& f)const noexcept {
        size_t h=std::hash<int32_t>{}(f.x);
        h^=std::hash<int32_t>{}(f.y)+0x9e3779b9u+(h<<6)+(h>>2);
        h^=std::hash<int32_t>{}(f.radius)+0x9e3779b9u+(h<<6)+(h>>2);
        return h;
    }
};
// One bit per integer center when all retained ellipses have the same radius.
// The earlier GDI bounds rule already filters to visible candidates. Never
// conflate radii, change depth order, quantize positions or assume a screen origin.
// The dense path is capped at 1 MiB even for a huge or very sparse client.
template<class Range,class Key,class Suppress>
size_t suppressCoveredFootprints(Range& sorted,Key key,Suppress suppress,bool* usedDense=nullptr) {
    if(usedDense)*usedDense=false;
    if(sorted.empty())return 0;
    constexpr uint64_t maxBits=8u*1024u*1024u;
    const auto first=key(sorted.front());
    int32_t minX=first.x,maxX=first.x,minY=first.y,maxY=first.y;
    bool uniform=true;
    for(const auto& item:sorted){
        auto f=key(item);
        if(f.radius!=first.radius){uniform=false;break;}
        minX=std::min(minX,f.x);maxX=std::max(maxX,f.x);
        minY=std::min(minY,f.y);maxY=std::max(maxY,f.y);
    }
    const uint64_t width=uint64_t(int64_t(maxX)-minX)+1;
    const uint64_t height=uint64_t(int64_t(maxY)-minY)+1;
    size_t covered=0;
    if(uniform&&width<=maxBits&&height<=maxBits/width){
        if(usedDense)*usedDense=true;
        std::vector<uint64_t> seen((width*height+63)/64);
        for(auto it=sorted.rbegin();it!=sorted.rend();++it){
            const auto k=key(*it);
            const uint64_t at=uint64_t(int64_t(k.y)-minY)*width+uint64_t(int64_t(k.x)-minX);
            auto& word=seen[at/64];const uint64_t mask=uint64_t{1}<<(at%64);
            if(word&mask){suppress(*it);++covered;}else word|=mask;
        }
    }else{
        // Mixed radii or unusually wide bounds retain the original exact hash.
        std::unordered_set<EllipseFootprint,EllipseFootprintHash> seen;
        seen.reserve(sorted.size());
        for(auto it=sorted.rbegin();it!=sorted.rend();++it)
            if(!seen.insert(key(*it)).second){suppress(*it);++covered;}
    }
    return covered;
}
}
