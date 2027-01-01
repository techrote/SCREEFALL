#pragma once
#include "sim.h"
#include "screefall_course.h"
#include "screefall_motion.h"
namespace screefall {
enum class Course { SlateBowl, RidgeChute, Whiteout, WhiteoutXL, BlackNeedle, RiftCrossing, CrownBasin, WhiteoutGrand };
enum class Result { Ready, Riding, Finished, Wipeout, MissedFinish };
enum class LossCause { None, SideBoundary, RockImpact, HardLanding, UphillBoundary, FinishAperture };
// Authored crown stock depths, in native grain rows. Other courses remain unchanged.
struct CrownStock { unsigned west=13,east=13; };
inline unsigned nextStockDepth(unsigned n){return n==13?18:n==18?0:n==0?4:n==4?8:13;}
struct Input { float steer=0; bool brake=false; bool hop=false; bool flat=false; bool straighten=false; bool brace=false; };
struct Frame {
    Result result=Result::Ready;
    LossCause lossCause=LossCause::None;
    Vec3 board{};
    float speed=0, lateral=0, snowTravel=0, localSnow=0, score=0;
    float finishCrossingZ=0;
    float support=0, flow=0, drift=0, edge=1, vertical=0;
    bool airborne=false, braced=false; unsigned hops=0, landings=0, hardLandings=0, unplannedAir=0;
    float landingClosing=0, landingSlip=0, contactHeight=0; unsigned landingSamples=0;
    // Measured observations and separate new-profile controller state.
    float planarSpeed=0, heading=0, slip=0, carrierX=0, carrierZ=0;
    unsigned leftSupport=0,rightSupport=0; float supportGrip=1.f;
    unsigned supportSamples=0, movingPowder=0, sampledTotal=0, authoredFree=0, authoredPinned=0;
    // Local underside velocity is distinct from the broad surrounding snow cloud.
    float supportFlow=0,supportDrift=0; unsigned carrierSamples=0;
    unsigned solverAwake=0, solverSubsteps=0;
    float stepCallMs=0, snapshotMs=0, sampleMs=0, solverGpuMs=0;
    bool solverStatsAvailable=false;
    unsigned upperMovingSupport=0, lowerMovingSupport=0, gritMovingSupport=0;
    unsigned ticks=0, snowPast=0, snowCount=0, secondRelease=0, thirdRelease=0, triggerStock=0;
};
inline bool powderMaterial(unsigned m) { return m==0||m==6||m==7; }
// A rock can only affect the current board within the original strict hit box.
// Evaluate the expensive analytic/authored ground function only inside it.
template<class Ground>
inline bool rockImpact(const std::vector<ParticleSample>& particles,Vec3 board,
                       unsigned rockMaterial,Ground&& ground){
    for(const auto& grain:particles)if(grain.material==rockMaterial&&
        std::abs(grain.position.x-board.x)<.20f&&
        std::abs(grain.position.z-board.z)<.14f&&
        std::abs(grain.position.y-board.y)<.10f&&
        grain.position.y>ground(grain.position.x,grain.position.z)+.05f)return true;
    return false;
}
float terrain(float x,float z,Course course=Course::SlateBowl);
float courseStart(Course course); float courseFinish(Course course); float courseWidth(Course course);
float needleChannel(float x);
// Pure authored geometry builder: takes a validated draft, no GPU work or state.
Scene makeScene(bool withBoard,Course course,Profile profile,bool shoulderStart,CrownStock stock,const CourseDraft& draft);
class Ride {
    Course course_;
    Profile profile_;
    CarveMotion carve_{};
    unsigned authoredPinned_=0;
    CrownStock stock_{};
    CourseDraft draft_{};
    Scene scene_;
    Sim sim_;
    Frame f_;
    std::vector<ParticleSample> particles_;
    float startMean_=0; bool feedback_=true, withBoard_=true, shoulderStart_=false;
    void sample();
public:
    explicit Ride(bool withBoard=true,bool feedback=true,Course course=Course::SlateBowl,Profile profile=Profile::Reference,bool shoulderStart=false,CrownStock stock={},CourseDraft draft={});
    Course course() const {return course_;}
    Profile profile() const {return profile_;}
    bool shoulderStart() const {return shoulderStart_;}
    CrownStock crownStock() const {return stock_;}
    bool setCrownStock(CrownStock stock);
    const CourseDraft& draft() const {return draft_;}
    float ground(float x,float z) const;
    bool setDraft(CourseDraft draft);
    void selectProfile(Profile profile);
    void reset();
    void drop();
    void advance(Input input={});
    const Frame& frame() const {return f_;}
    const Scene& scene() const {return scene_;}
    const std::vector<ParticleSample>& particles() const {return particles_;}
};
}
