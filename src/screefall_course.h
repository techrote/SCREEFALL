#pragma once
#include <algorithm>
#include <cmath>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include <limits>
#include <locale>
#include <string>
#include <initializer_list>
namespace screefall {
// Crown-template authoring parameters: all distances in metres, depths in grains.
// A disabled draft never changes canonical built-ins.
// Each side's reservoir occupies a bounded subset of the original stock pad.
// Separate longitudinal placements permit a staggered arrival without scripted
// flow or overlapping stock. An optional split sill uses an observed west-stock interlock.
inline constexpr unsigned crownStockColumns=32;
inline constexpr float crownStockPitch=.069f;
inline constexpr unsigned crownEditFields=36;
struct CrownReservoir {
    unsigned first=0,columns=crownStockColumns;
    bool valid() const {
        // Subtraction only after checking first, avoiding unsigned wrap.
        return first<crownStockColumns&&columns>0&&columns<=crownStockColumns-first;
    }
    bool contains(unsigned x) const {return x>=first&&x-first<columns;}
};
struct CourseDraft {
    bool enabled=false;
    float hillX=5.f,hillZ=0.f,hillHeight=0.f;
    float gateX=-3.10f,startX=-2.75f,startZ=-.27f;
    float hazardX=8.f,hazardZ=.8f;
    unsigned hazardRows=0,west=13,east=13;
    float hill2X=10.f,hill2Z=.75f,hill2Height=0.f;
    float hazard2X=11.f,hazard2Z=-.85f; unsigned hazard2Rows=0;
    CrownReservoir westPad{},eastPad{};
    float alternateX=1.05f,alternateZ=-1.77f;
    bool alternateEnabled=false,alternateSelected=false;
    bool splitGate=false;
    float triggerX=-1.1f;
    unsigned triggerCount=40;
    bool finishEnabled=false;
    float finishZ=0.f,finishHalfWidth=.85f;
    // A compact diagonal runnel: the exact bed outside this footprint is untouched.
    float runnelX=7.f,runnelZ=0.f,runnelSweep=.35f;
    float runnelHalfLength=2.5f,runnelHalfWidth=.65f,runnelDepth=0.f;
    float runnelCentre(float x) const {return runnelZ+runnelSweep*(x-runnelX)/runnelHalfLength;}
    float runnelOffset(float x,float z) const {
        if(!enabled||runnelDepth<=0.f)return 0.f;
        const float u=(x-runnelX)/runnelHalfLength;
        if(std::abs(u)>=1.f)return 0.f;
        const float v=(z-runnelCentre(x))/runnelHalfWidth;
        if(std::abs(v)>=1.f)return 0.f;
        const float a=1.f-u*u,b=1.f-v*v;
        return -runnelDepth*a*a*b*b;
    }
    static constexpr float finishPlane=15.1f;
    // Test the actual crossing, not the endpoint of a fast diagonal step.
    bool finishCrossing(float x0,float z0,float x1,float z1,float& crossingZ) const {
        if(!(x0<finishPlane&&x1>=finishPlane))return false;
        crossingZ=z0+(z1-z0)*(finishPlane-x0)/(x1-x0);
        return true;
    }
    bool finishContains(float z) const {return std::abs(z-finishZ)<=finishHalfWidth;}

    bool westTrigger(bool white,float x,float vx) const {
        return enabled&&splitGate&&white&&std::abs(x-triggerX)<.35f&&vx>.5f;
    }
    unsigned eastRelease(unsigned latched,unsigned tick,unsigned observed) const {
        return latched?latched:(enabled&&splitGate&&tick&&observed>=triggerCount?tick:0);
    }
    float launchX() const {return alternateSelected?alternateX:startX;}
    float launchZ() const {return alternateSelected?alternateZ:startZ;}
    bool launchValid(float x,float z) const {
        return std::isfinite(x)&&x>=-2.82f&&x<=1.2f&&x>=gateX+.32f
            &&std::isfinite(z)&&z>=-1.77f&&z<=1.77f;
    }
    bool toggleLaunch() {
        if(!enabled||!alternateEnabled||!valid())return false;
        alternateSelected=!alternateSelected;return true;
    }
    bool valid() const {
        auto in=[](float v,float lo,float hi){return std::isfinite(v)&&v>=lo&&v<=hi;};
        return in(hillX,1,12)&&in(hillZ,-1,1)&&in(hillHeight,-.25f,.45f)
            &&in(gateX,-3.16f,-2.95f)&&launchValid(startX,startZ)
            &&launchValid(alternateX,alternateZ)&&(!alternateSelected||alternateEnabled)
            &&westPad.valid()&&eastPad.valid()
            &&in(finishZ,-1.f,1.f)&&in(finishHalfWidth,.35f,1.25f)&&std::abs(finishZ)+finishHalfWidth<=1.68f
            &&in(runnelX,4.f,11.f)&&in(runnelZ,-.8f,.8f)&&in(runnelSweep,-.8f,.8f)
            &&in(runnelHalfLength,1.5f,4.f)&&in(runnelHalfWidth,.45f,1.f)&&in(runnelDepth,0.f,.35f)
            &&runnelX-runnelHalfLength>=2.f&&runnelX+runnelHalfLength<=14.f
            &&std::abs(runnelZ)+std::abs(runnelSweep)+runnelHalfWidth<=1.65f
            &&in(triggerX,-2.3f,2.f)&&triggerCount>=1&&triggerCount<=128
            &&in(hazardX,3,12)&&in(hazardZ,-1.50f,1.50f)
            &&hazardRows<=5&&west<=18&&east<=18
            &&in(hill2X,1,12)&&in(hill2Z,-1,1)&&in(hill2Height,-.25f,.45f)
            &&in(hazard2X,3,12)&&in(hazard2Z,-1.50f,1.50f)&&hazard2Rows<=5
            &&(!hazardRows||!hazard2Rows||std::abs(hazardX-hazard2X)>=.44f||std::abs(hazardZ-hazard2Z)>=.60f);
    }
    float offset(float x,float z) const {
        if(!enabled)return 0.f;
        float dx=(x-hillX)*1.5f,dz=(z-hillZ)*2.f;
        float dx2=(x-hill2X)*1.5f,dz2=(z-hill2Z)*2.f;
        return hillHeight*std::exp(-(dx*dx+dz*dz))+hill2Height*std::exp(-(dx2*dx2+dz2*dz2))+runnelOffset(x,z);
    }
};
// This is the actual native particle emitter's layout, not a second renderer
// approximation. Preserve canonical loop order and phase-ID sequence exactly.
struct CrownStockCell {float x,z; unsigned row; bool west,grit;};
template<class Emit>
inline void forEachCrownStockCell(unsigned west,unsigned east,const CourseDraft& d,Emit&& emit) {
    const CrownReservoir wp=d.enabled?d.westPad:CrownReservoir{};
    const CrownReservoir ep=d.enabled?d.eastPad:CrownReservoir{};
    for(unsigned ix=0;ix<crownStockColumns;++ix)for(int iz=4;iz<=22;++iz)for(int side:{-1,1}) {
        const auto pad=side<0?wp:ep;
        if(!pad.contains(ix))continue;
        for(unsigned iy=1;iy<=(side<0?west:east);++iy)
            emit(CrownStockCell{-5.38f+ix*crownStockPitch,side*iz*crownStockPitch,iy,
                side<0,iy<=3&&(ix+iz)%3==0});
    }
}
inline bool editCourseField(CourseDraft& result,unsigned field,int direction) {
    if(!result.enabled||!result.valid()||(direction!=1&&direction!=-1))return false;
    CourseDraft d=result;
    auto rows=[&](unsigned& v,unsigned maximum){v=unsigned(std::clamp(int(v)+direction,0,int(maximum)));};
    auto padFirst=[&](CrownReservoir& a){a.first=unsigned(std::clamp(int(a.first)+direction,0,int(crownStockColumns-a.columns)));};
    auto padColumns=[&](CrownReservoir& a){a.columns=unsigned(std::clamp(int(a.columns)+direction,1,int(crownStockColumns-a.first)));};
    switch(field) {
    case 0:d.hillX+=direction*.5f;break;case 1:d.hillZ+=direction*.1f;break;
    case 2:d.hillHeight+=direction*.05f;break;case 3:d.gateX+=direction*.02f;break;
    case 4:d.startX+=direction*.10f;break;case 5:d.startZ+=direction*.10f;break;
    case 6:d.hazardX+=direction*.5f;break;case 7:d.hazardZ+=direction*.10f;break;
    case 8:rows(d.hazardRows,5);break;case 9:rows(d.west,18);break;case 10:rows(d.east,18);break;
    case 11:d.hill2X+=direction*.5f;break;case 12:d.hill2Z+=direction*.1f;break;
    case 13:d.hill2Height+=direction*.05f;break;case 14:d.hazard2X+=direction*.5f;break;
    case 15:d.hazard2Z+=direction*.10f;break;case 16:rows(d.hazard2Rows,5);break;
    case 17:padColumns(d.westPad);break;case 18:padFirst(d.westPad);break;
    case 19:padColumns(d.eastPad);break;case 20:padFirst(d.eastPad);break;
    case 21:d.alternateEnabled=direction>0;if(!d.alternateEnabled)d.alternateSelected=false;break;
    case 22:d.alternateX+=direction*.10f;break;case 23:d.alternateZ+=direction*.10f;break;
    case 24:d.splitGate=direction>0;break;case 25:d.triggerX+=direction*.20f;break;
    case 26:d.triggerCount=unsigned(std::clamp(int(d.triggerCount)+direction*5,1,128));break;
    case 27:d.finishEnabled=direction>0;break;
    case 28:d.finishZ+=direction*.10f;break;
    case 29:d.finishHalfWidth+=direction*.10f;break;
    case 30:d.runnelX+=direction*.5f;break;
    case 31:d.runnelZ+=direction*.10f;break;
    case 32:d.runnelSweep+=direction*.10f;break;
    case 33:d.runnelHalfLength+=direction*.5f;break;
    case 34:d.runnelHalfWidth+=direction*.05f;break;
    case 35:d.runnelDepth+=direction*.05f;break;
    default:return false;
    }
    if(!d.valid())return false;
    result=d;return true;
}
inline bool writeCourse(std::ostream& out,const CourseDraft& d) {
    if(!d.enabled||!d.valid())return false;
    out.imbue(std::locale::classic());
    out<<"SCREEFALL-COURSE 6\n"<<std::setprecision(std::numeric_limits<float>::max_digits10)
       <<d.hillX<<' '<<d.hillZ<<' '<<d.hillHeight<<'\n'
       <<d.gateX<<' '<<d.startX<<' '<<d.startZ<<'\n'
       <<d.hazardX<<' '<<d.hazardZ<<' '<<d.hazardRows<<'\n'
       <<d.west<<' '<<d.east<<'\n'
       <<d.hill2X<<' '<<d.hill2Z<<' '<<d.hill2Height<<'\n'
       <<d.hazard2X<<' '<<d.hazard2Z<<' '<<d.hazard2Rows<<'\n'
       <<d.westPad.first<<' '<<d.westPad.columns<<' '<<d.eastPad.first<<' '<<d.eastPad.columns<<'\n'
       <<d.alternateX<<' '<<d.alternateZ<<' '<<unsigned(d.alternateEnabled)<<' '<<unsigned(d.alternateSelected)<<'\n'
       <<unsigned(d.splitGate)<<' '<<d.triggerX<<' '<<d.triggerCount<<'\n'
       <<unsigned(d.finishEnabled)<<' '<<d.finishZ<<' '<<d.finishHalfWidth<<'\n'
       <<d.runnelX<<' '<<d.runnelZ<<' '<<d.runnelSweep<<' '<<d.runnelHalfLength<<' '
       <<d.runnelHalfWidth<<' '<<d.runnelDepth<<'\n';
    return bool(out);
}
inline bool readCourse(std::istream& in,CourseDraft& result) {
    in.imbue(std::locale::classic());std::string magic,tail;unsigned version;
    CourseDraft d;d.enabled=true;
    if(!(in>>magic>>version)||magic!="SCREEFALL-COURSE"||(version<1||version>6)||
       !(in>>d.hillX>>d.hillZ>>d.hillHeight>>d.gateX>>d.startX>>d.startZ
        >>d.hazardX>>d.hazardZ>>d.hazardRows>>d.west>>d.east))return false;
    if(version>=2&&!(in>>d.hill2X>>d.hill2Z>>d.hill2Height>>d.hazard2X>>d.hazard2Z>>d.hazard2Rows))return false;
    if(version>=3) {
        unsigned enabled,selected;
        if(!(in>>d.westPad.first>>d.westPad.columns>>d.eastPad.first>>d.eastPad.columns
             >>d.alternateX>>d.alternateZ>>enabled>>selected)||enabled>1||selected>1)return false;
        d.alternateEnabled=enabled!=0;d.alternateSelected=selected!=0;
    }
    if(version>=4){unsigned split;
        if(!(in>>split>>d.triggerX>>d.triggerCount)||split>1)return false;
        d.splitGate=split!=0;
    }
    if(version>=5){unsigned finish;
        if(!(in>>finish>>d.finishZ>>d.finishHalfWidth)||finish>1)return false;
        d.finishEnabled=finish!=0;
    }
    if(version>=6&&!(in>>d.runnelX>>d.runnelZ>>d.runnelSweep>>d.runnelHalfLength
                     >>d.runnelHalfWidth>>d.runnelDepth))return false;
    if(!d.valid())return false;
    if(in>>tail)return false;
    if(!in.eof())return false;
    result=d;return true;
}
inline std::filesystem::path crownSlotPath(const std::filesystem::path& base,unsigned slot) {
    if(slot==0)return base;
    return base.parent_path()/(base.stem().wstring()+L"-"+std::to_wstring(slot+1)+base.extension().wstring());
}
// Write the new file beside the old one and replace only after a successful
// complete write. Failed validation/write/rename leaves the old course intact.
inline bool saveCourseFile(const std::filesystem::path& file,const CourseDraft& d) {
    if(!d.enabled||!d.valid())return false;
    std::filesystem::path stage=file;stage+=".tmp";
    {std::ofstream out(stage,std::ios::trunc);
     if(!out||!writeCourse(out,d)){out.close();std::error_code ec;std::filesystem::remove(stage,ec);return false;}
     out.close();
     if(!out){std::error_code ec;std::filesystem::remove(stage,ec);return false;}
    }
    std::error_code ec;std::filesystem::rename(stage,file,ec);
    if(ec){std::error_code discard;std::filesystem::remove(stage,discard);return false;}
    return true;
}
}
