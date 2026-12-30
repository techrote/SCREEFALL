#pragma once
#include "sim.h"
namespace screefall {
enum class Course { SlateBowl, RidgeChute, Whiteout };
enum class Result { Ready, Riding, Finished, Wipeout };
struct Input { float steer=0; bool brake=false; bool hop=false; };
struct Frame {
    Result result=Result::Ready;
    Vec3 board{};
    float speed=0, lateral=0, snowTravel=0, localSnow=0, score=0;
    float support=0, flow=0, drift=0, edge=1, vertical=0;
    bool airborne=false; unsigned hops=0, landings=0;
    unsigned ticks=0, snowPast=0, snowCount=0, secondRelease=0;
};
float terrain(float x,float z,Course course=Course::SlateBowl);
float courseStart(Course course); float courseFinish(Course course); float courseWidth(Course course);
class Ride {
    Course course_;
    Scene scene_;
    Sim sim_;
    Frame f_;
    std::vector<ParticleSample> particles_;
    float startMean_=0; bool feedback_=true;
    void sample();
public:
    explicit Ride(bool withBoard=true,bool feedback=true,Course course=Course::SlateBowl);
    Course course() const {return course_;}
    void reset();
    void drop();
    void advance(Input input={});
    const Frame& frame() const {return f_;}
    const Scene& scene() const {return scene_;}
    const std::vector<ParticleSample>& particles() const {return particles_;}
};
}
