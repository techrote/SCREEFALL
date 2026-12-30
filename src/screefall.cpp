#include "screefall.h"
#include <algorithm>
#include <cmath>
namespace screefall {
namespace {
constexpr float r=.035f,pitch=.069f;
constexpr unsigned snow=0,rock=1,gate=2,board=3;
constexpr float startX=-1.95f,finishX=3.15f;
}
float terrain(float x,float z) {
    return 1.69f-.34f*x+.20f*z*z+.065f*std::sin(x*3.f)*std::cos(z*4.f);
}
namespace {
Scene makeScene(bool withBoard) {
    Scene s;
    s.boxMin={-3.05f,0,-1.50f}; s.boxMax={3.65f,4.5f,1.50f};
    s.substeps=12;s.matCount=4;
    auto mat=[&](unsigned i,const char* name,float red,float green,float blue,float friction){
        auto& m=s.mat[i]; m.color[0]=red;m.color[1]=green;m.color[2]=blue;m.friction=friction;
        s.matName[i]=name;
    };
    mat(snow,"Powder",.89f,.96f,1,.12f);
    s.mat[snow].model=Model::Standard;s.mat[snow].rolling=.01f;
    mat(rock,"Slate",.29f,.39f,.46f,.35f);
    mat(gate,"Release gate",.39f,.64f,.73f,.1f);
    mat(board,"Rider",1,.43f,.12f,.4f);
    s.grips={{{-1.02f,terrain(-1.02f,0),0}},{{startX,terrain(startX,.79f)+.11f,.79f}}};
    auto add=[&](float x,float y,float z,unsigned m,unsigned flags=0) {
        s.pos.push_back({x,y,z,r});s.vel.push_back({});
        s.phase.push_back(makePhase(m,flags,unsigned(s.pos.size())*331u));
    };
    // Dense immovable physical slope. Rounded rows create natural banked edges.
    for(int ix=0;ix<95;ix++)for(int iz=-20;iz<=20;iz++){
        float x=-2.90f+ix*pitch,z=iz*pitch;
        add(x,terrain(x,z),z,rock,kFlagPinned);
    }
    // Retaining shelf at the uphill lip. Side berms have actual pinned contacts,
    // keeping the released sheet on the mountain instead of falling off the mesh.
    for(int iz=-20;iz<=20;iz++)for(int iy=1;iy<=9;iy++){
        float x=-2.90f,z=iz*pitch;
        add(x,terrain(x,z)+iy*pitch,z,rock,kFlagPinned);
    }
    for(int ix=0;ix<95;ix++)for(int side : {-1,1})for(int iy=1;iy<=3;iy++){
        float x=-2.90f+ix*pitch,z=side*20*pitch;
        add(x,terrain(x,z)+iy*pitch,z,rock,kFlagPinned);
    }
    // Side outcrop in the lower bowl; a narrow passage remains on either side.
    for(int ix=0;ix<9;ix++)for(int iz=-3;iz<=3;iz++)for(int iy=1;iy<=3;iy++){
        float x=.55f+ix*pitch,z=iz*pitch;
        if((ix-4)*(ix-4)+iz*iz+iy*iy<22) add(x,terrain(x,z)+iy*pitch,z,rock,kFlagPinned);
    }
    // Powder above a real retracting gate. No initial velocity or scripted release.
    for(int ix=0;ix<24;ix++)for(int iz=-9;iz<=9;iz++)for(int iy=1;iy<7;iy++){
        float x=-2.78f+ix*pitch,z=iz*pitch;
        if(iy>5&&std::abs(iz)>5) continue;
        add(x,terrain(x,z)+iy*pitch+.015f,z,snow);
    }
    for(int iz=-11;iz<=11;iz++)for(int iy=1;iy<=9;iy++){
        float z=iz*pitch; add(-1.02f,terrain(-1.02f,z)+iy*pitch,z,gate,heldBy(0));
    }
    // Thin multi-grain board: physical contact against powder, controlled grip.
    const auto p=s.grips[1].center;
    if(withBoard) for(int ix=-4;ix<=4;ix++)for(int iz=-2;iz<=2;iz++)
        add(p.x+ix*pitch,p.y-.34f*ix*pitch,p.z+iz*pitch,board,heldBy(1));
    return s;
}
}
Ride::Ride(bool withBoard,bool feedback):scene_(makeScene(withBoard)),feedback_(feedback) {
    sim_.load(scene_,true);
    reset();
}
void Ride::reset(){
    sim_.reset(); f_={};f_.board=scene_.grips[1].center;
    sim_.snapshot(particles_,true);
    startMean_=0;unsigned n=0;
    for(auto& p:particles_)if(p.material==snow){startMean_+=p.position.x;++n;}
    startMean_/=std::max(1u,n);sample();
}
void Ride::drop(){if(f_.result==Result::Ready)f_.result=Result::Riding;}
void Ride::sample(){
    f_.snowCount=f_.snowPast=0;float total=0,vx=0,vz=0;unsigned near=0;
    std::vector<float> supports;
    const float ground=terrain(f_.board.x,f_.board.z);
    for(const auto& p:particles_)if(p.material==snow) {
        ++f_.snowCount;total+=p.position.x;f_.snowPast+=p.position.x>-.8f;
        if(std::abs(p.position.x-f_.board.x)<.31f && std::abs(p.position.z-f_.board.z)<.23f &&
           std::abs(p.position.y-f_.board.y)<.29f) {
            ++near;vx+=p.velocity.x;vz+=p.velocity.z;
        }
        if(std::abs(p.position.x-f_.board.x)<.22f && std::abs(p.position.z-f_.board.z)<.15f &&
           p.position.y>=ground-.035f && p.position.y<=f_.board.y+.13f)
            supports.push_back(p.position.y+p.radius-ground);
    }
    f_.snowTravel=total/std::max(1u,f_.snowCount)-startMean_;
    f_.localSnow=float(near);
    f_.flow=near?vx/near:0;f_.drift=near?vz/near:0;
    // Use a bounded upper quartile, not a single stray ballistic grain.
    f_.support=0;
    if(supports.size()>=6){
        auto q=supports.begin()+3*supports.size()/4;
        std::nth_element(supports.begin(),q,supports.end());
        f_.support=std::clamp(*q,0.f,.32f);
    }
}
void Ride::advance(Input input){
    if(f_.result==Result::Finished||f_.result==Result::Wipeout)return;
    SimParams p;
    p.boxMin=scene_.boxMin;p.boxMax=scene_.boxMax;p.dt=1.f/(60*scene_.substeps);
    p.reproducible=true;p.sleeping=false;
    p.gripCount=2;p.grips[0]=scene_.grips[0];p.grips[1]=scene_.grips[1];
    if(f_.result==Result::Riding){
        ++f_.ticks;const float dt=1.f/60;
        input.steer=std::clamp(input.steer,-1.f,1.f);
        const float powder=feedback_?std::min(f_.localSnow/80.f,1.f):0.f;
        f_.edge=f_.airborne?.15f:1.f-.42f*powder;
        const float flowBoost=feedback_&&!f_.airborne?std::clamp(f_.flow-f_.speed,-1.5f,2.5f)*powder*.65f:0.f;
        // Real banked topography plus grain readback; still a capped kinematic approximation.
        const float grade=(terrain(f_.board.x-.025f,f_.board.z)-terrain(f_.board.x+.025f,f_.board.z))/.05f;
        if(input.hop&&!f_.airborne){f_.airborne=true;f_.vertical=2.2f;++f_.hops;}
        f_.speed=std::clamp(f_.speed+dt*(std::clamp(2.65f+grade*1.3f,1.8f,3.8f)-.45f*f_.speed-1.55f*powder+flowBoost-(input.brake&&!f_.airborne?5.f:0.f)-.75f*std::abs(input.steer)*f_.edge),0.f,3.4f);
        f_.lateral+=dt*(input.steer*3.2f*f_.edge-f_.lateral*(f_.airborne?1.1f:3.f)+(feedback_&&!f_.airborne?f_.drift*powder*.75f:0.f));
        f_.board.x+=dt*f_.speed;
        f_.board.z+=dt*f_.lateral;
        float rest=terrain(f_.board.x,f_.board.z)+.11f+(feedback_?.65f*f_.support:0.f);
        if(f_.airborne){
            f_.vertical-=dt*8.5f;
            f_.board.y+=dt*f_.vertical;
            if(f_.vertical<=0&&f_.board.y<=rest){f_.airborne=false;f_.vertical=0;f_.board.y=rest;++f_.landings;}
        }else{f_.vertical=0; f_.board.y+=std::clamp(rest-f_.board.y,-.04f,.04f);}
        f_.score+=dt*f_.speed*(1.f+.5f*std::abs(input.steer));
        p.grips[0].center.y+=std::min(1.25f,f_.ticks*.035f);
        p.grips[1].center=f_.board;
        bool hitRock=false;
        if(f_.speed>1.2f)for(const auto& grain:particles_)if(grain.material==rock&&
            grain.position.y>terrain(grain.position.x,grain.position.z)+.05f&&
            std::abs(grain.position.x-f_.board.x)<.20f&&std::abs(grain.position.z-f_.board.z)<.14f&&
            std::abs(grain.position.y-f_.board.y)<.10f){hitRock=true;break;}
        if(std::abs(f_.board.z)>1.19f || hitRock)
            f_.result=Result::Wipeout;
        else if(f_.board.x>=finishX) f_.result=Result::Finished;
    }
    std::copy_n(scene_.mat,kMaxMaterials,p.mat);
    sim_.step(p,scene_.substeps);
    sim_.snapshot(particles_,true);
    sample();
}
}
