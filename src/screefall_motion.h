#pragma once
// A game controller, not a rigid-body solve. All quantities are metres, seconds,
// radians and m/s. Surface estimates are supplied by the actual native snapshot.
#include <algorithm>
#include <cmath>

namespace screefall {
enum class Profile { Reference, FlowCarve, Skimmer };

struct CarveMotion {
    float x=0, z=0, heading=0, slip=0, carrierX=0, carrierZ=0;
};
struct CarveSurface {
    bool grounded=true;
    float gradeX=0, gradeZ=0, powder=0, flowX=0, flowZ=0, bite=1;
    unsigned supportSamples=0;
};
struct CarveCommand {
    float steer=0;
    bool brake=false, flat=false, straighten=false;
};
struct CarveTuning {float turn=1.9f, airTurn=.8f, lateral=5.2f, drag=.24f, flatDrag=.13f, powderDrag=.48f, brake=6.5f;};
inline constexpr CarveTuning skimmerTuning{2.45f,1.35f,3.15f,.13f,.055f,.27f,4.6f};
// Positive speed means closing onto the estimated moving support. Side slip is board-relative.
inline bool skimmerHardLanding(float closing,float slip){return closing>5.3f || (closing>1.2f&&std::abs(slip)>1.6f);}
inline constexpr float carveDt=1.f/60.f;
inline float carveSpeed(const CarveMotion& v) { return std::hypot(v.x,v.z); }
inline CarveMotion advanceCarve(CarveMotion v, const CarveSurface& s, CarveCommand c, CarveTuning tune={}) {
    constexpr float dt=carveDt;
    const float bite=std::clamp(s.bite,.15f,1.15f);
    c.steer=std::clamp(c.steer,-1.f,1.f);
    const float headingRate=s.grounded?tune.turn*(c.flat?.66f:bite):tune.airTurn;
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
    const float lateralRate=(c.flat?.48f:tune.lateral*bite);
    const float removed=side*std::clamp(lateralRate*dt,0.f,1.f);
    rx+=hz*removed;
    rz-=hx*removed;
    const float relative=std::hypot(rx,rz);
    // Brake attenuates RELATIVE speed: a stopped board can still be carried
    // by a moving mass. No direct thrust or repeated carrier injection.
    const float friction=(c.flat?tune.flatDrag:tune.drag)+tune.powderDrag*std::clamp(s.powder,0.f,1.f);
    const float drag=(friction*relative+(c.brake?tune.brake:0.f))*dt;
    const float retain=relative>.0001f?std::max(0.f,relative-drag)/relative:0.f;
    v.x=v.carrierX+rx*retain;
    v.z=v.carrierZ+rz*retain;
    v.slip=(-hz*rx+hx*rz)*retain;
    return v;
}
}
