#pragma once
#include "screefall.h"
#include <utility>
namespace screefall {
enum class TrailContact { Firm, Flow, Air };
struct TrailPoint { Vec3 pos{}; unsigned tick=0; TrailContact contact=TrailContact::Firm; };
struct TrailAttempt {
    std::vector<TrailPoint> points;
    Result end=Result::Riding;
    LossCause cause=LossCause::None;
    bool truncated=false;
};
// Read-only session trail of real observed board states. Nothing in this
// object controls a Ride, its score, or the native granular simulation.
class RetryTrail {
    TrailAttempt current_, previous_;
    unsigned lastTick_=0;
    bool observed_=false;
public:
    static constexpr size_t capacity=1800;
    static constexpr unsigned stride=6;
    void observe(const Frame& f,bool surfing){
        if(f.result==Result::Ready||current_.end!=Result::Riding)return;
        if(observed_&&f.ticks<=lastTick_)return;
        const auto p=f.board;
        if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z))return;
        observed_=true;lastTick_=f.ticks;
        const TrailContact contact=f.airborne?TrailContact::Air:surfing?TrailContact::Flow:TrailContact::Firm;
        const bool terminal=f.result!=Result::Riding;
        auto& a=current_;
        if(a.points.empty()||terminal||contact!=a.points.back().contact||f.ticks-a.points.back().tick>=stride){
            if(a.points.size()<capacity)a.points.push_back({p,f.ticks,contact});
            else a.truncated=true;
        }
        if(terminal){a.end=f.result;a.cause=f.lossCause;}
    }
    void retry(){
        if(current_.points.size()>=2)previous_=std::move(current_);
        current_={};observed_=false;lastTick_=0;
    }
    void clear(){current_={};previous_={};observed_=false;lastTick_=0;}
    const TrailAttempt& previous()const{return previous_;}
    const TrailAttempt& current()const{return current_;}
    bool available()const{return previous_.points.size()>=2;}
};
}
