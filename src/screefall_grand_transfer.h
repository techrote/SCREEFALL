#pragma once
#include <cmath>
namespace screefall {
// An optional session-only objective on the existing Grand mountain. The
// only credits are live moving material observations below a grounded riding
// board and an actual deliberate hop/landing counter transition. No motion,
// scoring, gate, stock or save-file change.
struct GrandTransferObservation {
    unsigned tick=0; float x=0,speed=0; bool air=false;
    unsigned hops=0,landings=0,white=0,blue=0,gold=0;
};
enum class GrandTransferStage { White, Hop, Blue, Gold, Finish, Complete, Failed };
class GrandTransfer {
    GrandTransferStage stage_=GrandTransferStage::White;
    unsigned last_=0,lastHops_=0,hopLandingBaseline_=0;
    unsigned whiteTick_=0,hopTick_=0,blueTick_=0,goldTick_=0,finishTick_=0;
    bool seen_=false,landed_=false;
public:
    static constexpr float middleSill=5.30f,lowerSill=13.65f;
    static constexpr unsigned minimumMovingSupport=6;
    GrandTransferStage stage()const{return stage_;}
    unsigned whiteTick()const{return whiteTick_;}
    unsigned hopTick()const{return hopTick_;}
    unsigned blueTick()const{return blueTick_;}
    unsigned goldTick()const{return goldTick_;}
    unsigned finishTick()const{return finishTick_;}
    bool completed()const{return stage_==GrandTransferStage::Complete;}
    void clear(){*this={};}
    void observe(GrandTransferObservation f){
        if(stage_==GrandTransferStage::Complete||stage_==GrandTransferStage::Failed||
           !f.tick||!std::isfinite(f.x)||!std::isfinite(f.speed)||(seen_&&f.tick<=last_))return;
        seen_=true;last_=f.tick;
        const bool newHop=f.hops>lastHops_;
        lastHops_=f.hops;
        const bool moving=!f.air&&f.speed>.35f;
        const bool middle=f.x>=middleSill&&f.x<lowerSill;
        // Ordered physical sectors; riding earlier or later mixed powder
        // is still good ordinary surfing, just not this optional transfer.
        switch(stage_){
        case GrandTransferStage::White:
            if(moving&&f.x<middleSill&&f.white>=minimumMovingSupport){
                whiteTick_=f.tick;stage_=GrandTransferStage::Hop;
            }
            break;
        case GrandTransferStage::Hop:
            if(f.air&&newHop&&middle){
                hopTick_=f.tick;hopLandingBaseline_=f.landings;landed_=false;
                stage_=GrandTransferStage::Blue;
            }
            break;
        case GrandTransferStage::Blue:
            if(!f.air&&f.landings>hopLandingBaseline_)landed_=true;
            if(landed_&&moving&&middle&&f.blue>=minimumMovingSupport){
                blueTick_=f.tick;stage_=GrandTransferStage::Gold;
            }
            break;
        case GrandTransferStage::Gold:
            if(moving&&f.x>=lowerSill&&f.gold>=minimumMovingSupport){
                goldTick_=f.tick;stage_=GrandTransferStage::Finish;
            }
            break;
        default:break;
        }
    }
    void terminal(unsigned tick,bool intactFinish){
        if(stage_==GrandTransferStage::Complete||stage_==GrandTransferStage::Failed||!tick||tick<last_)return;
        if(intactFinish&&stage_==GrandTransferStage::Finish){stage_=GrandTransferStage::Complete;finishTick_=tick;}
        else stage_=GrandTransferStage::Failed;
    }
};
}
