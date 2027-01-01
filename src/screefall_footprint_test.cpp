#include "screefall.h"
#include "screefall_footprint.h"
#include <chrono>
#include <iostream>
#include <limits>

using namespace screefall;
struct Draw {EllipseFootprint f;float depth=0;bool covered=false;};
static size_t oldSuppress(std::vector<Draw>& sorted){
    std::unordered_set<EllipseFootprint,EllipseFootprintHash> retained;
    retained.reserve(sorted.size());
    size_t n=0;
    for(auto it=sorted.rbegin();it!=sorted.rend();++it)
        if(!retained.insert(it->f).second){it->covered=true;++n;}
    return n;
}
static size_t newSuppress(std::vector<Draw>& sorted,bool* dense=nullptr){
    return suppressCoveredFootprints(sorted,[](const Draw& p){return p.f;},
        [](Draw& p){p.covered=true;},dense);
}
static unsigned n=0,failed=0;
static void check(bool pass,const char* msg){++n; if(!pass){++failed;std::cerr<<"FAIL "<<msg<<"\n";}}
static size_t parity(std::vector<Draw> in,bool expectDense){
    auto reference=in;
    const auto old=oldSuppress(reference);bool dense=false;
    const auto now=newSuppress(in,&dense);
    check(old==now,"duplicate count identical");
    check(dense==expectDense,"expected dense or fallback strategy");
    bool same=true;
    for(size_t i=0;i<in.size();++i)same&=reference[i].covered==in[i].covered;
    check(same,"each exact earlier ellipse suppression matches old reverse hash");
    return now;
}
int main(){
    parity({},false);
    parity({{{-1,2,2}},{{4,6,2}},{{-1,2,2}},{{4,6,2}},{{-1,2,2}},{{0,2,2}}},true);
    parity({{{-1,2,2}},{{-1,2,1}},{{-1,2,2}},{{-1,2,1}}},false);
    parity({{{std::numeric_limits<int32_t>::min(),2,2}},{{std::numeric_limits<int32_t>::max(),2,2}},{{std::numeric_limits<int32_t>::min(),2,2}}},false);
    parity({{{0,0,2}},{{10000,10000,2}},{{0,0,2}}},false);
    parity({{{4,-5,2}},{{4,-5,2}},{{4,-5,2}}},true);
    const auto scene=makeScene(true,Course::WhiteoutGrand,Profile::FlowCarve,false,{}, {});
    check(scene.pos.size()==64602,"original Grand authored stock");
    for(bool plan:{false,true}){
        constexpr int w=1120,h=760;
        const float scale=std::max(10.f,std::min(w/31.5f,(h-218)/(plan?5.4f:14.5f)));
        std::vector<Draw> projected;
        for(size_t i=0;i<scene.pos.size();++i){
            auto p=scene.pos[i];const int r=std::max(2,int(scale*p.w+.5f));
            const int32_t x=int32_t(w*.5f+scale*(p.x-8.5f+(plan?0.f:.38f*p.z)));
            const int32_t y=int32_t(h*.51f+scale*(plan?p.z:(-.72f*(p.y-6.2f)+.78f*p.z)));
            if((scene.phase[i]&255u)>=scene.matCount||x<-r||x>w+r||y<-r||y>h+r)continue;
            projected.push_back({{x,y,r},plan?p.y:p.z+.15f*p.y-.2f*p.x});
        }
        std::stable_sort(projected.begin(),projected.end(),[](const Draw&a,const Draw&b){return a.depth<b.depth;});
        size_t covered=parity(projected,true);check(covered>1000,"Grand actual authored stock supplies substantial duplicate footprints");
        // Copy/reset outside timing. Alternating order on the same projected
        // authored input; this measures suppression only, not GDI or solver FPS.
        auto timed=[&](bool old){
            double total=0;size_t result=0;
            for(int repeat=0;repeat<25;++repeat){
                auto sample=projected;
                auto start=std::chrono::steady_clock::now();
                result=old?oldSuppress(sample):newSuppress(sample);
                total+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            }
            check(result==covered,"timed result preserves exact suppression count");return total/25;
        };
        const double old1=timed(true),new1=timed(false),new2=timed(false),old2=timed(true);
        std::cout<<(plan?"plan":"overview")<<" inputs="<<projected.size()<<" covered="<<covered
                 <<" old_ms="<<old1<<","<<old2<<" new_ms="<<new1<<","<<new2<<"\n";
    }
    std::cout<<"footprint checks "<<n-failed<<"/"<<n<<"\n";
    return failed?1:0;
}
