#include "screefall_motion.h"
#include <cstdio>
#include <limits>
using namespace screefall;
int main(){
    unsigned fail=0, checks=0;
    auto check=[&](bool ok,const char* s){++checks;if(!ok)++fail;std::printf("%s %s\n",ok?"PASS":"FAIL",s);};
    auto near=[](float a,float b){return std::abs(a-b)<1e-5f;};
    SupportVelocity bed;
    for(int i=0;i<5;++i)bed.add(2.f,-1.f);
    check(bed.count==5&&bed.meanX()==0&&bed.meanZ()==0,"five actual accepted samples remain below carrier threshold");
    bed.add(std::numeric_limits<float>::quiet_NaN(),2.f);
    bed.add(4.f,std::numeric_limits<float>::infinity());
    check(bed.count==5&&bed.meanX()==0,"nonfinite support velocity is excluded");
    bed.add(2.f,-1.f);
    check(bed.count==6&&near(bed.meanX(),2)&&near(bed.meanZ(),-1),"six consistent underfoot observations establish local direction");
    const CarveSurface local{true,0,0,1,bed.meanX(),bed.meanZ(),1,bed.count};
    const CarveSurface cloud{true,0,0,1,-2,3,1,bed.count};
    const auto corrected=advanceCarve({},local,{}),legacy=advanceCarve({},cloud,{});
    check(corrected.x>0&&corrected.z<0&&legacy.x<0&&legacy.z>0,"opposing nearby cloud does not dictate local supported carrier");
    check(near(corrected.carrierX,1.7f)&&near(corrected.carrierZ,-.85f)&&carveSpeed(corrected)<.2f,"bounded gradual entrainment, no direct carrier injection");
    auto air=local;air.grounded=false;
    const auto left=advanceCarve(corrected,air,{0,true});
    check(near(left.x,corrected.x)&&near(left.z,corrected.z)&&left.carrierX==0&&left.carrierZ==0,"leaving support clears carrier without subtracting acquired momentum");
    auto dry=local;dry.supportSamples=5;
    const auto absent=advanceCarve({},dry,{});
    check(absent.x==0&&absent.z==0&&absent.carrierX==0&&absent.carrierZ==0,"a surrounding cloud cannot propel unsupported rider");
    std::printf("support velocity checks %u/%u\n",checks-fail,checks);return fail?1:0;
}
