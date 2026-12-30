#include "screefall_motion.h"
#include <algorithm>
#include <cstdio>
#include <cmath>
using namespace screefall;
int main(){
 unsigned tests=0,bad=0;
 auto expect=[&](bool yes,const char* name){++tests;if(!yes){++bad;std::printf("FAIL: %s\n",name);}};
 auto near=[](float a,float b){return std::abs(a-b)<.00001f;};
 CarveMotion start{2.f,.8f,.45f};
 CarveSurface air{false,.5f,.3f,1.f,4.f,-3.f,1.f,40};
 auto flying=advanceCarve(start,air,{1,true,true,false});
 expect(near(flying.x,start.x)&&near(flying.z,start.z),"air preserves horizontal momentum despite artificial distant powder and brake");
 expect(flying.heading>start.heading&&flying.carrierX==0&&flying.carrierZ==0,"air can rotate stance without carrier velocity");
 CarveSurface firm{true,.34f,0,0,0,0,1,0};
 auto rolling=advanceCarve({},firm,{});
 expect(rolling.x>.04f&&rolling.z==0,"bank tangent accelerates downhill without steering thrust");
 CarveSurface flatGround{true,0,0,0,0,0,1,0};
 CarveMotion side{1.f,2.f,0.f};
 auto edged=advanceCarve(side,flatGround,{});
 auto slipping=advanceCarve(side,flatGround,{0,false,true,false});
 expect(std::abs(edged.slip)<std::abs(slipping.slip),"flat edge permits sideslip; cutting edge removes more cross velocity");
 expect(carveSpeed(edged)<=carveSpeed(side)&&carveSpeed(slipping)<=carveSpeed(side),"dry friction cannot create energy");
 auto braking=advanceCarve(side,flatGround,{0,true,false,false});
 expect(carveSpeed(braking)<carveSpeed(edged),"brake genuinely decelerates relative to fixed ground");
 CarveSurface falseCarrier{true,0,0,1,4.f,3.f,1,5};
 CarveSurface realCarrier=falseCarrier;realCarrier.supportSamples=6;
 auto noCarry=advanceCarve({},falseCarrier,{});
 auto carry=advanceCarve({},realCarrier,{});
 expect(noCarry.carrierX==0&&near(noCarry.x,0)&&near(noCarry.z,0),"near flow alone is not support");
 expect(carry.carrierX>3&&carry.carrierZ>2&&carry.x>0&&carry.x<.1f&&carry.z>0&&carry.z<.3f,"supported flow entrains gradually, without teleporting to carrier velocity");
 CarveMotion matched{3.4f,2.55f,0.f};
 auto transported=advanceCarve(matched,realCarrier,{0,true,false,false});
 expect(near(transported.x,matched.x)&&near(transported.z,matched.z),"brake cannot erase actual carrier velocity when relative speed is zero");
 auto hop=advanceCarve(transported,air,{0,true,false,false});
 expect(near(hop.x,transported.x)&&near(hop.z,transported.z),"departure retains acquired momentum exactly, no double carrier boost");
 auto v=start;
 for(int i=0;i<180;++i)v=advanceCarve(v,flatGround,{1});
 expect(v.heading>1.2f&&v.heading<=1.23f,"heading turn bounded");
 for(int i=0;i<180;++i)v=advanceCarve(v,flatGround,{0,false,false,true});
 expect(near(v.heading,0),"straighten is bounded continuous heading return");
 auto sk=advanceCarve(side,flatGround,{},skimmerTuning);
 expect(carveSpeed(sk)>carveSpeed(edged)&&std::abs(sk.slip)>std::abs(edged.slip),"skimmer retains more speed and lateral drift"); 
 auto skAir=advanceCarve(start,air,{1,true,true,false},skimmerTuning);
 expect(skAir.heading>flying.heading&&near(skAir.x,start.x)&&near(skAir.z,start.z),"skimmer faster air yaw, no free air propulsion");
 expect(!skimmerHardLanding(2.f,.4f)&&skimmerHardLanding(5.8f,0)&&skimmerHardLanding(2.f,2.f)&&!skimmerHardLanding(.3f,2.f),"hard landing classification distinguishes aligned and sideways high impacts");
 std::printf("carve motion: %u checks, %u failures\n",tests,bad);
 return bad?1:0;
}
