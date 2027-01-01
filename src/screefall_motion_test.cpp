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
 expect(footprintWing(Profile::TwinRunner,0,0,0)==0&&footprintWing(Profile::TwinRunner,0,-.138f,0)==-1&&footprintWing(Profile::TwinRunner,0,.138f,0)==1,"twin runners exclude center and count each rail");
 expect(footprintWing(Profile::TwinRunner,-.138f,0,1.5707963f)==1&&footprintWing(Profile::TwinRunner,0,.138f,1.5707963f)==0,"runner footprint rotates with yaw");
 expect(footprintWing(Profile::DeepSled,0,0,0)==1&&footprintWing(Profile::DeepSled,0,.27f,0)==1&&footprintWing(Profile::DeepSled,0,.34f,0)==0,"sled broad contiguous footprint");
 expect(near(runnerGrip(8,8),1)&&near(runnerGrip(8,0),.60f)&&near(runnerGrip(0,0),1),"actual one-rail powder reduces grip; dry slope unchanged");
 auto twins=advanceCarve(side,flatGround,{},twinRunnerTuning),sled=advanceCarve(side,flatGround,{},deepSledTuning);
 expect(std::abs(twins.slip)<std::abs(edged.slip)&&std::abs(sled.slip)>std::abs(twins.slip),"twin runner greater edge bite than broad sled");
 auto twinTurn=advanceCarve(start,flatGround,{1},twinRunnerTuning),sledTurn=advanceCarve(start,flatGround,{1},deepSledTuning);
 expect(twinTurn.heading>sledTurn.heading,"broad sled turns more slowly");
 // Focused recovery stance comparisons use the same ground and sampled
 // carrier for both commands. No route replay or synthetic score award.
 const CarveCommand brace{0,false,false,false,true};
 for(auto p:{Profile::FlowCarve,Profile::Skimmer,Profile::TwinRunner,Profile::DeepSled}){
  const auto tune=tuningFor(p); auto normal=side, recovered=side;float normalDrift=0,braceDrift=0;
  for(int i=0;i<30;++i){
   const auto previous=recovered;
   normal=advanceCarve(normal,flatGround,{},tune);
   recovered=advanceCarve(recovered,flatGround,brace,tune);
   normalDrift+=normal.z*carveDt;braceDrift+=recovered.z*carveDt;
   expect(carveSpeed(recovered)<=carveSpeed(previous)+.00001f&&recovered.z>=0.f,
          "brace removes energy without reversing relative lateral motion");
  }
  std::printf("BRACE profile=%u ordinary drift=%.4f brace drift=%.4f ordinary speed=%.4f brace speed=%.4f\n",unsigned(p),normalDrift,braceDrift,carveSpeed(normal),carveSpeed(recovered));
  expect(braceDrift<normalDrift*.70f&&carveSpeed(recovered)<carveSpeed(normal),"all modern rigs reduce lateral drift at speed cost");
  auto overrideFlat=advanceCarve(side,flatGround,{0,false,true,false,true},tune);
  auto edgeBrace=advanceCarve(side,flatGround,brace,tune);
  expect(near(overrideFlat.x,edgeBrace.x)&&near(overrideFlat.z,edgeBrace.z),"brace explicitly overrides flat edge");
  auto airBrace=advanceCarve(start,air,{1,true,true,false,true},tune),airBase=advanceCarve(start,air,{1,true,true,false},tune);
  expect(near(airBrace.x,airBase.x)&&near(airBrace.z,airBase.z)&&near(airBrace.heading,airBase.heading),"airborne brace is no-op");
  auto sameCarrier=advanceCarve(matched,realCarrier,brace,tune);
  expect(near(sameCarrier.x,matched.x)&&near(sameCarrier.z,matched.z),"brace cannot erase matched moving carrier");
  auto noCarrier=advanceCarve({},falseCarrier,brace,tune);
  expect(near(noCarrier.x,0)&&near(noCarrier.z,0)&&near(noCarrier.carrierX,0),"unsupported moving powder cannot propel braced board");
  auto turn=advanceCarve(side,flatGround,{1},tune),braceTurn=advanceCarve(side,flatGround,{1,false,false,false,true},tune);
  expect(braceTurn.heading>0&&braceTurn.heading<turn.heading,"brace trades turn authority without steering for the player");
  auto brakeBrace=advanceCarve(side,flatGround,{0,true,false,false,true},tune);
  auto strongerEdge=advanceCarve(side,flatGround,brace,tune);
  expect(carveSpeed(brakeBrace)<=carveSpeed(strongerEdge),"S remains stronger braking while E sharpens the edge");
  auto ordinaryAfter=advanceCarve(recovered,flatGround,{},tune),released=advanceCarve(recovered,flatGround,{0,false,false,false,false},tune);
  expect(near(ordinaryAfter.x,released.x)&&near(ordinaryAfter.z,released.z),"release immediately restores ordinary control");
 }
 std::printf("carve motion: %u checks, %u failures\n",tests,bad);
 return bad?1:0;
}
