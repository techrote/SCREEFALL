#include "screefall.h"
#include <chrono>
#include <iostream>
#include <limits>

using namespace screefall;
static constexpr unsigned rock=1;
static int fails=0,checks=0;
static void check(bool pass,const char* name){
    ++checks;
    if(!pass){++fails;std::cerr<<"FAIL "<<name<<"\n";}
}
// Independent exact predecessor order, not the candidate helper.
template<class Ground>
bool legacyRock(const std::vector<ParticleSample>& particles,Vec3 board,Ground ground){
    for(const auto& grain:particles)if(grain.material==rock&&
        grain.position.y>ground(grain.position.x,grain.position.z)+.05f&&
        std::abs(grain.position.x-board.x)<.20f&&std::abs(grain.position.z-board.z)<.14f&&
        std::abs(grain.position.y-board.y)<.10f)return true;
    return false;
}
static std::vector<ParticleSample> sampleScene(const Scene& scene){
    std::vector<ParticleSample> samples;
    samples.reserve(scene.pos.size());
    for(size_t i=0;i<scene.pos.size();++i){
        auto p=scene.pos[i];auto v=scene.vel[i];
        samples.push_back({uint32_t(i+1),{p.x,p.y,p.z},{v.x,v.y,v.z},p.w,scene.phase[i]&255u,0});
    }
    return samples;
}
static void boundaries(){
    const Vec3 board{0,0,0};
    auto trial=[&](Vec3 p,unsigned m,bool expected){
        const std::vector<ParticleSample> grains={{1,p,{},.035f,m,0}};
        auto ground=[](float,float){return -1.f;};
        check(legacyRock(grains,board,ground)==expected,"legacy strict box");
        check(rockImpact(grains,board,rock,ground)==expected,"new strict box");
    };
    trial({.199f,0,.139f},rock,true);
    trial({.20f,0,0},rock,false);
    trial({0,0,-.14f},rock,false);
    trial({0,.10f,0},rock,false);
    trial({0,0,0},0,false);
    trial({0,0,0},rock,true);
    trial({std::numeric_limits<float>::quiet_NaN(),0,0},rock,false);
    const std::vector<ParticleSample> grains={{1,{0,.05f,0},{},.035f,rock,0}};
    auto ground=[](float,float){return 0.f;};
    check(!legacyRock(grains,board,ground)&&!rockImpact(grains,board,rock,ground),"strict height above terrain");
    auto early=grains;early[0].position.y=.06f;
    check(legacyRock(early,board,ground)&&rockImpact(early,board,rock,ground),"valid raised rock");
}
int main(){
    boundaries();
    for(unsigned c=0;c<9;++c){
        const auto course=Course(c<8?c:unsigned(Course::CrownBasin));
        CourseDraft draft;
        if(c==8){draft.enabled=true;draft.hillHeight=.35f;draft.hill2Height=-.15f;draft.runnelDepth=.30f;draft.hazardRows=4;draft.hazard2Rows=3;}
        check(!draft.enabled||draft.valid(),"valid edited terrain");
        const auto scene=makeScene(true,course,Profile::Reference,false,CrownStock{},draft);
        const auto grains=sampleScene(scene);
        auto ground=[&](float x,float z){return terrain(x,z,course)+draft.offset(x,z);};
        std::vector<Vec3> poses;
        for(int i=0;i<20;++i)for(float z:{-.9f,-.3f,.3f,.9f})for(float h:{.11f,.58f}){
            const float x=courseStart(course)+(courseFinish(course)-courseStart(course))*float(i)/19.f;
            poses.push_back({x,ground(x,z)+h,z});
        }
        if(draft.enabled){
            poses.push_back({draft.hazardX,ground(draft.hazardX,draft.hazardZ)+.2f,draft.hazardZ});
            poses.push_back({draft.hazard2X,ground(draft.hazard2X,draft.hazard2Z)+.2f,draft.hazard2Z});
        }
        size_t oldCalls=0,newCalls=0,hits=0;
        for(auto board:poses){
            bool old=legacyRock(grains,board,[&](float x,float z){++oldCalls;return ground(x,z);});
            bool now=rockImpact(grains,board,rock,[&](float x,float z){++newCalls;return ground(x,z);});
            check(old==now,"authored scene hit identity");hits+=old;
        }
        check(newCalls<=oldCalls,"local prefilter never increases terrain calls");
        if(draft.enabled)check(hits>0,"raised authored hazard reached by sampling");
        using Clock=std::chrono::steady_clock;
        auto timed=[&](bool old){
            const auto start=Clock::now();size_t h=0;
            for(auto board:poses)h+=old?legacyRock(grains,board,ground):rockImpact(grains,board,rock,ground);
            double ms=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
            check(h==hits,"unmodified timing witness");
            return ms/double(poses.size());
        };
        const double old1=timed(true),new1=timed(false),new2=timed(false),old2=timed(true);
        std::cout<<"course="<<c<<" grains="<<grains.size()<<" poses="<<poses.size()<<" hits="<<hits
            <<" ground_calls="<<oldCalls<<"/"<<newCalls<<" old_ms="<<old1<<","<<old2<<" new_ms="<<new1<<","<<new2<<"\n";
    }
    std::cout<<"rock impact checks "<<checks-fails<<"/"<<checks<<"\n";
    return fails?1:0;
}
