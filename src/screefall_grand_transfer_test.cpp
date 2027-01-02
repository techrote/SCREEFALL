#include "screefall_grand_transfer.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace screefall;
static void require(bool b,const char* what){if(!b)throw std::runtime_error(what);}
int main(int argc,char** argv)try{
 // This is an existing actual sparse GPU witness receipt; not constructed
 // Frames, a simulated route replay, or a replacement for new native proof.
 require(argc==2,"expected actual archived apron trace path");
 std::ifstream in(argv[1]);require(bool(in),"open archived native receipt");
 std::vector<GrandTransferObservation> trace;std::string line;
 unsigned terminalTick=0;int terminalState=-1,loss=-1;
 while(std::getline(in,line)){
   GrandTransferObservation f;float z=0;int air=0;
   if(std::sscanf(line.c_str(),"APRON t=%u x=%f z=%f speed=%f air=%d hops=%u land=%u support=%u/%u/%u",
        &f.tick,&f.x,&z,&f.speed,&air,&f.hops,&f.landings,&f.white,&f.blue,&f.gold)==10){
       f.air=air!=0;trace.push_back(f);
   }else if(std::sscanf(line.c_str(),"APRON result=%d loss=%d ticks=%u",&terminalState,&loss,&terminalTick)==3){}
 }
 require(trace.size()==15&&terminalTick==581&&terminalState==2&&loss==0,"actual witness identity");
 GrandTransfer objective;
 for(const auto& f:trace){
     objective.observe(f);
     if(f.tick==81)require(objective.stage()==GrandTransferStage::White,"actual stationary white sample not credited");
     if(f.tick==201)require(objective.stage()==GrandTransferStage::Hop,"actual moving white support accepted");
     if(f.tick==361)require(objective.stage()==GrandTransferStage::Blue&&!objective.blueTick(),"actual airborne blue support not credited");
     if(f.tick==401)require(objective.stage()==GrandTransferStage::Gold,"actual landed blue support accepted");
     if(f.tick==481)require(objective.stage()==GrandTransferStage::Finish,"actual moving gold support accepted");
 }
 require(!objective.completed(),"without terminal receipt, no completion");
 objective.terminal(terminalTick,terminalState==2&&loss==0);
 require(objective.completed()&&objective.whiteTick()==201&&objective.hopTick()==361&&objective.blueTick()==401&&
      objective.goldTick()==481&&objective.finishTick()==581,"exact native receipt derived milestones");
 // Use strict subsets of the same measured trace, not synthesized support.
 for(unsigned omitted:{201u,361u,401u,481u}){
   GrandTransfer incomplete;
   for(const auto& f:trace){
     // Drop entire required physical condition from retained measurements.
     if(omitted==201&&f.tick<321&&f.white>=6)continue;
     if(omitted==201&&f.tick==321)continue;
     if(omitted==361&&f.air)continue;
     if(omitted==401&&f.tick>=401&&f.tick<=441)continue;
     if(omitted==481&&f.tick>=481)continue;
     incomplete.observe(f);
   }
   incomplete.terminal(terminalTick,true);
   require(!incomplete.completed(),"missing required physical observation cannot earn completion");
 }
 // An actual stale airborne observation cannot change already grounded
 // stage, and reset never preserves credit from a different attempt.
 objective.observe(trace[9]);require(objective.completed(),"terminal frozen");
 objective.clear();require(objective.stage()==GrandTransferStage::White&&!objective.whiteTick(),"retry clears objective");
 std::cout<<"Grand Triple Transfer actual archived sparse apron receipt: white 201, deliberate air 361, blue landed 401, gold 481, intact finish 581; omission and reset controls passed. Actual new live native integration pending.\n";
 return 0;
}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
