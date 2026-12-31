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
    float hill2X=10.f,hill2Z=.75f,hill2Height=0.f;
    float hazard2X=11.f,hazard2Z=-.85f; unsigned hazard2Rows=0;
    bool valid() const {
        auto in=[](float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi;};
        return in(hillX,1,12)&&in(hillZ,-1,1)&&in(hillHeight,-.25f,.45f)
            &&in(gateX,-3.16f,-2.95f)&&in(startX,-2.82f,1.2f)&&startX>=gateX+.32f
            &&in(startZ,-1.77f,1.77f)&&in(hazardX,3,12)&&in(hazardZ,-1.50f,1.50f)
            &&hazardRows<=5&&west<=18&&east<=18
            &&in(hill2X,1,12)&&in(hill2Z,-1,1)&&in(hill2Height,-.25f,.45f)
            &&in(hazard2X,3,12)&&in(hazard2Z,-1.50f,1.50f)&&hazard2Rows<=5
            &&(!hazardRows||!hazard2Rows||std::abs(hazardX-hazard2X)>=.44f||std::abs(hazardZ-hazard2Z)>=.60f);
    }
    float offset(float x,float z) const {
        if(!enabled)return 0.f;
        float dx=(x-hillX)*1.5f,dz=(z-hillZ)*2.f;
        float dx2=(x-hill2X)*1.5f,dz2=(z-hill2Z)*2.f;
        return hillHeight*std::exp(-(dx*dx+dz*dz))+hill2Height*std::exp(-(dx2*dx2+dz2*dz2));
    }
};
inline bool writeCourse(std::ostream& out,const CourseDraft& d) {
    if(!d.enabled||!d.valid())return false;
    out.imbue(std::locale::classic());
    out<<"SCREEFALL-COURSE 2\n"<<std::setprecision(std::numeric_limits<float>::max_digits10)
       <<d.hillX<<' '<<d.hillZ<<' '<<d.hillHeight<<'\n'
       <<d.gateX<<' '<<d.startX<<' '<<d.startZ<<'\n'
       <<d.hazardX<<' '<<d.hazardZ<<' '<<d.hazardRows<<'\n'
       <<d.west<<' '<<d.east<<'\n'
       <<d.hill2X<<' '<<d.hill2Z<<' '<<d.hill2Height<<'\n'
       <<d.hazard2X<<' '<<d.hazard2Z<<' '<<d.hazard2Rows<<'\n';
    return bool(out);
}
inline bool readCourse(std::istream& in,CourseDraft& result) {
    in.imbue(std::locale::classic());std::string magic,tail;unsigned version;
    CourseDraft d;d.enabled=true;
    if(!(in>>magic>>version)||magic!="SCREEFALL-COURSE"||(version!=1&&version!=2)||
       !(in>>d.hillX>>d.hillZ>>d.hillHeight>>d.gateX>>d.startX>>d.startZ
        >>d.hazardX>>d.hazardZ>>d.hazardRows>>d.west>>d.east))return false;
    if(version==2&&!(in>>d.hill2X>>d.hill2Z>>d.hill2Height>>d.hazard2X>>d.hazard2Z>>d.hazard2Rows))return false;
    if(!d.valid())return false;
    if(in>>tail)return false;
    if(!in.eof())return false;
    result=d;return true;
}
}
