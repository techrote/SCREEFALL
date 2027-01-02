#include <algorithm>
#include "screefall.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
int main(){
    screefall::Ride ride;
    for(int i=0;i<180;i++)ride.advance();
    auto sealed=ride.frame();
    ride.reset();ride.drop();
    for(int i=0;i<720&&ride.frame().result==screefall::Result::Riding;i++)ride.advance({i<23?-1.f:0.f,false});
    auto carve=ride.frame();
    ride.reset();ride.drop();
    for(int i=0;i<180;i++)ride.advance({0,true});
    auto brake=ride.frame(); auto blockedParticles=ride.particles();
    ride.reset();
    auto reset=ride.frame();
    ride.drop(); for(int i=0;i<480&&ride.frame().result==screefall::Result::Riding;i++)ride.advance({1,false}); auto fall=ride.frame();
    screefall::Ride noBoard(false);noBoard.drop();for(int i=0;i<180;i++)noBoard.advance({0,true});
    float displacement=0;unsigned compared=0;auto bare=noBoard.particles();for(size_t i=0;i<bare.size();i++) if(bare[i].material==0 && blockedParticles[i].material==0 && bare[i].id==blockedParticles[i].id){auto a=bare[i].position,b=blockedParticles[i].position;displacement+=std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);++compared;}
    std::printf("board versus absent: mean powder displacement %.5f m, matched %u\n",displacement/std::max(1u,compared),compared);
    auto show=[](const char* name,const screefall::Frame& f){
        std::printf("%s result=%d ticks=%u board_x=%.3f board_z=%.3f speed=%.3f travel=%.3f passed=%u/%u local=%.0f score=%.3f\n",name,int(f.result),f.ticks,f.board.x,f.board.z,f.speed,f.snowTravel,f.snowPast,f.snowCount,f.localSnow,f.score);
    };
    show("sealed",sealed);show("carve",carve);show("brake",brake);show("reset",reset);show("fall",fall);show("bare",noBoard.frame());
    bool ok=carve.snowTravel>sealed.snowTravel+.25f && brake.snowPast>sealed.snowPast+50 &&
        carve.board.x>brake.board.x+1 && reset.ticks==0 && std::abs(reset.snowTravel)<.001f &&
        reset.snowCount==carve.snowCount && carve.result==screefall::Result::Finished && fall.result==screefall::Result::Wipeout && compared==reset.snowCount && displacement/compared>.001f;
    return ok?0:1;
}
