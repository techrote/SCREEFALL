#include "screefall.h"
#include <cstdio>
using namespace screefall;
// Independent recomputation from read-only native snapshot, not injected samples.
int main(){
    Ride ride(true,true,Course::WhiteoutGrand,Profile::FlowCarve);
    ride.drop();
    unsigned comparisons=0,different=0,moving=0,unsupported=0,airborne=0,fail=0;
    bool jumped=false;
    auto close=[](float a,float b){return std::abs(a-b)<1e-4f;};
    for(unsigned i=0;i<270&&ride.frame().result==Result::Riding;++i){
        const Frame last=ride.frame();
        const float y=ride.ground(last.board.x,last.board.z);
        float x=0,z=0;unsigned count=0;
        for(const auto& p:ride.particles()){
            if(!powderMaterial(p.material)||std::abs(p.position.x-last.board.x)>=.22f||
                std::abs(p.position.z-last.board.z)>=.15f||p.position.y<y-.035f||
                p.position.y>last.board.y+.13f||!std::isfinite(p.velocity.x)||!std::isfinite(p.velocity.z))continue;
            x+=p.velocity.x;z+=p.velocity.z;++count;
        }
        x=count>=6?x/count:0;z=count>=6?z/count:0;
        if(last.carrierSamples!=count||!close(last.supportFlow,x)||!close(last.supportDrift,z))++fail;
        Input command;command.brake=i<225;
        if(!jumped&&!last.airborne&&count>=6&&x>.5f&&i>120){command.hop=true;jumped=true;}
        ride.advance(command);
        const auto& next=ride.frame();
        const float scale=!last.airborne&&!command.hop&&count>=6?std::min(last.localSnow/80.f,1.f)*.85f:0;
        if(!close(next.carrierX,std::clamp(x,-5.f,5.f)*scale)||!close(next.carrierZ,std::clamp(z,-5.f,5.f)*scale))++fail;
        ++comparisons;
        if(scale&&std::hypot(x,z)>.5f){++moving; if(std::hypot(last.flow-x,last.drift-z)>.05f)++different;}
        if(count<6)++unsupported;
        if(last.airborne||command.hop)++airborne;
    }
    std::printf("actual native snapshot/next-tick comparisons=%u moving-support=%u different-cloud=%u unsupported=%u air=%u mismatches=%u\n",comparisons,moving,different,unsupported,airborne,fail);
    return comparisons>100&&moving>0&&different>0&&unsupported>0&&airborne>0&&!fail?0:1;
}
