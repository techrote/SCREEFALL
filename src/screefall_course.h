#pragma once
#include <algorithm>
#include <cmath>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <limits>
#include <locale>
namespace screefall {
// Crown-template authoring parameters: all distances in metres, depths in grains.
// A disabled draft never changes canonical built-ins.
struct CourseDraft {
    bool enabled=false;
    float hillX=5.f,hillZ=0.f,hillHeight=0.f;
    float gateX=-3.10f,startX=-2.75f,startZ=-.27f;
    float hazardX=8.f,hazardZ=.8f;
    unsigned hazardRows=0,west=13,east=13;
    bool valid() const {
        auto in=[](float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi;};
        return in(hillX,1,12)&&in(hillZ,-1,1)&&in(hillHeight,-.25f,.45f)
            &&in(gateX,-3.16f,-2.95f)&&in(startX,-2.82f,1.2f)&&startX>=gateX+.32f
            &&in(startZ,-1.6f,1.6f)&&in(hazardX,3,12)&&in(hazardZ,-1.50f,1.50f)
            &&hazardRows<=5&&west<=18&&east<=18;
    }
    float offset(float x,float z) const {
        if(!enabled)return 0.f;
        float dx=(x-hillX)*1.5f,dz=(z-hillZ)*2.f;
        return hillHeight*std::exp(-(dx*dx+dz*dz));
    }
};
inline bool writeCourse(std::ostream& out,const CourseDraft& d) {
    if(!d.enabled||!d.valid())return false;
    out.imbue(std::locale::classic());
    out<<"SCREEFALL-COURSE 1\n"<<std::setprecision(std::numeric_limits<float>::max_digits10)
       <<d.hillX<<' '<<d.hillZ<<' '<<d.hillHeight<<'\n'
       <<d.gateX<<' '<<d.startX<<' '<<d.startZ<<'\n'
       <<d.hazardX<<' '<<d.hazardZ<<' '<<d.hazardRows<<'\n'
       <<d.west<<' '<<d.east<<'\n';
    return bool(out);
}
inline bool readCourse(std::istream& in,CourseDraft& result) {
    in.imbue(std::locale::classic());std::string magic,tail;unsigned version;
    CourseDraft d;d.enabled=true;
    if(!(in>>magic>>version)||magic!="SCREEFALL-COURSE"||version!=1||
       !(in>>d.hillX>>d.hillZ>>d.hillHeight>>d.gateX>>d.startX>>d.startZ
        >>d.hazardX>>d.hazardZ>>d.hazardRows>>d.west>>d.east)||!d.valid())return false;
    if(in>>tail)return false;
    if(!in.eof())return false;
    result=d;return true;
}
}
