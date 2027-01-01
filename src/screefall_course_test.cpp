#include "screefall.h"
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <tuple>
#include <set>
using namespace screefall;
struct Bounds {
    unsigned cells=0;
    float xMin=100, xMax=-100;
};
static std::array<Bounds,2> stockBounds(const Scene& sc){
    std::array<Bounds,2> b{};
    for(size_t i=0;i<sc.pos.size();++i)if(powderMaterial(sc.phase[i]&255u)){
        const auto& p=sc.pos[i];auto& q=b[p.z<0?0:1];
        ++q.cells;q.xMin=std::min(q.xMin,p.x);q.xMax=std::max(q.xMax,p.x);
    }
    return b;
}
static bool sameGeometry(const Scene& a,const Scene& b){
    if(a.pos.size()!=b.pos.size()||a.phase!=b.phase)return false;
    for(size_t i=0;i<a.pos.size();++i){
        auto p=a.pos[i],q=b.pos[i];if(p.x!=q.x||p.y!=q.y||p.z!=q.z||p.w!=q.w)return false;
    }
    return true;
}
static std::string encode(const CourseDraft& d){std::ostringstream os;return writeCourse(os,d)?os.str():std::string{};}
static bool decode(std::string s,CourseDraft& d){std::istringstream in(s);return readCourse(in,d);}
int main(){
    unsigned tests=0,bad=0;
    auto expect=[&](bool yes,const char* label){++tests;if(!yes){++bad;std::printf("FAIL: %s\n",label);}};
    // Compare actual production iterator with prior loop, including order and
    // grit identities; source epoch phase IDs depend on the order.
    CourseDraft disabled;disabled.westPad={4,6};disabled.eastPad={9,3};
    std::vector<CrownStockCell> got,want;
    forEachCrownStockCell(13,13,disabled,[&](auto c){got.push_back(c);});
    for(int ix=0;ix<32;++ix)for(int iz=4;iz<=22;++iz)for(int side:{-1,1})for(unsigned iy=1;iy<=13;++iy)
        want.push_back({-5.38f+ix*.069f,side*iz*.069f,iy,side<0,iy<=3&&(ix+iz)%3==0});
    bool exact=got.size()==want.size();for(size_t i=0;exact&&i<got.size();++i){
        auto a=got[i],b=want[i];exact=a.x==b.x&&a.z==b.z&&a.row==b.row&&a.west==b.west&&a.grit==b.grit;
    }
    expect(exact&&got.size()==15808,"disabled draft canonical emitter exact order and coordinates");
    const auto grand=makeScene(true,Course::WhiteoutGrand,Profile::FlowCarve,false,{},{}),
               repeatedGrand=makeScene(true,Course::WhiteoutGrand,Profile::FlowCarve,false,{},{});
    expect(grand.grips.size()==4&&grand.matCount==8&&sameGeometry(grand,repeatedGrand),"Grand four-grip native geometry exact deterministic reconstruction");
    unsigned grandStocks[3]={},heldGates[4]={};bool regionValid=true,finite=true;
    for(size_t i=0;i<grand.pos.size();++i){
        const auto p=grand.pos[i];const auto phase=grand.phase[i];const auto m=phase&255u;
        finite&=std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&
            p.x>=grand.boxMin.x&&p.x<=grand.boxMax.x&&p.y>=grand.boxMin.y&&p.y<=grand.boxMax.y&&p.z>=grand.boxMin.z&&p.z<=grand.boxMax.z;
        if(powderMaterial(m)){
            const unsigned k=m==0?0:m==6?1:2;
            ++grandStocks[k];regionValid&=!(phase&kFlagPinned)&&
                (k==0?p.x< -3.1f:k==1?p.x>3.f&&p.x<5.3f&&p.z<-.25f:p.x>11.f&&p.x<13.65f&&p.z>.25f);
        }
        if(m==2)for(unsigned j:{0u,2u,3u})if((phase&0xff00u)==heldBy(j))++heldGates[j];
    }
    expect(grandStocks[0]==12992&&grandStocks[1]==7800&&grandStocks[2]==7920&&regionValid,"Grand distinct finite unpinned stock in three nonoverlapping authored regions");
    expect(heldGates[0]==1525&&heldGates[2]==437&&heldGates[3]==414&&heldGates[1]==0,"Grand three actual held release curtains, no board-driven gate");
    expect(finite&&grand.pos.size()==64602,"Grand actual scene has all finite grains inside solver box");
    float previous=terrain(courseStart(Course::WhiteoutGrand),0,Course::WhiteoutGrand);
    bool downhill=true;for(float x=courseStart(Course::WhiteoutGrand)+.05f;x<courseFinish(Course::WhiteoutGrand);x+=.05f){
        const float y=terrain(x,0,Course::WhiteoutGrand);downhill&=std::abs(y-previous)<.08f;previous=y;
    }
    expect(downhill&&terrain(courseStart(Course::WhiteoutGrand),0,Course::WhiteoutGrand)-previous>10.f,"continuous long descending authored bed without geometry discontinuity");
    auto base=makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{13,13},{});
    auto baseBound=stockBounds(base);
    expect(baseBound[0].cells==7904&&baseBound[1].cells==7904,"canonical actual scene unchanged stock census");
    CourseDraft v1,v2;
    expect(decode("SCREEFALL-COURSE 1\n5 0 0\n-3.1 -2.75 -.27\n8 .8 0\n13 13\n",v1),"legacy format 1 accepted");
    expect(decode("SCREEFALL-COURSE 2\n5 0 0\n-3.1 -2.75 -.27\n8 .8 0\n13 13\n10 .75 0\n11 -.85 0\n",v2),"legacy format 2 accepted");
    expect(!v1.alternateEnabled&&!v2.alternateSelected&&v1.westPad.columns==32&&v2.eastPad.columns==32,"legacy extra fields inert");
    expect(sameGeometry(base,makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{13,13},v1))&&
           sameGeometry(base,makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{13,13},v2)),"legacy default actual scene matches canonical positions and phase IDs");
    CourseDraft d=v2;d.west=8;d.east=13;d.westPad={0,10};d.eastPad={20,12};d.alternateEnabled=true;
    d.alternateX=1.05f;d.alternateZ=-1.77f;
    auto main=makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{d.west,d.east},d);
    auto b=stockBounds(main);
    std::printf("AUTHORED west %u [%f,%f] east %u [%f,%f]\n",b[0].cells,b[0].xMin,b[0].xMax,b[1].cells,b[1].xMin,b[1].xMax);
    expect(b[0].cells==10*19*8&&b[1].cells==12*19*13,"distinct stock counts from actual scene");
    expect(b[0].xMax<b[1].xMin&&b[1].xMin-b[0].xMax>.7f&&b[1].xMax+.07f<d.gateX,"separate physical footprints within stock pad and clear of shared sill");
    expect(main.grips[0].center.x==d.gateX&&main.grips[1].center.x==d.startX,"primary launch and physical sill");
    unsigned mobile=0,grit=0;std::set<std::tuple<float,float,float>> occupied;
    for(size_t i=0;i<main.pos.size();++i)if(powderMaterial(main.phase[i]&255u)){
        auto p=main.pos[i];occupied.insert({p.x,p.y,p.z});mobile+=!(main.phase[i]&kFlagPinned);grit+=(main.phase[i]&255u)==7;
    }
    expect(occupied.size()==b[0].cells+b[1].cells&&mobile==occupied.size()&&grit>0,"stock is finite, unique free native grains with real grit phase");
    CourseDraft other=d;expect(other.toggleLaunch(),"alternate L action selects second authored start");
    auto alt=makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{other.west,other.east},other);
    auto q=stockBounds(alt);
    expect(alt.grips[1].center.x==d.alternateX&&alt.grips[1].center.z==d.alternateZ&&alt.grips[0].center.x==d.gateX,"alternate actual start, not a route teleport");
    bool stockSame=main.phase==alt.phase;
    for(size_t i=0;stockSame&&i<main.pos.size();++i)if((main.phase[i]&255u)!=3){auto a=main.pos[i],c=alt.pos[i];stockSame=a.x==c.x&&a.y==c.y&&a.z==c.z&&a.w==c.w;}
    expect(stockSame&&q[0].cells==b[0].cells&&q[1].cells==b[1].cells,"switch launch preserves non-rider particles and exact phase identities");
    auto data=encode(other);CourseDraft reloaded;
    expect(!data.empty()&&decode(data,reloaded)&&encode(reloaded)==data,"format 6 complete canonical round trip");
    expect(sameGeometry(alt,makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{reloaded.west,reloaded.east},reloaded)),"saved active launch reconstructs exact actual scene");
    expect(other.toggleLaunch()&&sameGeometry(main,makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{other.west,other.east},other)),"return to primary restores exact authored scene");
    auto reject=[&](CourseDraft invalid,const char* label){expect(!invalid.valid()&&encode(invalid).empty(),label);};
    auto invalid=d;invalid.westPad={31,2};reject(invalid,"out-of-pad reservoir rejected");
    invalid=d;invalid.eastPad={32,0};reject(invalid,"empty/out-of-range footprint rejected (zero depth is separate)");
    invalid=d;invalid.eastPad.first=std::numeric_limits<unsigned>::max();reject(invalid,"unsigned overflow refused");
    invalid=d;invalid.alternateSelected=true;invalid.alternateEnabled=false;reject(invalid,"disabled alternate cannot be selected");
    invalid=d;invalid.alternateX=-3.15f;reject(invalid,"unsafe alternate before sill rejected");
    invalid=d;invalid.alternateZ=2.f;reject(invalid,"alternate outside clear lane rejected");
    invalid=d;invalid.alternateX=std::numeric_limits<float>::quiet_NaN();reject(invalid,"nonfinite alternate rejected");
    expect(!decode(data+"junk",reloaded)&&encode(reloaded)==data,"trailing malformed file no mutation");
    auto corrupt=data;auto pos=corrupt.rfind("1 1\n");if(pos!=std::string::npos)corrupt.replace(pos,3,"2 1");
    expect(pos!=std::string::npos&&!decode(corrupt,reloaded)&&encode(reloaded)==data,"non-boolean persisted state rejected without mutation");
    CourseDraft edit=v2;expect(editCourseField(edit,17,-1)&&editCourseField(edit,18,1)&&edit.westPad.first==1&&edit.westPad.columns==31&&edit.eastPad.columns==32,"ordinary editor action shrinks then shifts only west reservoir");
    expect(editCourseField(edit,18,1)&&edit.westPad.first==1,"offset stops at bounded pad edge");
    expect(editCourseField(edit,21,1)&&edit.toggleLaunch()&&editCourseField(edit,22,-1)&&edit.alternateSelected&&edit.launchX()<1.05f,"ordinary editor alternate is independently adjustable");
    expect(editCourseField(edit,21,-1)&&!edit.alternateSelected&&!edit.toggleLaunch(),"disabling alternate returns primary without erasing coordinates");
    const auto before=encode(edit);
    expect(!editCourseField(edit,crownEditFields,1)&&!editCourseField(edit,17,0)&&encode(edit)==before,"invalid editor input no mutation");
    CourseDraft split=d;split.splitGate=true;
    auto divided=makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{split.west,split.east},split);
    unsigned westGate=0,eastGate=0,divider=0;bool gatePositions=true;
    for(size_t i=0;i<divided.pos.size();++i){
        const auto p=divided.pos[i];const auto flags=divided.phase[i]&0xff00u;
        if((divided.phase[i]&255u)==2){
            if(flags==(heldBy(0)&0xff00u)){++westGate;gatePositions&=p.z<0;}
            if(flags==(heldBy(2)&0xff00u)){++eastGate;gatePositions&=p.z>=0;}
        }
        if((divided.phase[i]&255u)==1&&p.z==0&&p.x>-5.49f&&p.x<split.gateX&&
           p.y>terrain(p.x,p.z,Course::CrownBasin)+.04f&&(divided.phase[i]&kFlagPinned))++divider;
    }
    expect(divided.grips.size()==3&&divided.grips[2].center.x==split.gateX,"split creates independent native east grip");
    expect(westGate==30*24&&eastGate==31*24&&gatePositions,"actual sill grains assigned by lateral side");
    auto sb=stockBounds(divided);expect(sb[0].cells==b[0].cells&&sb[1].cells==b[1].cells,"split preserves both finite native stocks");
    expect(divider>700,"pinned native divide prevents lateral bypass");
    expect(split.westTrigger(true,split.triggerX,.51f)&&!split.westTrigger(false,split.triggerX,1.f)&&
           !split.westTrigger(true,split.triggerX,-1.f)&&!split.westTrigger(true,split.triggerX+.4f,1.f),"sensor accepts only actual downstream moving white stock");
    expect(split.eastRelease(0,0,40)==0&&split.eastRelease(0,30,39)==0&&split.eastRelease(0,31,40)==31&&
           split.eastRelease(31,99,0)==31&&d.eastRelease(0,31,40)==0,"east stays held without threshold and latches once on actual observation");
    CourseDraft v3;std::string legacy=encode(d);legacy.replace(17,1,"3");for(int i=0;i<3;++i)legacy.erase(legacy.rfind('\n',legacy.size()-2)+1);
    expect(decode(legacy,v3)&&!v3.splitGate&&sameGeometry(main,makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{v3.west,v3.east},v3)),"version 3 upgrade keeps exact shared-sill scene");
    CourseDraft splitLoaded;expect(decode(encode(split),splitLoaded)&&splitLoaded.splitGate&&sameGeometry(divided,makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{splitLoaded.west,splitLoaded.east},splitLoaded)),"split native scene survives V6 round trip");
    expect(editCourseField(split,25,1)&&editCourseField(split,26,1)&&split.triggerCount==45&&split.triggerX>-1.1f&&editCourseField(split,24,-1)&&!split.splitGate,"all new fields editable independently");
    invalid=split;invalid.triggerCount=0;reject(invalid,"zero threshold refused");
    invalid=split;invalid.triggerX=-3.f;reject(invalid,"upstream sensor refused");
    CourseDraft aperture=split;
    expect(editCourseField(aperture,27,1)&&editCourseField(aperture,28,1)&&editCourseField(aperture,29,-1),"finish fields are editable");
    auto gated=makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{aperture.west,aperture.east},aperture);
    auto ungated=makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{split.west,split.east},split);
    unsigned posts=0;
    for(size_t i=0;i<gated.pos.size();++i){const auto p=gated.pos[i];
        if((gated.phase[i]&255u)==1&&(gated.phase[i]&kFlagPinned)&&std::abs(p.x-aperture.finishPlane)<.071f&&std::abs(p.z-aperture.finishZ)<aperture.finishHalfWidth+.20f&&p.y>terrain(p.x,p.z,Course::CrownBasin)+.04f)++posts;
    }
    expect(gated.pos.size()==ungated.pos.size()+90&&posts==90,"actual native pinned finish posts");
    auto gatedStock=stockBounds(gated),ungatedStock=stockBounds(ungated);
    expect(gatedStock[0].cells==ungatedStock[0].cells&&gatedStock[1].cells==ungatedStock[1].cells,"finish geometry leaves finite native stocks alone");
    float z=0;
    expect(aperture.finishCrossing(15.f,-.2f,15.2f,.3f,z)&&aperture.finishContains(z),"swept crossing within aperture");
    expect(aperture.finishCrossing(15.f,-1.6f,15.2f,.1f,z)&&!aperture.finishContains(z),"fast endpoint-inside crossing actually misses");
    expect(!aperture.finishCrossing(15.2f,0,15.f,0,z)&&!aperture.finishCrossing(14.f,0,15.f,0,z),"no reverse or premature crossing");
    invalid=aperture;invalid.finishHalfWidth=1.5f;reject(invalid,"unsafe aperture bounds rejected");
    CourseDraft v4, gateLoaded;auto old4=encode(split);old4.replace(17,1,"4");for(int i=0;i<2;++i)old4.erase(old4.rfind('\n',old4.size()-2)+1);
    expect(decode(old4,v4)&&!v4.finishEnabled&&sameGeometry(ungated,makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{v4.west,v4.east},v4)),"V4 leaves finish disabled and exact geometry intact");
    expect(decode(encode(aperture),gateLoaded)&&sameGeometry(gated,makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{gateLoaded.west,gateLoaded.east},gateLoaded)),"V6 authored finish geometry exact roundtrip");
    CourseDraft v5;auto old5=encode(aperture);old5.replace(17,1,"5");old5.erase(old5.rfind('\n',old5.size()-2)+1);
    expect(decode(old5,v5)&&v5.runnelDepth==0.f&&sameGeometry(gated,makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{v5.west,v5.east},v5)),"V5 exact scene retained, runnel disabled");
    CourseDraft runnel=v5;runnel.runnelX=7.f;runnel.runnelZ=-.2f;runnel.runnelSweep=.55f;
    runnel.runnelHalfLength=3.f;runnel.runnelHalfWidth=.65f;runnel.runnelDepth=.30f;
    expect(runnel.valid()&&std::abs(runnel.runnelOffset(7.f,-.2f)+.30f)<.0001f,"runnel actual central depth");
    expect(runnel.runnelCentre(4.f)<runnel.runnelCentre(10.f)&&runnel.runnelOffset(5.5f,runnel.runnelCentre(5.5f))<-.1f&&
           runnel.runnelOffset(5.5f,runnel.runnelCentre(5.5f)+runnel.runnelHalfWidth) == 0.f,"diagonal centre and compact transverse footprint");
    expect(runnel.runnelOffset(4.f,runnel.runnelCentre(4.f))==0.f&&runnel.runnelOffset(10.f,runnel.runnelCentre(10.f))==0.f&&
           std::abs(runnel.runnelOffset(4.001f,runnel.runnelCentre(4.001f)))<.00001f,"smooth compact longitudinal taper");
    auto carved=makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{runnel.west,runnel.east},runnel);
    unsigned moved=0,untouched=0;bool production=carved.phase==gated.phase&&carved.pos.size()==gated.pos.size();
    float maxDepth=0;
    for(size_t i=0;production&&i<carved.pos.size();++i){
        const auto a=carved.pos[i],b=gated.pos[i];
        const float expected=runnel.runnelOffset(b.x,b.z);
        production=a.x==b.x&&a.z==b.z&&a.w==b.w;
        if(expected==0.f){production&=a.y==b.y;++untouched;}
        else {production&=std::abs(a.y-b.y-expected)<.00001f&&(carved.phase[i]&kFlagPinned)&&!powderMaterial(carved.phase[i]&255u);++moved;maxDepth=std::max(maxDepth,b.y-a.y);}
    }
    std::printf("RUNNEL changed pinned %u unaffected %u maxDepth %.5f\n",moved,untouched,maxDepth);
    expect(production&&moved>500&&untouched>10000&&maxDepth>.29f,"production native pinned grains exactly follow compact depression; stock and phase unchanged");
    CourseDraft loadedRunnel;expect(decode(encode(runnel),loadedRunnel)&&sameGeometry(carved,makeScene(true,Course::CrownBasin,Profile::FlowCarve,false,{loadedRunnel.west,loadedRunnel.east},loadedRunnel)),"V6 reload reconstructs exact actual diagonal runnel scene");
    expect(editCourseField(loadedRunnel,30,1)&&editCourseField(loadedRunnel,31,1)&&editCourseField(loadedRunnel,32,-1)&&
           editCourseField(loadedRunnel,33,-1)&&editCourseField(loadedRunnel,34,-1)&&editCourseField(loadedRunnel,35,-1)&&
           loadedRunnel.runnelX>runnel.runnelX&&loadedRunnel.runnelDepth<runnel.runnelDepth,"six independent bounded authoring fields");
    invalid=runnel;invalid.runnelHalfWidth=.1f;reject(invalid,"overly narrow channel rejected");
    invalid=runnel;invalid.runnelSweep=1.f;reject(invalid,"out-of-bounds sweep rejected");
    invalid=runnel;invalid.runnelX=4.f;invalid.runnelHalfLength=4.f;reject(invalid,"overlong uphill channel rejected");
    invalid=runnel;invalid.runnelDepth=std::numeric_limits<float>::infinity();reject(invalid,"nonfinite depth rejected");
    auto runnelData=encode(runnel);runnelData.erase(runnelData.rfind('\n',runnelData.size()-2)+1);
    expect(!decode(runnelData,loadedRunnel)&&loadedRunnel.runnelDepth<runnel.runnelDepth,"truncated V6 retains prior valid edit");
    // Real file persistence in private temporary directory; no existing user files.
    auto dir=std::filesystem::temp_directory_path()/("screefall-course-contract-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;if(!std::filesystem::create_directory(dir,ec))return 2;
    auto path=dir/"case.course";
    expect(saveCourseFile(path,v1)&&saveCourseFile(path,reloaded),"save and replace real fixture file");
    CourseDraft actual;{std::ifstream in(path);expect(readCourse(in,actual)&&encode(actual)==data,"real reopened bytes match");}
    expect(!saveCourseFile(path,invalid),"invalid save refused before replacing previous valid file");
    {std::ifstream in(path);expect(readCourse(in,actual)&&encode(actual)==data,"prior file survives refused save");}
    auto slot2=crownSlotPath(path,1),slot3=crownSlotPath(path,2);
    expect(crownSlotPath(path,0)==path&&slot2!=path&&slot3!=slot2&&saveCourseFile(slot2,aperture)&&saveCourseFile(slot3,split),"three independent save slots");
    {std::ifstream in(slot2);expect(readCourse(in,actual)&&encode(actual)==encode(aperture),"second slot restores aperture");}
    {std::ifstream in(slot3);expect(readCourse(in,actual)&&encode(actual)==encode(split),"third slot restores independent layout");}
    std::filesystem::remove(slot2,ec);std::filesystem::remove(slot3,ec);
    std::filesystem::remove(path,ec);std::filesystem::remove(dir,ec);
    std::printf("course authoring: %u checks, %u failures\n",tests,bad);return bad?1:0;
}
