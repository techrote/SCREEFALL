#pragma once
// A game controller, not a rigid-body solve. All quantities are metres, seconds,
// radians and m/s. Surface estimates are supplied by the actual native snapshot.
#include <algorithm>
#include <cmath>

namespace screefall {
enum class Profile { Reference, FlowCarve, Skimmer, TwinRunner, DeepSled };

struct CarveMotion {
    float x=0, z=0, heading=0, slip=0, carrierX=0, carrierZ=0;
};
// Accumulate only finite samples from the actual accepted support footprint.
struct SupportVelocity {
    float x=0,z=0; unsigned count=0;
    void add(float vx,float vz) {
        if(!std::isfinite(vx)||!std::isfinite(vz))return;
        x+=vx;z+=vz;++count;
    }
    float meanX() const {return count>=6?x/count:0.f;}
    float meanZ() const {return count>=6?z/count:0.f;}
};
struct CarveSurface {
    bool grounded=true;
    float gradeX=0, gradeZ=0, powder=0, flowX=0, flowZ=0, bite=1;
    unsigned supportSamples=0;
};
struct CarveCommand {
    float steer=0;
    bool brake=false, flat=false, straighten=false, brace=false;
};
struct CarveTuning {float turn=1.9f, airTurn=.8f, lateral=5.2f, drag=.24f, flatDrag=.13f, powderDrag=.48f, brake=6.5f;};
inline constexpr CarveTuning skimmerTuning{2.45f,1.35f,3.15f,.13f,.055f,.27f,4.6f};
inline constexpr CarveTuning twinRunnerTuning{1.65f,.72f,7.8f,.21f,.095f,.50f,7.1f};
inline constexpr CarveTuning deepSledTuning{1.05f,.45f,3.8f,.34f,.16f,.72f,5.2f};
inline bool broadFootprint(Profile p) {return p==Profile::TwinRunner||p==Profile::DeepSled;}
// Positive local z is right. Actual supporting grains are sampled in yaw-aligned
// board coordinates. Twin runners leave a center gap; sled spans full width.
inline int footprintWing(Profile p,float x,float z,float heading) {
    const float hx=std::cos(heading),hz=std::sin(heading);
    const float along=hx*x+hz*z,across=-hz*x+hx*z;
    if(p==Profile::TwinRunner){
        if(std::abs(along)>.32f||std::abs(std::abs(across)-.138f)>.075f)return 0;
    }else if(p==Profile::DeepSled){
        if(std::abs(along)>.26f||std::abs(across)>.31f)return 0;
    }else return 0;
    return across<0?-1:1;
}
inline float runnerGrip(unsigned left,unsigned right) {
    const unsigned total=left+right;
    if(total<6)return 1.f; // dry hard-slope baseline, rather than phantom powder
    return .60f+.40f*(2.f*float(std::min(left,right))/float(total));
}
inline CarveTuning tuningFor(Profile p){
    switch(p){case Profile::Skimmer:return skimmerTuning;case Profile::TwinRunner:return twinRunnerTuning;
    case Profile::DeepSled:return deepSledTuning;default:return {};}
}
// Positive speed means closing onto the estimated moving support. Side slip is board-relative.
inline bool skimmerHardLanding(float closing,float slip){return closing>5.3f || (closing>1.2f&&std::abs(slip)>1.6f);}
inline constexpr float carveDt=1.f/60.f;
inline float carveSpeed(const CarveMotion& v) { return std::hypot(v.x,v.z); }
inline CarveMotion advanceCarve(CarveMotion v, const CarveSurface& s, CarveCommand c, CarveTuning tune={}) {
    constexpr float dt=carveDt;
    const float bite=std::clamp(s.bite,.15f,1.15f);
    c.steer=std::clamp(c.steer,-1.f,1.f);
    // Emergency edge brace is a held, ground-only recovery stance. It
    // sacrifices speed and turning authority rather than creating a steering impulse.
    const bool brace=c.brace&&s.grounded;
    if(brace)c.flat=false; // explicit edge set wins over released-edge sideslip
    const float headingRate=s.grounded?tune.turn*(c.flat?.66f:bite)*(brace?.70f:1.f):tune.airTurn;
    if(c.straighten&&std::abs(c.steer)<.01f)
        v.heading-=std::clamp(v.heading,-headingRate*dt,headingRate*dt);
    else
        v.heading=std::clamp(v.heading+c.steer*headingRate*dt,-1.23f,1.23f);
    v.carrierX=v.carrierZ=0;
    const float hx=std::cos(v.heading), hz=std::sin(v.heading);
    // On airborne ticks, keep horizontal momentum; rotate stance, not velocity.
    // A departed powder sample cannot add carrier velocity (including on hop).
    if(!s.grounded) {
        v.slip=-hz*v.x+hx*v.z;
        return v;
    }
    const float gradeX=std::clamp(s.gradeX,-1.5f,1.5f);
    const float gradeZ=std::clamp(s.gradeZ,-1.5f,1.5f);
    // Horizontal component of gravity tangent to the analytic surface.
    const float gravity=9.81f/(1.f+gradeX*gradeX+gradeZ*gradeZ);
    v.x+=gradeX*gravity*dt;
    v.z+=gradeZ*gravity*dt;
    // Only a neighborhood with supporting grains may act as a carrier.
    // This is a conservative local velocity estimate, not a reaction force.
    const float confidence=s.supportSamples>=6?std::clamp(s.powder,0.f,1.f)*.85f:0.f;
    v.carrierX=std::clamp(s.flowX,-5.f,5.f)*confidence;
    v.carrierZ=std::clamp(s.flowZ,-5.f,5.f)*confidence;
    float rx=v.x-v.carrierX, rz=v.z-v.carrierZ;
    const float side=-hz*rx+hx*rz;
    // Edge friction removes only a bounded lateral slip component in the
    // board-relative frame; a released edge permits a deliberate sideslip.
    const float lateralRate=(c.flat?.48f:tune.lateral*bite*(brace?1.85f:1.f));
    const float removed=side*std::clamp(lateralRate*dt,0.f,1.f);
    rx+=hz*removed;
    rz-=hx*removed;
    const float relative=std::hypot(rx,rz);
    // Brake attenuates RELATIVE speed: a stopped board can still be carried
    // by a moving mass. No direct thrust or repeated carrier injection.
    const float friction=(c.flat?tune.flatDrag:tune.drag)+tune.powderDrag*std::clamp(s.powder,0.f,1.f);
    // Brace braking is tied to surface bite and never piles onto full braking.
    // Like the existing brake, it attenuates only speed relative to the carrier.
    const float brakeRate=std::max(c.brake?tune.brake:0.f,brace?.42f*tune.brake*bite:0.f);
    const float drag=(friction*relative+brakeRate)*dt;
    const float retain=relative>.0001f?std::max(0.f,relative-drag)/relative:0.f;
    v.x=v.carrierX+rx*retain;
    v.z=v.carrierZ+rz*retain;
    v.slip=(-hz*rx+hx*rz)*retain;
    return v;
}
}
